#include "Catalog/SimCatalog.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Hash/CityHash.h"
#include "HAL/PlatformTime.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimCatalog, Log, All);

// =====================================================================
//  LECTURE DU JSON
//  Format attendu : un tableau d'objets, chacun avec un champ "Name" (comme un export de DataTable).
//  Chaque erreur dit : quelle TABLE, quelle LIGNE, quel CHAMP. C'est ce qui te fera gagner du temps
//  le jour ou tu tapes "Fre" au lieu de "Fer".
// =====================================================================
namespace SimCatalogPrivate
{
	// Petit contexte d'erreur : evite de repeter "table/ligne" partout.
	struct FRowCtx
	{
		const FString& Table;
		FString Row;
		TArray<FString>& Errors;

		void Error(const TCHAR* Field, const FString& Msg) const
		{
			Errors.Add(FString::Printf(TEXT("[%s] ligne '%s', champ '%s' : %s"), *Table, *Row, Field, *Msg));
		}
	};

	static bool ReadName(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, FName& Out, const FRowCtx& Ctx, bool bRequired = true)
	{
		FString S;
		if (!Obj->TryGetStringField(Field, S) || S.IsEmpty())
		{
			if (bRequired) { Ctx.Error(Field, TEXT("absent ou vide (texte attendu)")); }
			return !bRequired;
		}
		Out = FName(*S);
		return true;
	}

	static bool ReadInt(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int32& Out, const FRowCtx& Ctx, bool bRequired = true)
	{
		double D = 0.0;
		if (!Obj->TryGetNumberField(Field, D))
		{
			if (bRequired) { Ctx.Error(Field, TEXT("absent (nombre entier attendu)")); }
			return !bRequired;
		}
		if (D != FMath::FloorToDouble(D))
		{
			Ctx.Error(Field, FString::Printf(TEXT("%g n'est pas un entier"), D));
			return false;
		}
		Out = (int32)D;
		return true;
	}

	static bool ReadNameArray(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, TArray<FName>& Out, const FRowCtx& Ctx)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(Field, Arr))
		{
			// Un tableau absent = tableau vide. Seuls les champs vraiment obligatoires font une erreur.
			return true;
		}
		bool bOk = true;
		for (int32 i = 0; i < Arr->Num(); ++i)
		{
			FString S;
			if (!(*Arr)[i].IsValid() || !(*Arr)[i]->TryGetString(S) || S.IsEmpty())
			{
				Ctx.Error(Field, FString::Printf(TEXT("element %d : texte attendu"), i));
				bOk = false;
				continue;
			}
			Out.Add(FName(*S));
		}
		return bOk;
	}

	static bool ReadQuantities(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, TArray<FSimQuantitySource>& Out, const FRowCtx& Ctx)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(Field, Arr)) { return true; }
		bool bOk = true;
		for (int32 i = 0; i < Arr->Num(); ++i)
		{
			const TSharedPtr<FJsonObject>* Sub = nullptr;
			if (!(*Arr)[i].IsValid() || !(*Arr)[i]->TryGetObject(Sub))
			{
				Ctx.Error(Field, FString::Printf(TEXT("element %d : objet {Good, Quantity} attendu"), i));
				bOk = false;
				continue;
			}
			FSimQuantitySource Q;
			bOk &= ReadName(*Sub, TEXT("Good"), Q.Good, Ctx);
			bOk &= ReadInt(*Sub, TEXT("Quantity"), Q.Quantity, Ctx);
			Out.Add(Q);
		}
		return bOk;
	}

	static bool ReadTools(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, TArray<FSimToolSource>& Out, const FRowCtx& Ctx)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj->TryGetArrayField(Field, Arr)) { return true; }
		bool bOk = true;
		for (int32 i = 0; i < Arr->Num(); ++i)
		{
			const TSharedPtr<FJsonObject>* Sub = nullptr;
			if (!(*Arr)[i].IsValid() || !(*Arr)[i]->TryGetObject(Sub))
			{
				Ctx.Error(Field, FString::Printf(TEXT("element %d : objet {Tag, WearPerUse} attendu"), i));
				bOk = false;
				continue;
			}
			FSimToolSource T;
			bOk &= ReadName(*Sub, TEXT("Tag"), T.Tag, Ctx);
			bOk &= ReadInt(*Sub, TEXT("WearPerUse"), T.WearPerUse, Ctx, /*bRequired*/ false);
			Out.Add(T);
		}
		return bOk;
	}
}

bool ParseSimCatalogTable(const FString& Table, const FString& Json, FSimCatalogSource& InOut, TArray<FString>& OutErrors)
{
	using namespace SimCatalogPrivate;

	TArray<TSharedPtr<FJsonValue>> Rows;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Rows))
	{
		OutErrors.Add(FString::Printf(TEXT("[%s] JSON illisible : %s"), *Table, *Reader->GetErrorMessage()));
		return false;
	}

	const int32 ErrorsBefore = OutErrors.Num();
	for (int32 RowIdx = 0; RowIdx < Rows.Num(); ++RowIdx)
	{
		const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
		if (!Rows[RowIdx].IsValid() || !Rows[RowIdx]->TryGetObject(ObjPtr))
		{
			OutErrors.Add(FString::Printf(TEXT("[%s] element %d : objet attendu"), *Table, RowIdx));
			continue;
		}
		const TSharedPtr<FJsonObject>& Obj = *ObjPtr;

		FString RowName;
		if (!Obj->TryGetStringField(TEXT("Name"), RowName) || RowName.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("[%s] element %d : champ 'Name' absent"), *Table, RowIdx));
			continue;
		}
		const FRowCtx Ctx{ Table, RowName, OutErrors };
		const FName Id(*RowName);

		if (Table == TEXT("Goods"))
		{
			FSimGoodSource G;
			G.Id = Id;
			Obj->TryGetStringField(TEXT("DisplayName"), G.DisplayName);
			ReadNameArray(Obj, TEXT("Tags"), G.Tags, Ctx);
			ReadInt(Obj, TEXT("WeightG"), G.WeightG, Ctx, false);
			ReadInt(Obj, TEXT("Bulk"), G.Bulk, Ctx, false);
			ReadInt(Obj, TEXT("MaxDurability"), G.MaxDurability, Ctx, false);
			ReadInt(Obj, TEXT("ReferenceValue"), G.ReferenceValue, Ctx, false);
			InOut.Goods.Add(MoveTemp(G));
		}
		else if (Table == TEXT("Recipes"))
		{
			FSimRecipeSource R;
			R.Id = Id;
			ReadQuantities(Obj, TEXT("Inputs"), R.Inputs, Ctx);
			ReadTools(Obj, TEXT("Tools"), R.Tools, Ctx);
			ReadNameArray(Obj, TEXT("Equipment"), R.Equipment, Ctx);
			ReadInt(Obj, TEXT("DurationMinutes"), R.DurationMinutes, Ctx);
			ReadName(Obj, TEXT("Skill"), R.Skill, Ctx, false);
			ReadInt(Obj, TEXT("MinLevel"), R.MinLevel, Ctx, false);
			ReadQuantities(Obj, TEXT("Outputs"), R.Outputs, Ctx);
			Obj->TryGetBoolField(TEXT("bExtraction"), R.bExtraction);
			InOut.Recipes.Add(MoveTemp(R));
		}
		else if (Table == TEXT("Jobs"))
		{
			FSimJobSource J;
			J.Id = Id;
			Obj->TryGetStringField(TEXT("DisplayName"), J.DisplayName);
			ReadNameArray(Obj, TEXT("Recipes"), J.Recipes, Ctx);
			ReadNameArray(Obj, TEXT("PlaceTypes"), J.PlaceTypes, Ctx);
			ReadName(Obj, TEXT("MainSkill"), J.MainSkill, Ctx, false);
			InOut.Jobs.Add(MoveTemp(J));
		}
		else if (Table == TEXT("PlaceTypes"))
		{
			FSimPlaceTypeSource P;
			P.Id = Id;
			ReadInt(Obj, TEXT("Capacity"), P.Capacity, Ctx, false);
			ReadNameArray(Obj, TEXT("Equipment"), P.Equipment, Ctx);
			ReadNameArray(Obj, TEXT("Activities"), P.Activities, Ctx);
			InOut.PlaceTypes.Add(MoveTemp(P));
		}
		else
		{
			OutErrors.Add(FString::Printf(TEXT("Table inconnue '%s' (attendu : Goods, Recipes, Jobs, PlaceTypes)"), *Table));
			return false;
		}
	}
	return OutErrors.Num() == ErrorsBefore;
}

FString GetDefaultSimCatalogDirectory()
{
	return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("SimCatalog"));
}

bool LoadSimCatalogSource(const FString& Directory, FSimCatalogSource& Out, TArray<FString>& OutErrors)
{
	static const TCHAR* Tables[] = { TEXT("Goods"), TEXT("Recipes"), TEXT("Jobs"), TEXT("PlaceTypes") };
	bool bOk = true;
	for (const TCHAR* Table : Tables)
	{
		const FString Path = FPaths::Combine(Directory, FString(Table) + TEXT(".json"));
		FString Json;
		if (!FFileHelper::LoadFileToString(Json, *Path))
		{
			OutErrors.Add(FString::Printf(TEXT("[%s] fichier introuvable : %s"), Table, *Path));
			bOk = false;
			continue;
		}
		bOk &= ParseSimCatalogTable(Table, Json, Out, OutErrors);
	}
	return bOk;
}

// =====================================================================
//  COMPILATION
// =====================================================================
FGoodIndex FSimCatalog::FindGood(FName Id) const
{
	const int32* I = GoodByName.Find(Id);
	return FGoodIndex::Make(I ? *I : INDEX_NONE);
}
FRecipeIndex FSimCatalog::FindRecipe(FName Id) const
{
	const int32* I = RecipeByName.Find(Id);
	return FRecipeIndex::Make(I ? *I : INDEX_NONE);
}
FCatalogJobIndex FSimCatalog::FindJob(FName Id) const
{
	const int32* I = JobByName.Find(Id);
	return FCatalogJobIndex::Make(I ? *I : INDEX_NONE);
}
FPlaceTypeIndex FSimCatalog::FindPlaceType(FName Id) const
{
	const int32* I = PlaceTypeByName.Find(Id);
	return FPlaceTypeIndex::Make(I ? *I : INDEX_NONE);
}

FString FSimCatalog::Describe() const
{
	return FString::Printf(TEXT("%d marchandises, %d recettes, %d metiers, %d types de lieux, %d tags d'outil, %d tags d'equipement, empreinte %016llx"),
		Goods.Num(), Recipes.Num(), Jobs.Num(), PlaceTypes.Num(), ToolTags.Num(), EquipmentTags.Num(), Fingerprint);
}

namespace SimCatalogPrivate
{
	// Tri par identifiant : ordre LEXICAL de la chaine (pas l'ordre interne des FName, qui depend
	// de l'ordre de creation des noms dans le processus, donc pas stable d'une execution a l'autre).
	template <typename T>
	static void SortById(TArray<T>& Rows)
	{
		Rows.StableSort([](const T& A, const T& B) { return A.Id.ToString() < B.Id.ToString(); });
	}

	// Donne un bit a chaque tag, dans l'ordre lexical (meme catalogue -> memes bits).
	static void AssignBits(TArray<FName>& InOutTags)
	{
		InOutTags.Sort([](const FName& A, const FName& B) { return A.ToString() < B.ToString(); });
	}

	static uint64 MaskOf(const TArray<FName>& Tags, const TArray<FName>& BitTable)
	{
		uint64 Mask = 0;
		for (const FName& T : Tags)
		{
			const int32 Bit = BitTable.IndexOfByKey(T);
			if (Bit != INDEX_NONE) { Mask |= (uint64(1) << Bit); }
		}
		return Mask;
	}

	// L'empreinte : on ecrit TOUTES les valeurs compilees dans un tampon, dans un ordre fixe, puis on le hache.
	// Une seule valeur change -> le tampon change -> l'empreinte change.
	struct FFingerprintWriter
	{
		TArray<uint8> Bytes;
		void Int(int64 V) { Bytes.Append(reinterpret_cast<const uint8*>(&V), sizeof(V)); }
		void Str(const FString& S)
		{
			const FTCHARToUTF8 Utf8(*S);
			Int(Utf8.Length());
			Bytes.Append(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
		}
		void Name(FName N) { Str(N.ToString()); }
	};

	/** Additionne Count fois les quantites de la recette dans Net (positif = produit, negatif = consomme). */
	static void AddRecipeNet(const FSimRecipeDef& R, int32 Count, TArray<int64>& Net)
	{
		for (const FSimQuantity& Q : R.Inputs)  { Net[Q.Good.Value] -= int64(Q.Quantity) * Count; }
		for (const FSimQuantity& Q : R.Outputs) { Net[Q.Good.Value] += int64(Q.Quantity) * Count; }
	}

	/** Vrai si le bilan ne perd rien et gagne au moins une chose : de la matiere creee a partir de rien. */
	static bool CreatesMatter(const TArray<int64>& Net)
	{
		bool bGain = false;
		for (int64 V : Net)
		{
			if (V < 0) { return false; }
			if (V > 0) { bGain = true; }
		}
		return bGain;
	}
}

bool CompileSimCatalog(const FSimCatalogSource& InSource, FSimCatalog& Out, TArray<FString>& OutErrors, TArray<FString>& OutWarnings)
{
	using namespace SimCatalogPrivate;
	const double StartTime = FPlatformTime::Seconds();
	const int32 ErrorsBefore = OutErrors.Num();
	Out = FSimCatalog();

	// --- Etape 1 : trier par identifiant puis numeroter 0..N-1 ---
	FSimCatalogSource Src = InSource;
	SortById(Src.Goods);
	SortById(Src.Recipes);
	SortById(Src.Jobs);
	SortById(Src.PlaceTypes);

	auto BuildIndex = [&OutErrors](const TCHAR* Table, auto& Rows, TMap<FName, int32>& Map)
	{
		for (int32 i = 0; i < Rows.Num(); ++i)
		{
			if (Map.Contains(Rows[i].Id))
			{
				OutErrors.Add(FString::Printf(TEXT("[%s] ligne '%s' : identifiant en double"), Table, *Rows[i].Id.ToString()));
				continue;
			}
			Map.Add(Rows[i].Id, i);
		}
	};
	BuildIndex(TEXT("Goods"), Src.Goods, Out.GoodByName);
	BuildIndex(TEXT("Recipes"), Src.Recipes, Out.RecipeByName);
	BuildIndex(TEXT("Jobs"), Src.Jobs, Out.JobByName);
	BuildIndex(TEXT("PlaceTypes"), Src.PlaceTypes, Out.PlaceTypeByName);

	// --- Etape 4 (preparation) : la table des bits. Seuls les tags REELLEMENT exiges comptent. ---
	for (const FSimRecipeSource& R : Src.Recipes)
	{
		for (const FSimToolSource& T : R.Tools) { Out.ToolTags.AddUnique(T.Tag); }
		for (const FName& E : R.Equipment)      { Out.EquipmentTags.AddUnique(E); }
	}
	for (const FSimPlaceTypeSource& P : Src.PlaceTypes)
	{
		for (const FName& E : P.Equipment) { Out.EquipmentTags.AddUnique(E); }
	}
	AssignBits(Out.ToolTags);
	AssignBits(Out.EquipmentTags);
	if (Out.ToolTags.Num() > 64 || Out.EquipmentTags.Num() > 64)
	{
		// QS3.2 : au-dela de 64, passer a un TBitArray (ou deux uint64). Pas besoin aujourd'hui.
		OutErrors.Add(FString::Printf(TEXT("Trop de tags : %d outils, %d equipements (64 maximum chacun)"), Out.ToolTags.Num(), Out.EquipmentTags.Num()));
		return false;
	}

	// --- Etapes 2-3 : resoudre chaque nom en indice type ; un nom introuvable = erreur qui nomme table/ligne/champ ---
	auto ResolveGood = [&](const FString& Table, FName Row, const FString& Field, FName Good) -> FGoodIndex
	{
		const FGoodIndex I = Out.FindGood(Good);
		if (!I.IsValid())
		{
			OutErrors.Add(FString::Printf(TEXT("[%s] ligne '%s', champ '%s' : marchandise inconnue '%s'"),
				*Table, *Row.ToString(), *Field, *Good.ToString()));
		}
		return I;
	};

	// Marchandises
	for (const FSimGoodSource& S : Src.Goods)
	{
		FSimGoodDef& D = Out.Goods.AddDefaulted_GetRef();
		D.Id = S.Id;
		D.DisplayName = S.DisplayName.IsEmpty() ? S.Id.ToString() : S.DisplayName;
		D.ToolMask = MaskOf(S.Tags, Out.ToolTags);
		D.WeightG = S.WeightG;
		D.Bulk = S.Bulk;
		D.MaxDurability = S.MaxDurability;
		D.ReferenceValue = S.ReferenceValue;
		if (S.WeightG < 0 || S.Bulk < 0 || S.MaxDurability < 0 || S.ReferenceValue < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("[Goods] ligne '%s' : poids, encombrement, durabilite et valeur doivent etre >= 0"), *S.Id.ToString()));
		}
	}

	// Types de lieux
	for (const FSimPlaceTypeSource& S : Src.PlaceTypes)
	{
		FSimPlaceTypeDef& D = Out.PlaceTypes.AddDefaulted_GetRef();
		D.Id = S.Id;
		D.Capacity = S.Capacity;
		D.EquipmentMask = MaskOf(S.Equipment, Out.EquipmentTags);
		D.Activities = S.Activities;
		if (S.Capacity < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("[PlaceTypes] ligne '%s', champ 'Capacity' : doit etre >= 0 (0 = illimite)"), *S.Id.ToString()));
		}
	}

	// Recettes
	for (const FSimRecipeSource& S : Src.Recipes)
	{
		const FString Table = TEXT("Recipes");
		FSimRecipeDef& D = Out.Recipes.AddDefaulted_GetRef();
		D.Id = S.Id;
		D.DurationMinutes = S.DurationMinutes;
		D.Skill = S.Skill;
		D.MinLevel = S.MinLevel;
		D.bExtraction = S.bExtraction;
		D.EquipmentMask = MaskOf(S.Equipment, Out.EquipmentTags);

		if (S.DurationMinutes <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s', champ 'DurationMinutes' : doit etre > 0 (lu : %d)"), *S.Id.ToString(), S.DurationMinutes));
		}
		auto ResolveList = [&](const TArray<FSimQuantitySource>& In, TArray<FSimQuantity>& OutList, const TCHAR* Field)
		{
			for (int32 i = 0; i < In.Num(); ++i)
			{
				const FString F = FString::Printf(TEXT("%s[%d].Good"), Field, i);
				const FGoodIndex G = ResolveGood(Table, S.Id, F, In[i].Good);
				if (In[i].Quantity <= 0)
				{
					OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s', champ '%s[%d].Quantity' : doit etre > 0 (lu : %d)"),
						*S.Id.ToString(), Field, i, In[i].Quantity));
				}
				if (G.IsValid()) { OutList.Add({ G, In[i].Quantity }); }
			}
		};
		ResolveList(S.Inputs, D.Inputs, TEXT("Inputs"));
		ResolveList(S.Outputs, D.Outputs, TEXT("Outputs"));
		if (S.Outputs.Num() == 0 && !S.bExtraction)            // le travail de la terre ne donne rien tout de suite : son resultat est dans la parcelle
		{
			OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s', champ 'Outputs' : une recette doit produire quelque chose"), *S.Id.ToString()));
		}
		if (S.bExtraction && S.Inputs.Num() > 0)
		{
			OutWarnings.Add(FString::Printf(TEXT("[Recipes] ligne '%s' : recette d'extraction qui consomme aussi des marchandises"), *S.Id.ToString()));
		}
		for (int32 i = 0; i < S.Tools.Num(); ++i)
		{
			FSimToolNeed Need;
			Need.TagBit = Out.ToolTags.IndexOfByKey(S.Tools[i].Tag);
			Need.WearPerUse = S.Tools[i].WearPerUse;
			if (S.Tools[i].WearPerUse < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s', champ 'Tools[%d].WearPerUse' : doit etre >= 0"), *S.Id.ToString(), i));
			}
			// Un outil exige que AUCUNE marchandise ne fournit : la recette ne pourra jamais etre faite.
			bool bProvided = false;
			for (const FSimGoodDef& G : Out.Goods) { bProvided |= (G.ToolMask & (uint64(1) << Need.TagBit)) != 0; }
			if (!bProvided)
			{
				OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s', champ 'Tools[%d].Tag' : aucune marchandise ne porte le tag '%s'"),
					*S.Id.ToString(), i, *S.Tools[i].Tag.ToString()));
			}
			D.Tools.Add(Need);
		}
	}

	// Metiers
	for (const FSimJobSource& S : Src.Jobs)
	{
		FSimJobCatalogDef& D = Out.Jobs.AddDefaulted_GetRef();
		D.Id = S.Id;
		D.DisplayName = S.DisplayName.IsEmpty() ? S.Id.ToString() : S.DisplayName;
		D.MainSkill = S.MainSkill;
		for (int32 i = 0; i < S.Recipes.Num(); ++i)
		{
			const FRecipeIndex R = Out.FindRecipe(S.Recipes[i]);
			if (!R.IsValid())
			{
				OutErrors.Add(FString::Printf(TEXT("[Jobs] ligne '%s', champ 'Recipes[%d]' : recette inconnue '%s'"), *S.Id.ToString(), i, *S.Recipes[i].ToString()));
				continue;
			}
			D.Recipes.Add(R);
		}
		for (int32 i = 0; i < S.PlaceTypes.Num(); ++i)
		{
			const FPlaceTypeIndex P = Out.FindPlaceType(S.PlaceTypes[i]);
			if (!P.IsValid())
			{
				OutErrors.Add(FString::Printf(TEXT("[Jobs] ligne '%s', champ 'PlaceTypes[%d]' : type de lieu inconnu '%s'"), *S.Id.ToString(), i, *S.PlaceTypes[i].ToString()));
				continue;
			}
			D.PlaceTypes.Add(P);
		}
		if (S.Recipes.Num() == 0)    { OutErrors.Add(FString::Printf(TEXT("[Jobs] ligne '%s', champ 'Recipes' : un metier doit connaitre au moins une recette"), *S.Id.ToString())); }
		if (S.PlaceTypes.Num() == 0) { OutErrors.Add(FString::Printf(TEXT("[Jobs] ligne '%s', champ 'PlaceTypes' : un metier doit avoir au moins un lieu"), *S.Id.ToString())); }
	}

	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;   // inutile de valider le reste avec des references cassees
	}

	// --- Etape 5 : index inverses ---
	for (int32 r = 0; r < Out.Recipes.Num(); ++r)
	{
		const FRecipeIndex RI = FRecipeIndex::Make(r);
		const FSimRecipeDef& R = Out.Recipes[r];
		for (const FSimQuantity& Q : R.Inputs)  { Out.Goods[Q.Good.Value].ConsumedBy.AddUnique(RI); }
		for (const FSimQuantity& Q : R.Outputs) { Out.Goods[Q.Good.Value].ProducedBy.AddUnique(RI); }
		for (FSimPlaceTypeDef& P : Out.PlaceTypes)
		{
			// "Ce lieu permet-il cette recette ?" : un ET logique et une comparaison.
			if ((P.EquipmentMask & R.EquipmentMask) == R.EquipmentMask) { P.AllowedRecipes.Add(RI); }
		}
	}

	// --- Etape 6 : validation ---
	for (int32 r = 0; r < Out.Recipes.Num(); ++r)
	{
		bool bSomewhere = false;
		for (const FSimPlaceTypeDef& P : Out.PlaceTypes) { bSomewhere |= P.AllowedRecipes.Contains(FRecipeIndex::Make(r)); }
		if (!bSomewhere)
		{
			OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s', champ 'Equipment' : aucun type de lieu ne fournit cet equipement"), *Out.Recipes[r].Id.ToString()));
		}
	}
	for (const FSimJobCatalogDef& J : Out.Jobs)
	{
		for (const FRecipeIndex R : J.Recipes)
		{
			bool bInJobPlace = false;
			for (const FPlaceTypeIndex P : J.PlaceTypes) { bInJobPlace |= Out.PlaceTypes[P.Value].AllowedRecipes.Contains(R); }
			if (!bInJobPlace)
			{
				OutErrors.Add(FString::Printf(TEXT("[Jobs] ligne '%s', champ 'Recipes' : la recette '%s' n'est faisable dans aucun de ses lieux"),
					*J.Id.ToString(), *Out.Recipes[R.Value].Id.ToString()));
			}
		}
	}
	// Lus directement par le code, sans recette : les betes et leurs produits (SimAnimals), l'argent de la mine (le seigneur, phase 10C).
	static const FName ReadByCode[] = { TEXT("Cheval"), TEXT("Oeufs"), TEXT("Paille"), TEXT("MineraiArgent") };
	for (const FSimGoodDef& G : Out.Goods)
	{
		if (MakeArrayView(ReadByCode).Contains(G.Id)) { continue; }
		if (G.ProducedBy.Num() == 0 && G.ConsumedBy.Num() == 0 && G.ToolMask == 0)
		{
			OutWarnings.Add(FString::Printf(TEXT("[Goods] ligne '%s' : ni produite, ni consommee, ni outil d'une recette"), *G.Id.ToString()));
		}
	}

	// Boucles de matiere (QS3.3). Une recette seule, ou deux recettes enchainees (a fois A, b fois B, a,b <= 4),
	// dont le bilan ne perd rien et gagne quelque chose = de la matiere a partir de rien. Les extractions
	// sont exclues : elles tirent VOLONTAIREMENT leur matiere de la nature.
	{
		const int32 NumGoods = Out.Goods.Num();
		TArray<int64> Net;
		for (int32 a = 0; a < Out.Recipes.Num(); ++a)
		{
			const FSimRecipeDef& A = Out.Recipes[a];
			if (A.bExtraction) { continue; }
			Net.Init(0, NumGoods);
			AddRecipeNet(A, 1, Net);
			if (CreatesMatter(Net))
			{
				OutErrors.Add(FString::Printf(TEXT("[Recipes] ligne '%s' : cree de la matiere a partir de rien"), *A.Id.ToString()));
			}
			for (int32 b = a + 1; b < Out.Recipes.Num(); ++b)
			{
				const FSimRecipeDef& B = Out.Recipes[b];
				if (B.bExtraction) { continue; }
				bool bFound = false;
				for (int32 Ka = 1; Ka <= 4 && !bFound; ++Ka)
				{
					for (int32 Kb = 1; Kb <= 4 && !bFound; ++Kb)
					{
						Net.Init(0, NumGoods);
						AddRecipeNet(A, Ka, Net);
						AddRecipeNet(B, Kb, Net);
						if (CreatesMatter(Net))
						{
							OutErrors.Add(FString::Printf(TEXT("[Recipes] boucle de matiere : %d x '%s' + %d x '%s' produisent plus qu'elles ne consomment"),
								Ka, *A.Id.ToString(), Kb, *B.Id.ToString()));
							bFound = true;
						}
					}
				}
			}
		}
	}

	if (OutErrors.Num() > ErrorsBefore)
	{
		return false;
	}

	// --- Etape 7 : figer et calculer l'empreinte ---
	FFingerprintWriter W;
	W.Int(Out.Goods.Num());
	for (const FSimGoodDef& G : Out.Goods)
	{
		W.Name(G.Id); W.Str(G.DisplayName); W.Int((int64)G.ToolMask); W.Int(G.WeightG); W.Int(G.Bulk); W.Int(G.MaxDurability); W.Int(G.ReferenceValue);
	}
	W.Int(Out.Recipes.Num());
	for (const FSimRecipeDef& R : Out.Recipes)
	{
		W.Name(R.Id); W.Int(R.DurationMinutes); W.Name(R.Skill); W.Int(R.MinLevel); W.Int(R.bExtraction ? 1 : 0); W.Int((int64)R.EquipmentMask);
		W.Int(R.Inputs.Num());  for (const FSimQuantity& Q : R.Inputs)  { W.Int(Q.Good.Value); W.Int(Q.Quantity); }
		W.Int(R.Outputs.Num()); for (const FSimQuantity& Q : R.Outputs) { W.Int(Q.Good.Value); W.Int(Q.Quantity); }
		W.Int(R.Tools.Num());   for (const FSimToolNeed& T : R.Tools)   { W.Int(T.TagBit); W.Int(T.WearPerUse); }
	}
	W.Int(Out.Jobs.Num());
	for (const FSimJobCatalogDef& J : Out.Jobs)
	{
		W.Name(J.Id); W.Str(J.DisplayName); W.Name(J.MainSkill);
		W.Int(J.Recipes.Num());    for (const FRecipeIndex R : J.Recipes)       { W.Int(R.Value); }
		W.Int(J.PlaceTypes.Num()); for (const FPlaceTypeIndex P : J.PlaceTypes) { W.Int(P.Value); }
	}
	W.Int(Out.PlaceTypes.Num());
	for (const FSimPlaceTypeDef& P : Out.PlaceTypes)
	{
		W.Name(P.Id); W.Int(P.Capacity); W.Int((int64)P.EquipmentMask);
		W.Int(P.Activities.Num()); for (const FName& A : P.Activities) { W.Name(A); }
	}
	for (const FName& T : Out.ToolTags)      { W.Name(T); }
	for (const FName& T : Out.EquipmentTags) { W.Name(T); }
	Out.Fingerprint = CityHash64(reinterpret_cast<const char*>(W.Bytes.GetData()), (uint32)W.Bytes.Num());

	UE_LOG(LogSimCatalog, Log, TEXT("Catalogue compile en %.2f ms : %s"), (FPlatformTime::Seconds() - StartTime) * 1000.0, *Out.Describe());
	return true;
}

TSharedPtr<const FSimCatalog> LoadDefaultSimCatalog()
{
	FSimCatalogSource Source;
	TArray<FString> Errors, Warnings;
	const FString Dir = GetDefaultSimCatalogDirectory();
	if (!LoadSimCatalogSource(Dir, Source, Errors))
	{
		for (const FString& E : Errors) { UE_LOG(LogSimCatalog, Error, TEXT("%s"), *E); }
		return nullptr;
	}
	TSharedPtr<FSimCatalog> Catalog = MakeShared<FSimCatalog>();
	const bool bOk = CompileSimCatalog(Source, *Catalog, Errors, Warnings);
	for (const FString& Wn : Warnings) { UE_LOG(LogSimCatalog, Warning, TEXT("%s"), *Wn); }
	if (!bOk)
	{
		for (const FString& E : Errors) { UE_LOG(LogSimCatalog, Error, TEXT("%s"), *E); }
		return nullptr;
	}
	return Catalog;   // TSharedPtr<FSimCatalog> -> TSharedPtr<const FSimCatalog> : fige
}
