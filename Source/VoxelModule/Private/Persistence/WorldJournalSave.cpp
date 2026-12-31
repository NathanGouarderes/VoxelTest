#include "Persistence/WorldJournalSave.h"

#include "Settlement/SettlementJournal.h"      // ESettlementEditOp
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/CustomVersion.h"
#include "Algo/BinarySearch.h"
#include "Collapse/VoxelCollapse.h"
#include "UObject/ObjectVersion.h"
#include "UObject/Class.h"                     // UScriptStruct
#include "UObject/PropertyPortFlags.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace WorldJournalSaveDetail
{
	// Etiquette = 4 caracteres, lisibles dans un editeur hexadecimal.
	constexpr uint32 MakeTag(char A, char B, char C, char D)
	{
		return (uint32)(uint8)A | ((uint32)(uint8)B << 8) | ((uint32)(uint8)C << 16) | ((uint32)(uint8)D << 24);
	}
	constexpr uint32 TagEnd = 0;
	constexpr uint32 TagBrush = MakeTag('B', 'R', 'S', 'H');
	constexpr uint32 TagEdits = MakeTag('E', 'D', 'I', 'T');
	constexpr uint32 TagSettlements = MakeTag('S', 'E', 'T', 'L');
	constexpr uint32 TagTerrain = MakeTag('T', 'E', 'R', 'R');   // identite du terrain de base (phase 6)
	constexpr int32 TerrainVersion = 1;

	constexpr int32 BodyVersion = 1;
	constexpr int32 BrushVersion = 3;   // 3 : + resultats d'effondrement (Patch). 2 : + Type (sphere, cone, laser). La 1 se lit encore (Type = Sphere).
	constexpr int32 EditsVersion = 1;
	constexpr int32 SettlementsVersion = 1;

	// FCompression travaille en int32 : on reste nettement sous 2 Gio.
	constexpr int32 MaxBodyBytes = 1536 * 1024 * 1024;

	void SerializeBrushOp(FArchive& Ar, FVoxelBrushOp& Op, int32 Version)
	{
		// Si FVoxelBrushOp gagne un champ (durete, energie...), ajoute-le ICI
		// et monte BrushVersion, avec une branche de lecture pour l'ancienne version.
		if (Version >= 2)
		{
			int8 Type = (int8)Op.Type;
			Ar << Type;
			Op.Type = (EVoxelBrushType)Type;
		}
		else if (Ar.IsLoading())
		{
			Op.Type = EVoxelBrushType::Sphere;   // version 1 : seules les spheres existaient
		}
		Ar << Op.CenterVoxel;
		Ar << Op.RadiusVoxels;
		Ar << Op.MaterialId;
		Ar << Op.Seq;
		if (Version >= 3 && Op.Type == EVoxelBrushType::Patch)
		{
			// [Effondrement] Le resultat en voxels est la verite finale : un monde relu ne depend pas de l'algorithme.
			Ar << Op.PatchFrom << Op.PatchTo << Op.PatchPart << Op.PatchVersion << Op.PatchCheck;
			TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> Patch = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
			if (!Ar.IsLoading() && Op.Patch.IsValid()) { *Patch = *Op.Patch; }
			Patch->Serialize(Ar);
			if (Ar.IsLoading()) { Op.Patch = Patch; }
		}
	}

	void SerializeBuilding(FArchive& Ar, FBuildingDesc& Building)
	{
		// Serialisation par ETIQUETTES : chaque UPROPERTY est ecrit avec son nom et son type.
		// Un champ ajoute plus tard prend sa valeur par defaut a la lecture d'une vieille sauvegarde,
		// un champ retire est saute. Defaults = nullptr : on ecrit TOUT (pas de delta contre les
		// valeurs par defaut, sinon changer un defaut changerait les vieilles sauvegardes).
		FBuildingDesc::StaticStruct()->SerializeItem(Ar, &Building, nullptr);
	}

	// Lit un nombre d'elements et refuse ce qui ne peut pas tenir dans ce qui reste du corps :
	// un fichier abime ne doit jamais provoquer une allocation de plusieurs Gio.
	bool ReadCount(FArchive& Ar, int32& OutNum, int64 MinBytesEach)
	{
		Ar << OutNum;
		const int64 Remaining = Ar.TotalSize() - Ar.Tell();
		if (Ar.IsError() || OutNum < 0 || (int64)OutNum * MinBytesEach > Remaining)
		{
			Ar.SetError();
			return false;
		}
		return true;
	}

	template<typename FnType>
	void WriteSection(FArchive& Ar, uint32 InTag, int32 InVersion, FnType&& Fn)
	{
		uint32 Tag = InTag;
		int32 Version = InVersion;
		Ar << Tag;
		Ar << Version;
		const int64 SizePos = Ar.Tell();
		int64 Size = 0;
		Ar << Size;                       // place reservee, corrigee une fois le contenu ecrit
		const int64 Start = Ar.Tell();
		Fn(Ar);
		const int64 End = Ar.Tell();
		Size = End - Start;
		Ar.Seek(SizePos);
		Ar << Size;
		Ar.Seek(End);
	}

	bool ReadBrushSection(FArchive& Ar, int32 Version, FWorldJournalSaveData& Out, FString& OutError)
	{
		if (Version < 1 || Version > BrushVersion)
		{
			OutError = FString::Printf(TEXT("section BRSH en version %d, ce jeu ne lit que la %d"), Version, BrushVersion);
			return false;
		}
		Ar << Out.NextBrushSeq;
		int32 Num = 0;
		if (!ReadCount(Ar, Num, Version >= 2 ? 22 : 21))   // (1 type) + 12 (centre) + 4 (rayon) + 1 (materiau) + 4 (Seq)
		{
			OutError = TEXT("section BRSH : nombre de pinceaux incoherent");
			return false;
		}
		Out.BrushOps.SetNum(Num);
		for (FVoxelBrushOp& Op : Out.BrushOps)
		{
			SerializeBrushOp(Ar, Op, Version);
		}
		return !Ar.IsError();
	}

	bool ReadEditsSection(FArchive& Ar, int32 Version, FWorldJournalSaveData& Out, FString& OutError)
	{
		if (Version != EditsVersion)
		{
			OutError = FString::Printf(TEXT("section EDIT en version %d, ce jeu ne lit que la %d"), Version, EditsVersion);
			return false;
		}
		if (Out.VoxelBytes != (int32)sizeof(FVoxelDataStructure))
		{
			// Le voxel a change de forme : il faudra ecrire une conversion (ancien octet -> nouveau champ).
			OutError = FString::Printf(TEXT("section EDIT : voxels de %d octets dans le fichier, %d dans le jeu"),
				Out.VoxelBytes, (int32)sizeof(FVoxelDataStructure));
			return false;
		}
		int32 Num = 0;
		if (!ReadCount(Ar, Num, 12 + (int64)sizeof(FVoxelDataStructure)))
		{
			OutError = TEXT("section EDIT : nombre d'editions incoherent");
			return false;
		}
		Out.PointEdits.SetNum(Num);
		for (FSavedPointEdit& E : Out.PointEdits)
		{
			Ar << E.GlobalVoxel;
			Ar.Serialize(&E.Value, sizeof(FVoxelDataStructure));
		}
		return !Ar.IsError();
	}

	bool ReadTerrainSection(FArchive& Ar, int32 Version, FWorldJournalSaveData& Out, FString& OutError)
	{
		if (Version != TerrainVersion)
		{
			OutError = FString::Printf(TEXT("section TERR en version %d, ce jeu ne lit que la %d"), Version, TerrainVersion);
			return false;
		}
		FSavedTerrainIdentity& T = Out.Terrain;
		Ar << T.TerrainGeneratorVersion;
		Ar << T.WorldMapGeneratorVersion;
		Ar << T.WorldMapChecksum;
		Ar << T.AnchorXVox;
		Ar << T.AnchorYVox;
		T.bPresent = !Ar.IsError();
		return T.bPresent;
	}

	bool ReadSettlementsSection(FArchive& Ar, int32 Version, FWorldJournalSaveData& Out, FString& OutError)
	{
		if (Version != SettlementsVersion)
		{
			OutError = FString::Printf(TEXT("section SETL en version %d, ce jeu ne lit que la %d"), Version, SettlementsVersion);
			return false;
		}
		FSavedSettlementBlock& B = Out.Settlements;
		B.bPresent = true;
		Ar << B.BaselineChecksum;
		Ar << B.NextBuildingId;
		int32 Num = 0;
		if (!ReadCount(Ar, Num, 9))   // au moins Seq + Op + BuildingId
		{
			OutError = TEXT("section SETL : nombre de lignes incoherent");
			return false;
		}
		B.Edits.SetNum(Num);
		for (FSavedSettlementEdit& E : B.Edits)
		{
			Ar << E.Seq;
			Ar << E.Op;
			Ar << E.BuildingId;
			SerializeBuilding(Ar, E.Building);
			if (E.Op > (uint8)ESettlementEditOp::UpdateBuilding)
			{
				OutError = FString::Printf(TEXT("section SETL : operation %d inconnue (ligne %d)"), (int32)E.Op, E.Seq);
				return false;
			}
		}
		int32 GrowthBytes = 0;
		if (!ReadCount(Ar, GrowthBytes, 1))
		{
			OutError = TEXT("section SETL : etat de croissance incoherent");
			return false;
		}
		B.GrowthState.SetNumUninitialized(GrowthBytes);
		if (GrowthBytes > 0)
		{
			Ar.Serialize(B.GrowthState.GetData(), GrowthBytes);
		}
		return !Ar.IsError();
	}
}

// =====================================================================
//  Corps : encodage / decodage
// =====================================================================

bool FWorldJournalSaveFile::EncodeBody(FWorldJournalSaveData& Data, TArray<uint8>& OutBody)
{
	using namespace WorldJournalSaveDetail;
	OutBody.Reset();
	FMemoryWriter Ar(OutBody, /*bIsPersistent*/ true);

	int32 Version = BodyVersion;
	Ar << Version;

	// Versions du moteur et versions "custom" : la lecture par etiquettes de FBuildingDesc en depend.
	// Meme procede que USaveGame (UGameplayStatics::SaveGameToMemory).
	int32 UE4Ver = GPackageFileUEVersion.FileVersionUE4;
	int32 UE5Ver = GPackageFileUEVersion.FileVersionUE5;
	int32 LicenseeVer = GPackageFileLicenseeUEVersion;
	Ar << UE4Ver;
	Ar << UE5Ver;
	Ar << LicenseeVer;
	FCustomVersionContainer CustomVersions = FCurrentCustomVersions::GetAll();
	CustomVersions.Serialize(Ar);

	Ar << Data.ChunkSize;
	Ar << Data.VoxelSizeCm;
	Ar << Data.MasterSeed;
	Ar << Data.VoxelBytes;

	// Toujours ecrite (meme sans carte : generateur version 1), pour que la lecture sache sur quel terrain on etait.
	WriteSection(Ar, TagTerrain, TerrainVersion, [&Data](FArchive& S)
	{
		FSavedTerrainIdentity& T = Data.Terrain;
		S << T.TerrainGeneratorVersion;
		S << T.WorldMapGeneratorVersion;
		S << T.WorldMapChecksum;
		S << T.AnchorXVox;
		S << T.AnchorYVox;
	});

	WriteSection(Ar, TagBrush, BrushVersion, [&Data](FArchive& S)
	{
		S << Data.NextBrushSeq;
		int32 Num = Data.BrushOps.Num();
		S << Num;
		for (FVoxelBrushOp& Op : Data.BrushOps)
		{
			SerializeBrushOp(S, Op, BrushVersion);
		}
	});

	WriteSection(Ar, TagEdits, EditsVersion, [&Data](FArchive& S)
	{
		int32 Num = Data.PointEdits.Num();
		S << Num;
		for (FSavedPointEdit& E : Data.PointEdits)
		{
			S << E.GlobalVoxel;
			// Octets bruts : FVoxelDataStructure est trivialement copiable (static_assert dans ChunckManager.cpp).
			S.Serialize(&E.Value, sizeof(FVoxelDataStructure));
		}
	});

	if (Data.Settlements.bPresent)
	{
		WriteSection(Ar, TagSettlements, SettlementsVersion, [&Data](FArchive& S)
		{
			FSavedSettlementBlock& B = Data.Settlements;
			S << B.BaselineChecksum;
			S << B.NextBuildingId;
			int32 Num = B.Edits.Num();
			S << Num;
			for (FSavedSettlementEdit& E : B.Edits)
			{
				S << E.Seq;
				S << E.Op;
				S << E.BuildingId;
				SerializeBuilding(S, E.Building);
			}
			int32 GrowthBytes = B.GrowthState.Num();
			S << GrowthBytes;
			if (GrowthBytes > 0)
			{
				S.Serialize(B.GrowthState.GetData(), GrowthBytes);
			}
		});
	}

	uint32 End = TagEnd;
	Ar << End;
	return !Ar.IsError() && OutBody.Num() <= MaxBodyBytes;
}

bool FWorldJournalSaveFile::DecodeBody(const TArray<uint8>& Body, FWorldJournalSaveData& Out, FString& OutError)
{
	using namespace WorldJournalSaveDetail;
	FMemoryReader Ar(Body, /*bIsPersistent*/ true);

	int32 Version = 0;
	Ar << Version;
	if (Version != BodyVersion)
	{
		OutError = FString::Printf(TEXT("corps en version %d, ce jeu ne lit que la %d"), Version, BodyVersion);
		return false;
	}

	int32 UE4Ver = 0, UE5Ver = 0, LicenseeVer = 0;
	Ar << UE4Ver;
	Ar << UE5Ver;
	Ar << LicenseeVer;
	Ar.SetUEVer(FPackageFileVersion(UE4Ver, (EUnrealEngineObjectUE5Version)UE5Ver));
	Ar.SetLicenseeUEVer(LicenseeVer);
	FCustomVersionContainer CustomVersions;
	CustomVersions.Serialize(Ar);
	Ar.SetCustomVersions(CustomVersions);

	Ar << Out.ChunkSize;
	Ar << Out.VoxelSizeCm;
	Ar << Out.MasterSeed;
	Ar << Out.VoxelBytes;
	if (Ar.IsError())
	{
		OutError = TEXT("en-tete du corps illisible");
		return false;
	}

	for (;;)
	{
		uint32 Tag = 0;
		Ar << Tag;
		if (Ar.IsError())
		{
			OutError = TEXT("fin de section manquante (corps tronque)");
			return false;
		}
		if (Tag == TagEnd)
		{
			return true;
		}

		int32 SectionVersion = 0;
		int64 Size = 0;
		Ar << SectionVersion;
		Ar << Size;
		const int64 Start = Ar.Tell();
		if (Ar.IsError() || Size < 0 || Start + Size > Ar.TotalSize())
		{
			OutError = FString::Printf(TEXT("section %08x : taille %lld hors du corps"), Tag, Size);
			return false;
		}

		bool bKnown = true;
		bool bOk = true;
		if (Tag == TagBrush)            bOk = ReadBrushSection(Ar, SectionVersion, Out, OutError);
		else if (Tag == TagEdits)       bOk = ReadEditsSection(Ar, SectionVersion, Out, OutError);
		else if (Tag == TagSettlements) bOk = ReadSettlementsSection(Ar, SectionVersion, Out, OutError);
		else if (Tag == TagTerrain)     bOk = ReadTerrainSection(Ar, SectionVersion, Out, OutError);
		else                            bKnown = false;   // section d'un jeu plus recent : on la saute

		if (!bOk || Ar.IsError())
		{
			if (OutError.IsEmpty())
			{
				OutError = FString::Printf(TEXT("section %08x illisible"), Tag);
			}
			return false;
		}
		if (bKnown && Ar.Tell() != Start + Size)
		{
			// On a lu plus ou moins que ce que l'ecrivain a ecrit : format desaccorde, on ne fait pas confiance.
			OutError = FString::Printf(TEXT("section %08x : %lld octets lus, %lld attendus"), Tag, Ar.Tell() - Start, Size);
			return false;
		}
		Ar.Seek(Start + Size);
	}
}

// =====================================================================
//  Fichier : compression, CRC, ecriture atomique
// =====================================================================

bool FWorldJournalSaveFile::CompressAndWriteAtomic(const FString& Path, const TArray<uint8>& Body, uint32 BodyCrc, int64 UnixTime, FString& OutError)
{
	using namespace WorldJournalSaveDetail;
	if (Body.Num() <= 0 || Body.Num() > MaxBodyBytes)
	{
		OutError = FString::Printf(TEXT("corps de %d octets refuse"), Body.Num());
		return false;
	}

	const int32 Bound = FCompression::CompressMemoryBound(NAME_Zlib, Body.Num());
	TArray<uint8> File;
	File.SetNumUninitialized(HeaderBytes + Bound);
	int32 CompressedSize = Bound;
	if (!FCompression::CompressMemory(NAME_Zlib, File.GetData() + HeaderBytes, CompressedSize, Body.GetData(), Body.Num()))
	{
		OutError = TEXT("echec de la compression zlib");
		return false;
	}
	File.SetNum(HeaderBytes + CompressedSize, EAllowShrinking::No);

	{
		FMemoryWriter H(File);   // reecrit les 28 premiers octets, sans toucher au reste
		H.Seek(0);
		uint32 M = Magic;
		uint32 V = FileVersion;
		int64 T = UnixTime;
		int32 U = Body.Num();
		int32 C = CompressedSize;
		uint32 Crc = BodyCrc;
		H << M;
		H << V;
		H << T;
		H << U;
		H << C;
		H << Crc;
	}

	IFileManager& FM = IFileManager::Get();
	FM.MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);

	const FString TmpPath = Path + TEXT(".tmp");
	const FString BakPath = Path + TEXT(".bak");

	// 1) Le nouveau fichier entier dans .tmp. Une coupure ici ne touche pas la sauvegarde en place.
	if (!FFileHelper::SaveArrayToFile(File, *TmpPath))
	{
		FM.Delete(*TmpPath, false, true, true);
		OutError = FString::Printf(TEXT("ecriture impossible : %s (disque plein ? droits ?)"), *TmpPath);
		return false;
	}
	// 2) L'ancien devient .bak (filet si le nouveau se revelait abime).
	if (FM.FileExists(*Path) && !FM.Move(*BakPath, *Path, /*Replace*/ true, /*EvenIfReadOnly*/ true))
	{
		OutError = FString::Printf(TEXT("impossible de renommer %s en .bak : la sauvegarde en place est intacte"), *Path);
		return false;
	}
	// 3) Le nouveau prend sa place. Une coupure entre 2 et 3 laisse un .bak valide : LoadWithBackup le prendra.
	if (!FM.Move(*Path, *TmpPath, /*Replace*/ true, /*EvenIfReadOnly*/ true))
	{
		OutError = FString::Printf(TEXT("impossible de renommer %s : l'ancienne sauvegarde est dans le .bak"), *TmpPath);
		return false;
	}
	return true;
}

bool FWorldJournalSaveFile::ReadAndDecompress(const FString& Path, TArray<uint8>& OutBody, int64& OutUnixTime, FString& OutError)
{
	using namespace WorldJournalSaveDetail;
	TArray<uint8> File;
	if (!FFileHelper::LoadFileToArray(File, *Path))
	{
		OutError = FString::Printf(TEXT("%s : lecture impossible"), *Path);
		return false;
	}
	if (File.Num() < HeaderBytes)
	{
		OutError = FString::Printf(TEXT("%s : %d octets, plus petit que l'en-tete (fichier tronque)"), *Path, File.Num());
		return false;
	}

	uint32 M = 0, V = 0, Crc = 0;
	int64 T = 0;
	int32 U = 0, C = 0;
	{
		FMemoryReader H(File);
		H << M;
		H << V;
		H << T;
		H << U;
		H << C;
		H << Crc;
	}
	if (M != Magic)
	{
		OutError = FString::Printf(TEXT("%s : ce n'est pas une sauvegarde VXSV"), *Path);
		return false;
	}
	if (V != FileVersion)
	{
		OutError = FString::Printf(TEXT("%s : fichier en version %u, ce jeu ne lit que la %u"), *Path, V, FileVersion);
		return false;
	}
	if (U <= 0 || U > MaxBodyBytes || C <= 0 || (int64)HeaderBytes + (int64)C != (int64)File.Num())
	{
		OutError = FString::Printf(TEXT("%s : tailles incoherentes (corps %d, compresse %d, fichier %d) : fichier tronque ?"),
			*Path, U, C, File.Num());
		return false;
	}

	OutBody.SetNumUninitialized(U);
	if (!FCompression::UncompressMemory(NAME_Zlib, OutBody.GetData(), U, File.GetData() + HeaderBytes, C))
	{
		OutError = FString::Printf(TEXT("%s : decompression impossible (fichier abime)"), *Path);
		return false;
	}
	if (FCrc::MemCrc32(OutBody.GetData(), U) != Crc)
	{
		OutError = FString::Printf(TEXT("%s : CRC faux, fichier corrompu"), *Path);
		return false;
	}
	OutUnixTime = T;
	return true;
}

EWorldJournalLoad FWorldJournalSaveFile::LoadWithBackup(const FString& Path, FWorldJournalSaveData& OutData, FString& OutLoadedPath, FString& OutReport)
{
	const FString Candidates[2] = { Path, Path + TEXT(".bak") };
	bool bAnyFile = false;
	for (int32 i = 0; i < 2; ++i)
	{
		if (!IFileManager::Get().FileExists(*Candidates[i]))
		{
			continue;
		}
		bAnyFile = true;

		FWorldJournalSaveData Data;
		TArray<uint8> Body;
		FString Error;
		int64 UnixTime = 0;
		if (ReadAndDecompress(Candidates[i], Body, UnixTime, Error) && DecodeBody(Body, Data, Error))
		{
			Data.SavedUnixTime = UnixTime;
			OutData = MoveTemp(Data);
			OutLoadedPath = Candidates[i];
			return (i == 0) ? EWorldJournalLoad::Loaded : EWorldJournalLoad::LoadedBackup;
		}
		OutReport += Candidates[i] + TEXT(" : ") + Error + TEXT("\n");
	}
	return bAnyFile ? EWorldJournalLoad::Unreadable : EWorldJournalLoad::NoFile;
}

// =====================================================================
//  Traitements purs
// =====================================================================

void FWorldJournalOps::CollectFromLayers(const TMap<FIntVector, FChunkEditLayer>& Layers, int32 ChunkSize,
	TArray<FVoxelBrushOp>& OutOps, TArray<FSavedPointEdit>& OutEdits)
{
	OutOps.Reset();
	OutEdits.Reset();
	const int32 CS = FMath::Max(ChunkSize, 1);

	TSet<int32> SeenSeq;   // un cratere de 30 m est recopie dans ~10 000 couches : on ne le garde qu'une fois
	for (const TPair<FIntVector, FChunkEditLayer>& P : Layers)
	{
		for (const FVoxelBrushOp& Op : P.Value.BrushOps)
		{
			if (SeenSeq.Contains(Op.Seq))
			{
				continue;
			}
			SeenSeq.Add(Op.Seq);
			OutOps.Add(Op);
		}

		const FIntVector Origin(P.Key.X * CS, P.Key.Y * CS, P.Key.Z * CS);
		for (const TPair<int32, FVoxelDataStructure>& E : P.Value.Edits)
		{
			// Meme decodage que le worker : Idx0 = x + y*CS + z*CS*CS, en resolution LOD0.
			const int32 Idx0 = E.Key;
			FSavedPointEdit& S = OutEdits.AddDefaulted_GetRef();
			S.GlobalVoxel = FIntVector(Origin.X + Idx0 % CS,
				Origin.Y + (Idx0 / CS) % CS,
				Origin.Z + Idx0 / (CS * CS));
			S.Value = E.Value;
		}
	}
}

void FWorldJournalOps::SortForSave(TArray<FVoxelBrushOp>& Ops, TArray<FSavedPointEdit>& Edits)
{
	Ops.Sort([](const FVoxelBrushOp& A, const FVoxelBrushOp& B) { return A.Seq < B.Seq; });
	// L'ordre de parcours d'une TMap depend de son histoire (ajouts, retraits) : on trie pour que
	// deux sauvegardes du MEME monde donnent le meme fichier, donc le meme CRC (sauvegarde sautee).
	Edits.Sort([](const FSavedPointEdit& A, const FSavedPointEdit& B)
	{
		if (A.GlobalVoxel.Z != B.GlobalVoxel.Z) return A.GlobalVoxel.Z < B.GlobalVoxel.Z;
		if (A.GlobalVoxel.Y != B.GlobalVoxel.Y) return A.GlobalVoxel.Y < B.GlobalVoxel.Y;
		return A.GlobalVoxel.X < B.GlobalVoxel.X;
	});
}

int32 FWorldJournalOps::RenumberBrushOps(TArray<FVoxelBrushOp>& Ops)
{
	Ops.Sort([](const FVoxelBrushOp& A, const FVoxelBrushOp& B) { return A.Seq < B.Seq; });
	TArray<int32> Old;
	for (const FVoxelBrushOp& Op : Ops) { Old.Add(Op.Seq); }
	for (int32 i = 0; i < Ops.Num(); ++i)
	{
		Ops[i].Seq = i;
		if (Ops[i].Type == EVoxelBrushType::Patch)
		{
			Ops[i].PatchFrom = Algo::LowerBound(Old, Ops[i].PatchFrom);      // [Effondrement] les renvois suivent les nouveaux numeros
			Ops[i].PatchTo = Algo::UpperBound(Old, Ops[i].PatchTo) - 1;
		}
	}
	return Ops.Num();
}

namespace WorldJournalSaveDetail
{
	bool SameBuilding(const FBuildingDesc& A, const FBuildingDesc& B)
	{
		// Compare tous les UPROPERTY : un champ ajoute plus tard sera compare sans rien changer ici.
		return FBuildingDesc::StaticStruct()->CompareScriptStruct(&A, &B, PPF_None);
	}
}

void FWorldJournalOps::ReplaySettlements(const FSettlementPlan& Baseline, const FSavedSettlementBlock& Block,
	FSettlementPlan& OutPlan, TArray<FSavedSettlementEdit>& OutCompacted, int32& OutIgnored)
{
	using namespace WorldJournalSaveDetail;
	OutIgnored = 0;
	OutPlan = Baseline;

	// 1) Rejeu dans l'ordre des Seq : exactement ce qu'ont fait le serveur et les clients en jeu.
	TArray<FSavedSettlementEdit> Sorted = Block.Edits;
	Sorted.Sort([](const FSavedSettlementEdit& A, const FSavedSettlementEdit& B) { return A.Seq < B.Seq; });
	for (const FSavedSettlementEdit& E : Sorted)
	{
		switch ((ESettlementEditOp)E.Op)
		{
		case ESettlementEditOp::AddBuilding:
			if (E.Building.Id <= 0 || OutPlan.FindBuildingIndex(E.Building.Id) != INDEX_NONE)
			{
				++OutIgnored;   // Id deja pris : la ligne ne peut pas venir de ce plan de base
				break;
			}
			OutPlan.AddBuilding(E.Building);
			break;
		case ESettlementEditOp::UpdateBuilding:
			if (!OutPlan.UpdateBuilding(E.Building)) ++OutIgnored;
			break;
		case ESettlementEditOp::RemoveBuilding:
			if (!OutPlan.RemoveBuilding(E.BuildingId)) ++OutIgnored;
			break;
		default:
			++OutIgnored;
			break;
		}
	}
	// Un Id donne a un batiment retire depuis ne doit jamais etre redonne.
	OutPlan.NextBuildingId = FMath::Max(OutPlan.NextBuildingId, Block.NextBuildingId);

	// 2) Compaction par DIFFERENCE avec la base. L'ordre des lignes reproduit l'ordre du tableau :
	//    retraits d'abord (les batiments de base gardent leur rang), puis modifications (meme rang),
	//    puis ajouts dans l'ordre ou ils sont dans le plan final (AddBuilding les met a la fin).
	TMap<int32, int32> BaseIndexById;
	for (int32 i = 0; i < Baseline.Buildings.Num(); ++i)
	{
		BaseIndexById.Add(Baseline.Buildings[i].Id, i);
	}
	TSet<int32> FinalIds;
	for (const FBuildingDesc& B : OutPlan.Buildings)
	{
		FinalIds.Add(B.Id);
	}

	OutCompacted.Reset();
	int32 Seq = 1;
	for (const FBuildingDesc& B : Baseline.Buildings)
	{
		if (!FinalIds.Contains(B.Id))
		{
			FSavedSettlementEdit& C = OutCompacted.AddDefaulted_GetRef();
			C.Seq = Seq++;
			C.Op = (uint8)ESettlementEditOp::RemoveBuilding;
			C.BuildingId = B.Id;
		}
	}
	for (const FBuildingDesc& B : OutPlan.Buildings)
	{
		const int32* BaseIndex = BaseIndexById.Find(B.Id);
		if (BaseIndex && SameBuilding(Baseline.Buildings[*BaseIndex], B))
		{
			continue;   // batiment de base jamais touche : rien a dire
		}
		FSavedSettlementEdit& C = OutCompacted.AddDefaulted_GetRef();
		C.Seq = Seq++;
		C.Op = BaseIndex ? (uint8)ESettlementEditOp::UpdateBuilding : (uint8)ESettlementEditOp::AddBuilding;
		C.BuildingId = B.Id;
		C.Building = B;
	}
}
