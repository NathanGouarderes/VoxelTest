#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "../Npc/CultureProfil.h"
#include "Random/SimSeed.h"

// =====================================================================
//  2a. IDENTIFIANTS DETERMINISTES
//  L'identifiant se CALCULE depuis la position (ville, foyer, membre),
//  jamais depuis l'ordre de creation : un foyer se regenere seul.
// =====================================================================
namespace NpcIdLayout
{
	inline constexpr uint32 MemberBits    = 5;
	inline constexpr uint32 HouseholdBits = 13;
	inline constexpr uint32 TownBits      = 14;
	static_assert(MemberBits + HouseholdBits + TownBits == 32, "FNpcId fait 32 bits");
	inline constexpr uint64 BornFlag = 1ull << 63;

	inline constexpr uint32 MaxMembers    = 1u << MemberBits;     // 32 membres par foyer
	inline constexpr uint32 MaxHouseholds = 1u << HouseholdBits;  // 8 192 foyers par ville
	inline constexpr uint32 MaxTowns      = 1u << TownBits;       // 16 384 villes ; la ville 0 est interdite (Id 0 = "aucun")

}

inline FNpcId MakeNpcId(uint32 TownId, uint32 HouseholdIndex, uint32 MemberIndex)
{
	check(TownId >= 1 && TownId < NpcIdLayout::MaxTowns);        // ville 0 interdite : sinon l'Id 0 existerait
	check(HouseholdIndex < NpcIdLayout::MaxHouseholds);
	check(MemberIndex < NpcIdLayout::MaxMembers);
	FNpcId Id;
	Id.Value = ((uint64)TownId << (NpcIdLayout::HouseholdBits + NpcIdLayout::MemberBits))
		| ((uint64)HouseholdIndex << NpcIdLayout::MemberBits)
		| (uint64)MemberIndex;
	return Id;
}

inline FNpcId MakeBornNpcId(uint64 Serial) // Serial = World.NextBornSerial++
{
	check(Serial < NpcIdLayout::BornFlag);
	FNpcId Id;
	Id.Value = NpcIdLayout::BornFlag | Serial;
	return Id;
}

inline bool IsBornInSimulation(FNpcId Id)
{
	return (Id.Value & NpcIdLayout::BornFlag) != 0;
}

struct FNpcIdParts
{
	uint32 Town = 0;
	uint32 Household = 0;
	uint32 Member = 0;
};

inline FNpcIdParts DecodeNpcId(FNpcId Id)
{
	FNpcIdParts Parts;
	Parts.Member    = Id.Value & (NpcIdLayout::MaxMembers - 1);                              // 5 bits du bas
	Parts.Household = (Id.Value >> NpcIdLayout::MemberBits) & (NpcIdLayout::MaxHouseholds - 1);
	Parts.Town      = Id.Value >> (NpcIdLayout::HouseholdBits + NpcIdLayout::MemberBits);    // 14 bits du haut
	return Parts;
}

// =====================================================================
//  2b. STRUCTURE D'UN FOYER : a chaque role son numero de membre, FIXE.
// =====================================================================
namespace HouseholdLayout
{
	inline constexpr uint32 FounderMale      = 0;
	inline constexpr uint32 FounderFemale    = 1;
	inline constexpr uint32 FirstChild       = 2;
	inline constexpr uint32 MaxChildren      = 6;
	inline constexpr uint32 InLawSpouse      = FirstChild + MaxChildren;   // 8 : conjoint "venu d'ailleurs"
	inline constexpr uint32 FirstGrandchild  = InLawSpouse + 1;            // 9
	inline constexpr uint32 MaxGrandchildren = 6;
	static_assert(FirstGrandchild + MaxGrandchildren <= NpcIdLayout::MaxMembers, "Le foyer depasse les bits de membre");
}

// Reglages de generation. Les valeurs par defaut produisent une population plausible.
struct FPopulationGenParams
{
	uint64     WorldSeed = 0;
	uint32     TownId = 1;                                     // >= 1
	FCultureId Culture;
    FCultureProfile Profile;                                     // statistiques de la culture : moyennes, dispersions, heritabilites
	FSimTime   Now = 0;                                        // l'instant "present" de la generation

	int32 FounderMinAgeYears       = 45;
	int32 FounderMaxAgeYears       = 85;
	int32 MotherMinAgeAtBirthYears = 16;
	int32 MotherMaxAgeAtBirthYears = 45;
	int32 FatherMinAgeAtBirthYears = 16;
	int32 MinBirthGapYears         = 1;
	int32 HeirChancePerMille       = 600;                      // chance qu'un enfant fonde sa famille dans le foyer
	int32 HeirMinAgeYears          = 20;
	int32 FirstNameCount           = 200;                      // taille des listes de noms de la culture
	int32 FamilyNameCount          = 300;

	// Chance de mourir pendant chaque decennie de vie, en pour mille. La derniere vaut pour toutes les suivantes.
	int32 MortalityPerMillePerDecade[11] = { 60, 10, 15, 20, 30, 60, 120, 250, 450, 700, 1000 };
};

// Fonction PURE : ne depend que de ses parametres. Ajoute les membres a Out, dans l'ordre des numeros de membre.
VOXELAISIMULATIONMODULE_API int32 GenerateHousehold(const FPopulationGenParams& Params, uint32 HouseholdIndex, TArray<FNpcRecord>& Out);

// Une ville = ses foyers, du numero 0 a NumHouseholds - 1.
VOXELAISIMULATIONMODULE_API void GenerateTown(const FPopulationGenParams& Params, uint32 NumHouseholds, TArray<FNpcRecord>& Out);

// =====================================================================
//  2c. VALIDATEUR : liste des violations (vide = population coherente).
// =====================================================================
VOXELAISIMULATIONMODULE_API TArray<FString> ValidatePopulation(const TArray<FNpcRecord>& Population, FSimTime Now);

// Resume lisible : nombre d'habitants, de morts, pyramide des ages des vivants.
VOXELAISIMULATIONMODULE_API FString DescribePopulation(const TArray<FNpcRecord>& Population, FSimTime Now);

// Date du deces FUTUR d'une personne vivante a l'instant From. Toujours une date >= From :
// la derniere case de la table de mortalite vaut 1000, la mort finit donc toujours par arriver.
VOXELAISIMULATIONMODULE_API FSimTime DrawFutureDeath(const FPopulationGenParams& P, uint64 Seed, FSimTime BirthTime, FSimTime From);

// Place jusqu'a Wanted naissances dans [Start, End], espacees d'au moins Gap, sans rejet.
VOXELAISIMULATIONMODULE_API int32 PlaceBirths(FSimRandom& Rng, FSimTime Start, FSimTime End, FSimTime Gap,
	int32 Wanted, TArray<FSimTime>& OutBirths);

// Un enfant ne PENDANT la simulation : meme heritage que le generateur, mais Id et graine fournis par le monde.
VOXELAISIMULATIONMODULE_API FNpcRecord BuildNewborn(const FPopulationGenParams& P, FNpcId Id, uint64 Seed,
	FSimTime Birth, const FNpcRecord& Father, const FNpcRecord& Mother);