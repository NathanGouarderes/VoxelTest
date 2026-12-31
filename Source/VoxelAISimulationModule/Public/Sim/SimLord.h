#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Le seigneur (phase 10C) : une vraie personne, avec une famille et des heritiers.
//
//  La halle reste la place du marche et la BOURSE du domaine. Rien n'est cree : le champart, les droits et les amendes y entrent,
//  la table de sa maison, les soldes et l'aumone en sortent.
//  Avant, une regle nourrissait les pauvres toute seule. Maintenant il decide, une fois par semaine, sur ce qu'on lui RAPPORTE.
// =====================================================================
enum class EAlmsChoice : uint8 { None = 0, Give = 1, Cheap = 2, Lend = 3, Refuse = 4, Count };   // SAUVEGARDE

struct FLordRules
{
	bool  bEnabled = true;               // coupe : exactement la phase 10B

	// ---------- Porter le champart ----------
	int32 CartKg = 300;
	int32 CartTrips = 2;                 // par charretier et par jour
	int32 ServantCarts = 2;              // ses gens a lui, toujours la
	int32 WetFromMm = 5;                 // en dessous, la bache suffit
	int32 WetLossPerMm = 3;              // pour mille de ce qui attend au champ

	// ---------- Sa maison ----------
	int32 TableDays = 28;                // il garde un mois de train de vie dans sa bourse
	int32 TablePerMille = 1500;          // par bouche et par jour, pour mille d'une journee de garde
	int32 TableMaxPerMille = 50;         // jamais plus de cette part de la bourse du domaine a la fois

	// ---------- Ses chantiers : il depense, sinon tout l'argent du village finirait chez lui ----------
	int32 KeepMonths = 4;                // de soldes d'avance. L'avare en garde le triple, le depensier le tiers
	int32 WorksPerMille = 150;           // par mois, de ce qui depasse
	int32 WorksDays = 20;                // journees au plus par adulte et par mois

	// ---------- Vendre et garder ----------
	int32 OnSaleDays = 21;               // toujours de quoi nourrir trois semaines ceux qui n'ont pas de terre
	int32 ReserveDays = 120;             // au-dela, il vend. Son caractere le deplace de 60 jours au plus
	int32 ReserveSpread = 60;

	// ---------- L'aumone ----------
	int32 GiveFrom = 150, CheapFrom = 0, LendFrom = -200;   // Donner moins Garder
	int32 CheapPerMille = 700;
	int32 ReportBias = 400;              // de combien son prevot peut se tromper, pour mille
	int32 TellDays = 30;                 // le village reparle du meme choix apres ce temps
};

struct FSimLord
{
	FLocationId Home;                    // la maison noble
	FLocationId Barn;                    // LordBarn : la reserve
	FLocationId Cart;                    // LordCart : les gerbes du seigneur qui attendent au bord des champs
	FNpcId      Head;
	int32       SinceDay = 0;
	int32       ToldDay = -100000;
	int32       Give = 0, Keep = 0;      // les deux sommes de sa derniere decision, pour la raconter
	int32       Reported = 0;            // foyers dans le besoin, d'apres son prevot
	int32       Needy = 0;               // et en verite. Lu par les essais et les textes de mise au point, jamais par la decision
	uint8       Choice = 0;              // EAlmsChoice
	uint8       ToldChoice = 0;
};

struct FLordStats                        // jamais sauvegarde
{
	int64 Weeks[(int32)EAlmsChoice::Count] = {};
	int64 AlmsKg = 0, CarriedKg = 0, WetKg = 0, TableMoney = 0, WorksMoney = 0;
	int32 Successions = 0;
	FString Story;
};

/** Sa decision, sans le monde autour : une fonction pure, donc trois seigneurs se comparent dans un essai. */
struct FAlmsView
{
	int32 Money = 50, Faith = 50;        // ses valeurs, 0 a 100
	int32 Loyalty = 0, Courage = 0;      // -100 a 100
	int32 NeedyPerMille = 0;             // foyers dans le besoin, d'apres le rapport
	int32 PeopleOpinion = 0;             // ce que l'on pense de lui, -100 a 100
	int32 MissingPerMille = 0;           // ce qui manque a sa reserve
	int32 PriceOverPerMille = 0;         // de combien le grain depasse son prix ordinaire
};
VOXELAISIMULATIONMODULE_API EAlmsChoice ChooseAlms(const FLordRules& Rules, const FAlmsView& View, int32& OutGive, int32& OutKeep);

VOXELAISIMULATIONMODULE_API bool LordOn(const FSimWorld& World);
/** Cree la maison noble (elle est deja dans la population), la grange et la charrette. Les nouveaux lieux vont A LA FIN. */
VOXELAISIMULATIONMODULE_API void EnsureLord(FSimWorld& World, FLocationId NobleHome);
/** Un autre prend sa place, avec sa maison. Invalide : la succession ordinaire, sans le sortant. */
VOXELAISIMULATIONMODULE_API bool ReplaceLord(FSimWorld& World, FNpcId Next);
VOXELAISIMULATIONMODULE_API bool IsNoble(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API void LordVillageDay(FSimWorld& World);
/** La gerbe du seigneur : elle attend au champ, puis on la porte. */
VOXELAISIMULATIONMODULE_API void LordRent(FSimWorld& World, FGoodIndex Crop, int32 Kg);
/** Grain mangeable du domaine : la halle, la grange, et ce qui est en route. */
VOXELAISIMULATIONMODULE_API int64 DomainGrainKg(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool IsDomainPlace(const FSimWorld& World, FLocationId Place);
VOXELAISIMULATIONMODULE_API bool ValidateLord(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeLord(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const TCHAR* AlmsChoiceName(EAlmsChoice Choice);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLord& L);
