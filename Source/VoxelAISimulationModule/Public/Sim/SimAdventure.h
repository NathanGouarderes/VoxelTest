#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"

struct FSimWorld;
struct FSimJourney;

// =====================================================================
//  Les aventuriers (phase 10D) : des gens sans terre, courageux et seuls, qui vendent leurs bras pour ce que les autres n'osent pas.
//
//  Quatre contrats : escorter un marchand, chasser une bande, retrouver un disparu, porter une lettre. Aucun donjon.
//  Un contrat est une promesse d'argent : une avance le premier jour, le reste quand c'est fait. Rien n'est cree.
//  La guilde n'existe que si le pays la permet et s'il compte assez d'aventuriers. Elle prend un dixieme et aide les blesses et les veuves.
// =====================================================================

enum class EContract : uint8 { Escort = 0, Hunt = 1, Find = 2, Letter = 3, Count };   // SAUVEGARDE

struct FAdventureRules
{
	bool  bEnabled = true;
	int32 MinAge = 18, MaxAge = 50;
	int32 JoinScore = 330;               // courage x 3, sans conjoint 100, seul chez lui 100, en deuil 200, sans enfant 80
	int32 JoinPerMille = 25;             // par mois, pour celui qui les a
	int32 GroupMax = 5, HuntGroupMin = 2;
	int32 IdleDays = 540;                // sans contrat aussi longtemps, il renonce
	int32 EscortPerDay = 900;            // en deniers de reference, par garde : une journee et demie
	int32 EscortPerMille = 100;          // un marchand n'y met pas plus que cette part de sa charge
	int32 HuntPrize = 6000;              // par hors-la-loi, paye par le domaine
	int32 FindPrize = 4000, LetterPrice = 1500;
	int32 AdvancePerMille = 300;
	int32 FindDays = 20, FindPerMille = 120;   // la chance de trouver, par jour et par personne
	int32 LettersPerMille = 20;          // par semaine : quelqu'un du village ecrit a la ville
	int32 GuildFrom = 20;                // aventuriers dans le pays
	int32 TownPerThousand = 3;           // ceux des villes resumees, comptes et jamais simules
	int32 GuildShare = 100;              // pour mille de chaque contrat
	int32 GuildHelp = 3000;
};

struct FSimAdventurer                    // World.Adventurers, tries par PNJ. 20 octets
{
	FNpcId Npc;
	uint32 Group = 0;                    // le numero de celui qui l'a formee
	int32  SinceDay = 0;
	int32  LastDay = 0;                  // son dernier contrat
	uint16 Kept = 0, Failed = 0;
};
static_assert(sizeof(FSimAdventurer) == 20, "FSimAdventurer : 20 octets");

struct FSimContract                      // World.Contracts, par ordre d'arrivee
{
	EContract   Kind = EContract::Escort;
	uint32      Group = 0;
	FNpcId      Giver;                   // invalide : le domaine
	FNpcId      Target;                  // Find : le disparu. Letter : le porteur. Escort : le marchand
	FLocationId Camp;                    // Hunt
	int32       Price = 0, Advance = 0;
	int32       Day = 0, DueDay = 0;
};

struct FSimGuild
{
	FName  Country;                      // aucun : pas de guilde
	int32  Town = 0;                     // la grande ville ou est sa maison
	int32  SinceDay = 0;
	int64  Money = 0;                    // compte dans TotalMoney
	TArray<FName> Allies;                // vide jusqu'a la phase 14
};

struct FAdventureStats
{
	int64 Joined = 0, LeftIt = 0, Dead = 0, Offered[(int32)EContract::Count] = {}, Kept[(int32)EContract::Count] = {}, Failed[(int32)EContract::Count] = {}, Paid = 0, GuildTook = 0, GuildGave = 0, Outlaws = 0;
	FString Story;
};

/** Un lieu dangereux qui cache un tresor. Aucune mise en oeuvre avant les vrais donjons, sauf une fausse pour les essais.
 *  Ce qui en sortira passera par World.Mint.FromDungeons. */
class IAdventureSite
{
public:
	virtual ~IAdventureSite() = default;
	virtual FIntPoint EntranceMeters() const = 0;
	virtual int32 Danger() const = 0;                              // 0 a 1000
	virtual int64 TreasureLeft() const = 0;                        // en deniers
	int32 DistanceM(FIntPoint From) const { const double X = (double)EntranceMeters().X - From.X, Y = (double)EntranceMeters().Y - From.Y; return (int32)FMath::Sqrt(X * X + Y * Y); }
};

VOXELAISIMULATIONMODULE_API bool  AdventureOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const FSimAdventurer* FindAdventurer(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API int32 AdventureScore(const FSimWorld& World, const FNpcRecord& R);
/** Il s'engage. Faux s'il a une terre, un petit enfant, ou s'il n'a pas l'age. */
VOXELAISIMULATIONMODULE_API bool  BecomeAdventurer(FSimWorld& World, FNpcId Npc);
/** Un marchand part : des gardes, s'il en trouve et si cela vaut le prix. L'avance sort de sa charrette. */
VOXELAISIMULATIONMODULE_API void  HireEscort(FSimWorld& World, FSimJourney& J, int32 Days);
/** Il est rentre, ou il ne rentrera pas. */
VOXELAISIMULATIONMODULE_API void  EndEscort(FSimWorld& World, const FSimJourney& J, bool bSafe);
VOXELAISIMULATIONMODULE_API int32 AdventurersInCountry(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  AdventureVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API const TCHAR* ContractName(EContract Kind);
VOXELAISIMULATIONMODULE_API FString DescribeAdventure(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    ValidateAdventure(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API void    SerializeAdventureBlock(FArchive& Ar, FSimWorld& World);
