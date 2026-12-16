#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  LE CATALOGUE (tuto "Phase 0", etapes 0.2 et 0.3)
//
//  Trois natures de donnees dans la simulation :
//   - DEFINITION : ecrite par toi, ne change jamais en partie  -> ce fichier (le catalogue) ;
//   - ETAT       : ecrit par la simulation a chaque tick        -> FSimWorld (stocks, dossiers) ;
//   - CALCUL     : se deduit quand on en a besoin              -> prix, horaires... nulle part.
//
//  Forgeron, mineur, brasseur ne sont PAS des structs : ce sont des LIGNES de la table "metiers".
//  Les sources de verite sont des fichiers JSON versionnes : Content/SimCatalog/*.json
//  (Goods, Recipes, Jobs, PlaceTypes). Une ligne modifiee = une ligne de diff dans git.
//
//  Deux etapes :
//   1) LECTURE : JSON -> lignes "source" (noms lisibles, references par nom = FName) ;
//   2) COMPILATION : tri par nom, numerotation dense 0..N-1, resolution des noms en indices,
//      tags en masques de bits, index inverses, validation, empreinte. Le resultat est FIGE :
//      plus jamais de recherche par nom pendant le tick, et lecture possible par tous les threads.
// =====================================================================

// ---------- Indices TYPES : une recette ne peut pas etre passee la ou une marchandise est attendue ----------
template <typename TTag>
struct TSimIndex
{
	int32 Value = INDEX_NONE;
	bool IsValid() const { return Value != INDEX_NONE; }
	friend bool operator==(TSimIndex A, TSimIndex B) { return A.Value == B.Value; }
	friend bool operator!=(TSimIndex A, TSimIndex B) { return A.Value != B.Value; }
	static TSimIndex Make(int32 In) { TSimIndex I; I.Value = In; return I; }
};
struct FGoodIndexTag; struct FRecipeIndexTag; struct FCatalogJobIndexTag; struct FPlaceTypeIndexTag;
using FGoodIndex      = TSimIndex<FGoodIndexTag>;
using FRecipeIndex    = TSimIndex<FRecipeIndexTag>;
using FCatalogJobIndex = TSimIndex<FCatalogJobIndexTag>;
using FPlaceTypeIndex = TSimIndex<FPlaceTypeIndexTag>;

// =====================================================================
//  LIGNES SOURCE : ce qu'on lit dans le JSON. References PAR NOM.
// =====================================================================
struct FSimGoodSource
{
	FName          Id;               // identifiant ASCII, ecrit dans les sauvegardes : ne change JAMAIS
	FString        DisplayName;      // nom affiche : peut changer (traduction, faute corrigee)
	TArray<FName>  Tags;             // ex. "Outil.Marteau" : satisfait une recette qui exige un marteau
	int32          WeightG = 0;
	int32          Bulk = 0;         // encombrement
	int32          MaxDurability = 0;   // > 0 : outil qui s'use. La durabilite RESTANTE est de l'etat (ligne de stock)
	int32          ReferenceValue = 0;  // valeur de reference, lue UNE fois (croyances de prix au jour 0). Pas un prix.
};

struct FSimQuantitySource { FName Good; int32 Quantity = 0; };
struct FSimToolSource     { FName Tag;  int32 WearPerUse = 0; };

struct FSimRecipeSource
{
	FName                      Id;
	TArray<FSimQuantitySource> Inputs;       // consommees
	TArray<FSimToolSource>     Tools;        // exigees et usees, PAS consommees
	TArray<FName>              Equipment;    // fournies par le LIEU (enclume, foyer...)
	int32                      DurationMinutes = 0;
	FName                      Skill;
	int32                      MinLevel = 0;
	TArray<FSimQuantitySource> Outputs;
	bool                       bExtraction = false;   // tire sa matiere de la nature (mine, foret, champ)
};

struct FSimJobSource
{
	FName         Id;
	FString       DisplayName;
	TArray<FName> Recipes;           // recettes connues
	TArray<FName> PlaceTypes;        // ou l'exercer
	FName         MainSkill;
	// PAS d'horaires : l'heure a laquelle on travaille est un CALCUL (elle emerge de l'utilite).
};

struct FSimPlaceTypeSource
{
	FName         Id;
	int32         Capacity = 0;      // 0 = pas de limite
	TArray<FName> Equipment;
	TArray<FName> Activities;
};

struct FSimCatalogSource
{
	TArray<FSimGoodSource>      Goods;
	TArray<FSimRecipeSource>    Recipes;
	TArray<FSimJobSource>       Jobs;
	TArray<FSimPlaceTypeSource> PlaceTypes;
};

// =====================================================================
//  TABLES COMPILEES : indices denses, tout est resolu.
// =====================================================================
struct FSimQuantity { FGoodIndex Good; int32 Quantity = 0; };
struct FSimToolNeed { int32 TagBit = INDEX_NONE; int32 WearPerUse = 0; };

struct FSimGoodDef
{
	FName   Id;
	FString DisplayName;
	uint64  ToolMask = 0;            // bits des tags d'outil que cette marchandise satisfait
	int32   WeightG = 0;
	int32   Bulk = 0;
	int32   MaxDurability = 0;
	int32   ReferenceValue = 0;
	TArray<FRecipeIndex> ProducedBy;   // index inverses : calcules une fois ici
	TArray<FRecipeIndex> ConsumedBy;
};

struct FSimRecipeDef
{
	FName                Id;
	TArray<FSimQuantity> Inputs;
	TArray<FSimToolNeed> Tools;
	uint64               EquipmentMask = 0;   // "ce lieu permet-il cette recette ?" = un ET logique
	int32                DurationMinutes = 0;
	FName                Skill;
	int32                MinLevel = 0;
	TArray<FSimQuantity> Outputs;
	bool                 bExtraction = false;
};

struct FSimJobCatalogDef
{
	FName                     Id;
	FString                   DisplayName;
	TArray<FRecipeIndex>      Recipes;
	TArray<FPlaceTypeIndex>   PlaceTypes;
	FName                     MainSkill;
};

struct FSimPlaceTypeDef
{
	FName  Id;
	int32  Capacity = 0;
	uint64 EquipmentMask = 0;
	TArray<FName> Activities;
	TArray<FRecipeIndex> AllowedRecipes;   // index inverse
};

/** Catalogue compile. Construit par CompileSimCatalog, puis jamais modifie (const partout ailleurs). */
struct VOXELAISIMULATIONMODULE_API FSimCatalog
{
	TArray<FSimGoodDef>       Goods;        // tries par Id : meme catalogue -> memes numeros
	TArray<FSimRecipeDef>     Recipes;
	TArray<FSimJobCatalogDef> Jobs;
	TArray<FSimPlaceTypeDef>  PlaceTypes;
	TArray<FName>             ToolTags;      // bit i = ToolTags[i]
	TArray<FName>             EquipmentTags; // bit i = EquipmentTags[i]
	uint64                    Fingerprint = 0;   // change des qu'une valeur change

	// Recherche par nom : RESERVEE au chargement (sauvegardes, configuration). Jamais dans le tick.
	FGoodIndex      FindGood(FName Id) const;
	FRecipeIndex    FindRecipe(FName Id) const;
	FCatalogJobIndex FindJob(FName Id) const;
	FPlaceTypeIndex FindPlaceType(FName Id) const;

	const FSimGoodDef&       Good(FGoodIndex I) const { return Goods[I.Value]; }
	const FSimRecipeDef&     Recipe(FRecipeIndex I) const { return Recipes[I.Value]; }
	const FSimJobCatalogDef& Job(FCatalogJobIndex I) const { return Jobs[I.Value]; }
	const FSimPlaceTypeDef&  PlaceType(FPlaceTypeIndex I) const { return PlaceTypes[I.Value]; }

	/** Effectifs et empreinte, une ligne. */
	FString Describe() const;

	// Tables de recherche par nom, remplies par CompileSimCatalog. Utilise FindXxx plutot que de les lire.
	// Jamais PARCOURUES : l'ordre d'un TMap depend de l'historique des ajouts (tuto 0.5, etape 6).
	TMap<FName, int32> GoodByName, RecipeByName, JobByName, PlaceTypeByName;
};

// ---------- Lecture ----------
/** Lit une table JSON (tableau d'objets, champ "Name" = identifiant, comme un export de DataTable).
 *  Table = "Goods", "Recipes", "Jobs" ou "PlaceTypes". Les erreurs nomment la table, la ligne et le champ. */
VOXELAISIMULATIONMODULE_API bool ParseSimCatalogTable(const FString& Table, const FString& Json, FSimCatalogSource& InOut, TArray<FString>& OutErrors);

/** Lit les quatre fichiers <Directory>/Goods.json, Recipes.json, Jobs.json, PlaceTypes.json. */
VOXELAISIMULATIONMODULE_API bool LoadSimCatalogSource(const FString& Directory, FSimCatalogSource& Out, TArray<FString>& OutErrors);

/** Dossier par defaut : <Projet>/Content/SimCatalog. */
VOXELAISIMULATIONMODULE_API FString GetDefaultSimCatalogDirectory();

// ---------- Compilation ----------
/** Compile et VALIDE. Faux s'il y a au moins une erreur (Out est alors inutilisable).
 *  Les avertissements (marchandise ni produite ni consommee...) n'empechent pas la compilation. */
VOXELAISIMULATIONMODULE_API bool CompileSimCatalog(const FSimCatalogSource& Source, FSimCatalog& Out,
	TArray<FString>& OutErrors, TArray<FString>& OutWarnings);

/** Raccourci : lit le dossier par defaut et compile. Nul en cas d'erreur (les erreurs sont loguees). */
VOXELAISIMULATIONMODULE_API TSharedPtr<const FSimCatalog> LoadDefaultSimCatalog();
