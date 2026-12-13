#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "Structs/FClipmapChunkGen.h"   // FClipmapChunkJob::MaxSettlementLevel
#include "VoxelMath.h"
#include "Algo/Sort.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

// =====================================================================
//  Settlement.Verify <site> [rayon_m] [lod_max] [niveau_max] [chunks_max]
//
//  Verifie la regle d'or des villes : MaterialAt (collision, PNJ, editions) et
//  ApplyToChunk / ApplyToVolume (rendu du worker et de la clipmap) donnent EXACTEMENT
//  les memes voxels. Une difference ici = un mur visible qu'on traverse, ou l'inverse.
//
//  Zone : les batiments dont la boite touche le carre de cote 2 x rayon centre sur le site.
//  Trois familles de passes :
//    - ApplyToChunk aux LOD 0..lod_max (chunks du worker) ;
//    - ApplyToVolume aux niveaux 0..niveau_max, volume padde (chunks de la clipmap) ;
//    - pour chacune, MaterialAt sur CHAQUE echantillon, au meme LOD.
//
//  Elle donne aussi deux empreintes, a comparer d'un commit a l'autre :
//    - empreinte structure : position, taille, type, etages, identite des batiments de la zone ;
//    - empreinte voxels    : tous les echantillons de chaque passe.
//  Et le cout moyen par echantillon d'ApplyTo* et de MaterialAt (chiffres avant / apres).
//
//  Gele le jeu le temps du calcul (game thread) : outil de developpement uniquement.
// =====================================================================

// Espace de noms NOMME (pas anonyme) : en build unity, plusieurs .cpp sont colles dans un seul
// fichier et deux espaces anonymes y fusionneraient (collision de noms possible).
namespace SettlementVerifyCmd
{
	// Deux remplissages differents : un echantillon est "non touche" par les batiments
	// s'il garde SA sentinelle dans les deux passes. Un batiment qui ecrirait 251 serait
	// vu dans la passe B (on y attend 252), et inversement : jamais de faux "non touche".
	constexpr uint8 SentinelA = 251;
	constexpr uint8 SentinelB = 252;
	constexpr int32 MaxLoggedMismatches = 20;

	using FVoxels = TArray<FVoxelDataStructure>;

	struct FVerifyPass
	{
		FString Label;
		int32 Volumes = 0;
		int64 Samples = 0;
		int64 Imposed = 0;         // echantillons ou MaterialAt repond "un batiment decide"
		int64 Mismatches = 0;
		uint64 ApplyCycles = 0;
		uint64 MaterialAtCycles = 0;
		uint32 VoxelHash = 0x51A7E5u;
	};

	void FillVoxels(FVoxels& V, int32 Num, uint8 Value)
	{
		V.SetNum(Num);
		for (FVoxelDataStructure& X : V)
		{
			X.Material.Id = Value;
			X.Flags = 0;
		}
	}

	// Rend un volume de Size^3 echantillons (Origin + (x,y,z) * Step) avec Render, puis compare
	// chaque echantillon a MaterialAt(G, LOD).
	void CheckVolume(const FSettlementPlan& Plan, int32 Size, const FIntVector& Origin, int32 Step, int32 LOD,
		TFunctionRef<void(FVoxels&)> Render, FVerifyPass& Pass, int32& LogBudget)
	{
		const int32 Num = Size * Size * Size;
		FVoxels A, B;
		FillVoxels(A, Num, SentinelA);
		FillVoxels(B, Num, SentinelB);

		const uint64 C0 = FPlatformTime::Cycles64();
		Render(A);
		Pass.ApplyCycles += FPlatformTime::Cycles64() - C0;
		Render(B);   // pas chronometre : c'est le meme travail

		// MaterialAt d'abord, dans un tableau : on chronometre son cout seul, sans la comparaison.
		TArray<uint8> Truth;
		TArray<bool> bImposed;
		Truth.SetNumZeroed(Num);
		bImposed.SetNumZeroed(Num);
		const uint64 C1 = FPlatformTime::Cycles64();
		for (int32 z = 0; z < Size; ++z)
		{
			for (int32 y = 0; y < Size; ++y)
			{
				for (int32 x = 0; x < Size; ++x)
				{
					const int32 i = x + y * Size + z * Size * Size;
					const FIntVector G = Origin + FIntVector(x, y, z) * Step;
					uint8 M = 0;
					bImposed[i] = Plan.MaterialAt(G, LOD, M);
					Truth[i] = M;
				}
			}
		}
		Pass.MaterialAtCycles += FPlatformTime::Cycles64() - C1;

		for (int32 i = 0; i < Num; ++i)
		{
			const uint8 MA = A[i].Material.Id;
			const uint8 MB = B[i].Material.Id;
			const bool bTouched = !(MA == SentinelA && MB == SentinelB);
			// Impose : les deux passes doivent contenir la valeur de MaterialAt. Sinon : aucune ecriture.
			const bool bOk = bImposed[i] ? (MA == Truth[i] && MB == Truth[i]) : !bTouched;
			Pass.Imposed += bImposed[i] ? 1 : 0;
			Pass.VoxelHash = SettlementHash::Hash3(Pass.VoxelHash, bTouched ? (uint32)MA : 0x100u, (uint32)i);
			if (bOk)
			{
				continue;
			}
			++Pass.Mismatches;
			if (LogBudget > 0)
			{
				--LogBudget;
				const int32 x = i % Size, y = (i / Size) % Size, z = i / (Size * Size);
				const FIntVector G = Origin + FIntVector(x, y, z) * Step;
				UE_LOG(LogTemp, Error, TEXT("SETTLEMENT VERIFY | ecart %s en (%d, %d, %d) : rendu %d/%d (sentinelles %d/%d), MaterialAt %s %d"),
					*Pass.Label, G.X, G.Y, G.Z, MA, MB, SentinelA, SentinelB,
					bImposed[i] ? TEXT("impose") : TEXT("rien"), Truth[i]);
			}
		}
		Pass.Samples += Num;
		++Pass.Volumes;
	}

	void LogPass(const FVerifyPass& P)
	{
		const double NsApply = P.Samples > 0 ? FPlatformTime::ToSeconds64(P.ApplyCycles) * 1.0e9 / (double)P.Samples : 0.0;
		const double NsMat = P.Samples > 0 ? FPlatformTime::ToSeconds64(P.MaterialAtCycles) * 1.0e9 / (double)P.Samples : 0.0;
		UE_LOG(LogTemp, Display, TEXT("SETTLEMENT VERIFY | %-14s : %5d volumes, %10lld echantillons, %9lld imposes, %lld ecarts | rendu %6.1f ns/ech, MaterialAt %6.1f ns/ech | empreinte voxels %08x"),
			*P.Label, P.Volumes, P.Samples, P.Imposed, P.Mismatches, NsApply, NsMat, P.VoxelHash);
	}

	// Empreinte de ce que la generation decide pour un batiment (pas son apparence) : doit rester
	// identique quand on ne touche qu'a la representation (FBuildingDetail, VoxHouse).
	uint32 StructureHash(uint32 H, const FBuildingDesc& B)
	{
		using namespace SettlementHash;
		H = Hash3(H, (uint32)B.Id, (uint32)B.Type | ((uint32)B.Facing << 8) | ((uint32)B.Style << 16) | ((uint32)B.SettlementType << 24));
		H = Hash3(H, (uint32)B.MinXY.X, (uint32)B.MinXY.Y);
		H = Hash3(H, (uint32)B.SizeXY.X, (uint32)B.SizeXY.Y);
		if (B.Yaw != 0)
		{
			H = Hash3(H, (uint32)B.Yaw, (uint32)B.PivotXY.X ^ ((uint32)B.PivotXY.Y << 1));   // phase 5 : rotation
		}
		H = Hash3(H, (uint32)B.BaseZ, (uint32)B.FoundationZ);
		H = Hash3(H, (uint32)B.Floors | ((uint32)B.FloorHeightVox << 8), (uint32)B.Wealth | ((uint32)B.Centrality << 8) | ((uint32)B.IdentityFlags << 16) | ((uint32)B.BuildStage << 24));
		H = Hash3(H, (uint32)B.Seed, (uint32)FSettlementPlan::GetTopZ(B));
		return H;
	}

	AChunckManager* FindChunckManager(UWorld* World)
	{
		if (!World)
		{
			return nullptr;
		}
		for (TActorIterator<AChunckManager> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	void RunVerify(const TArray<FString>& Args, UWorld* World)
	{
		AChunckManager* M = FindChunckManager(World);
		if (!M || !M->SettlementPlan.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT VERIFY | pas de ChunckManager ou pas de plan de villes"));
			return;
		}
		// Copie du pointeur : le plan reste vivant meme si une edition en publie un autre pendant le calcul.
		const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> PlanPtr = M->SettlementPlan;
		const FSettlementPlan& Plan = *PlanPtr;
		const int32 CS = M->ChunkSize;
		const int32 VoxelSizeCm = FMath::Max(M->VoxelSize, 1);

		const int32 SiteIndex = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0;
		const float RadiusM = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 30.f;
		int32 LodMax = Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 2;
		int32 LevelMax = Args.Num() > 3 ? FCString::Atoi(*Args[3]) : 3;
		const int32 MaxChunks = FMath::Max(Args.Num() > 4 ? FCString::Atoi(*Args[4]) : 400, 1);
		if (!Plan.Sites.IsValidIndex(SiteIndex))
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT VERIFY | site %d inconnu (0 a %d)"), SiteIndex, Plan.Sites.Num() - 1);
			return;
		}
		// LOD : il faut au moins un echantillon par chunk. Niveau : pas de batiment au-dela de MaxSettlementLevel.
		LodMax = FMath::Clamp(LodMax, 0, 5);
		while (LodMax > 0 && (CS >> LodMax) <= 0)
		{
			--LodMax;
		}
		LevelMax = FMath::Clamp(LevelMax, 0, FClipmapChunkJob::MaxSettlementLevel);

		const double T0 = FPlatformTime::Seconds();
		const FSettlementSite& Site = Plan.Sites[SiteIndex];
		const int32 RadiusVox = FMath::Max(FMath::RoundToInt(RadiusM * 100.f / (float)VoxelSizeCm), 1);
		const int32 QX0 = Site.CenterVox.X - RadiusVox, QX1 = Site.CenterVox.X + RadiusVox;
		const int32 QY0 = Site.CenterVox.Y - RadiusVox, QY1 = Site.CenterVox.Y + RadiusVox;

		// ---- Batiments de la zone, et chunks (grille LOD0) qu'ils touchent ----
		TArray<const FBuildingDesc*> InZone;
		TSet<FIntVector> ChunkSet;
		for (const FBuildingDesc& B : Plan.Buildings)
		{
			FIntPoint WMin, WMax;
			BuildingBoundsXY(B, WMin, WMax);   // phase 5 : boite monde (emprise eventuellement tournee)
			if (WMax.X < QX0 || WMin.X > QX1 || WMax.Y < QY0 || WMin.Y > QY1)
			{
				continue;
			}
			InZone.Add(&B);
			const FIntVector C0(FloorDivInt(WMin.X, CS), FloorDivInt(WMin.Y, CS), FloorDivInt(B.FoundationZ, CS));
			const FIntVector C1(FloorDivInt(WMax.X, CS), FloorDivInt(WMax.Y, CS), FloorDivInt(FSettlementPlan::GetTopZ(B), CS));
			for (int32 Z = C0.Z; Z <= C1.Z; ++Z)
				for (int32 Y = C0.Y; Y <= C1.Y; ++Y)
					for (int32 X = C0.X; X <= C1.X; ++X)
						ChunkSet.Add(FIntVector(X, Y, Z));
		}
		// Algo::Sort et non TArray::Sort : ce dernier dereference les pointeurs avant d'appeler le predicat.
		Algo::Sort(InZone, [](const FBuildingDesc* A, const FBuildingDesc* B) { return A->Id < B->Id; });
		uint32 StructHash = 0xB01D1u;
		for (const FBuildingDesc* B : InZone)
		{
			StructHash = StructureHash(StructHash, *B);
		}

		// Ordre total : du plus proche du centre au plus loin, puis Z, Y, X. Le plafond garde donc le coeur du site.
		TArray<FIntVector> Chunks = ChunkSet.Array();
		const FIntPoint CenterChunk(FloorDivInt(Site.CenterVox.X, CS), FloorDivInt(Site.CenterVox.Y, CS));
		Chunks.Sort([CenterChunk](const FIntVector& A, const FIntVector& B)
		{
			const int32 DA = FMath::Abs(A.X - CenterChunk.X) + FMath::Abs(A.Y - CenterChunk.Y);
			const int32 DB = FMath::Abs(B.X - CenterChunk.X) + FMath::Abs(B.Y - CenterChunk.Y);
			if (DA != DB) return DA < DB;
			if (A.Z != B.Z) return A.Z < B.Z;
			if (A.Y != B.Y) return A.Y < B.Y;
			return A.X < B.X;
		});
		if (Chunks.Num() > MaxChunks)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT VERIFY | %d chunks dans la zone, on n'en garde que %d (5e argument pour en garder plus)"),
				Chunks.Num(), MaxChunks);
			Chunks.SetNum(MaxChunks);
		}
		UE_LOG(LogTemp, Display, TEXT("SETTLEMENT VERIFY | site #%d, rayon %.0f m : %d batiments, %d chunks, LOD 0..%d, niveaux 0..%d"),
			SiteIndex, RadiusM, InZone.Num(), Chunks.Num(), LodMax, LevelMax);

		int32 LogBudget = MaxLoggedMismatches;
		int64 TotalMismatches = 0;

		// ---- Worker : ApplyToChunk ----
		for (int32 LOD = 0; LOD <= LodMax; ++LOD)
		{
			FVerifyPass Pass;
			Pass.Label = FString::Printf(TEXT("ApplyToChunk L%d"), LOD);
			const int32 Step = 1 << LOD;
			const int32 SubSize = CS >> LOD;
			for (const FIntVector& C : Chunks)
			{
				CheckVolume(Plan, SubSize, C * CS, Step, LOD,
					[&Plan, &C, LOD, CS](FVoxels& V) { Plan.ApplyToChunk(V, C, LOD, CS); }, Pass, LogBudget);
			}
			LogPass(Pass);
			TotalMismatches += Pass.Mismatches;
		}

		// ---- Clipmap : ApplyToVolume, volume padde (meme boite que FClipmapChunkGen) ----
		for (int32 Level = 0; Level <= LevelMax; ++Level)
		{
			FVerifyPass Pass;
			Pass.Label = FString::Printf(TEXT("Clipmap N%d"), Level);
			const int32 Step = 1 << Level;
			const int32 PS = CS + 2;
			// Un chunk de clipmap du niveau L couvre CS * Step voxels : plusieurs chunks LOD0 tombent dans le meme.
			TSet<FIntVector> Keys;
			for (const FIntVector& C : Chunks)
			{
				Keys.Add(FIntVector(FloorDivInt(C.X, Step), FloorDivInt(C.Y, Step), FloorDivInt(C.Z, Step)));
			}
			TArray<FIntVector> KeyList = Keys.Array();
			KeyList.Sort([](const FIntVector& A, const FIntVector& B)
			{
				if (A.Z != B.Z) return A.Z < B.Z;
				if (A.Y != B.Y) return A.Y < B.Y;
				return A.X < B.X;
			});
			for (const FIntVector& K : KeyList)
			{
				const FIntVector Origin = K * (CS * Step) - FIntVector(Step);   // echantillon 0 = un pas avant le chunk
				CheckVolume(Plan, PS, Origin, Step, Level,
					[&Plan, &Origin, PS, Step, Level](FVoxels& V) { Plan.ApplyToVolume(V, PS, Origin, Step, Level); }, Pass, LogBudget);
			}
			LogPass(Pass);
			TotalMismatches += Pass.Mismatches;
		}

		const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
		if (TotalMismatches == 0)
		{
			UE_LOG(LogTemp, Display, TEXT("SETTLEMENT VERIFY | OK : aucun ecart | empreinte structure %08x | somme du plan %08x | %.0f ms"),
				StructHash, Plan.ComputeChecksum(), Ms);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("SETTLEMENT VERIFY | ECHEC : %lld ecarts (les %d premiers sont listes) | empreinte structure %08x | somme du plan %08x | %.0f ms"),
				TotalMismatches, MaxLoggedMismatches, StructHash, Plan.ComputeChecksum(), Ms);
		}
	}
}

static FAutoConsoleCommandWithWorldAndArgs GSettlementVerifyCmd(
	TEXT("Settlement.Verify"),
	TEXT("Settlement.Verify <site> [rayon_m=30] [lod_max=2] [niveau_max=3] [chunks_max=400] : compare MaterialAt et ApplyToChunk / ApplyToVolume sur la zone, et mesure leur cout."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SettlementVerifyCmd::RunVerify));
