#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimFight.h"

struct FSimWorld;
struct FSimCase;

// =====================================================================
//  Phase 9C, section 17 : les joueurs devant la loi.
//
//  La simulation ne connait ni la touche appuyee, ni l'ecran. Le SERVEUR du jeu verifie la distance, le delai et la ligne de
//  vue (NpcDeeds.cpp), puis appelle une fonction d'ici. Un joueur est vu, reconnu, soupconne et juge par les memes
//  regles qu'un habitant : memes temoins, memes indices, meme preuve.
//
//  Trois differences, toujours : jamais interroge durement, jamais enferme de force, jamais execute. Condamne, il est SOMME,
//  et il choisit : payer, se rendre, fuir ou refuser.
// =====================================================================

// Valeurs SAUVEGARDEES.
enum class EPlayerLaw : uint8 { Summoned = 0, Held = 1, Outlaw = 2, Count };
enum class EPlayerAnswer : uint8 { Pay = 0, Surrender = 1, Flee = 2, Refuse = 3, Count };
enum class EPlayerStrike : uint8 { Nothing = 0, Flees = 1, Calls = 2, Defends = 3, Down = 4 };

struct FSimPlayerLaw                   // World.PlayerLaw : une ligne par joueur au plus
{
	FNpcId Player, Victim;
	uint32 Case = 0;
	int64  Fine = 0;
	int32  SinceDay = 0;
	uint8  State = 0;                  // EPlayerLaw
	uint8  Fact = 0;                   // EFactType
};

struct FSimPlayerGood { FNpcId Player; FName Good; int32 Quantity = 0; };   // World.PlayerGoods : ce qu'il porte. Compte dans la conservation

struct FPlayerRules
{
	bool  bEnabled = true;
	int32 StrongEnergy = 60000, GraveEnergy = 400000;   // [P] mesure du projet : 2 000 retire 0 a 5 cellules, 400 000 en retire 740
	int32 TakePortions = 6, TakeKg = 5, TakeMoneyPerMille = 100;
	int32 FineDays = 15, GraveFineDays = 90;            // jours de salaire
	int32 WeightWitness = 300;                          // sa parole, a confiance entiere
	int32 HitForgetDays = 1;                            // une plainte par victime et par jour
};

VOXELAISIMULATIONMODULE_API bool PlayersOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool IsPlayerCharacter(const FSimWorld& World, FNpcId Id);
/** Pur : l'energie d'un coup vers une gravite. */
VOXELAISIMULATIONMODULE_API EWoundSeverity StrikeSeverity(const FPlayerRules& Rules, int32 Energy);

/** Le coup a deja ete verifie par le serveur. Nothing : un moins de 16 ans, un mort, ou les joueurs sont coupes. */
VOXELAISIMULATIONMODULE_API EPlayerStrike PlayerStrikes(FSimWorld& World, FNpcId Player, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, FIntPoint Meters);
/** Prend un peu de nourriture ; s'il n'y en a pas, quelques pieces. Rien n'est cree : le bien passe dans son sac. */
VOXELAISIMULATIONMODULE_API int32 PlayerTakes(FSimWorld& World, FNpcId Player, FLocationId Where);
/** Rend a cette maison ce qu'il y a pris. */
VOXELAISIMULATIONMODULE_API int32 PlayerReturns(FSimWorld& World, FNpcId Player, FLocationId Where);

/** La justice l'a condamne. Remplace la peine : il choisira. */
VOXELAISIMULATIONMODULE_API void SummonPlayer(FSimWorld& World, FNpcId Player, const FSimCase& Case);
VOXELAISIMULATIONMODULE_API const FSimPlayerLaw* FindPlayerLaw(const FSimWorld& World, FNpcId Player);
/** Faux : ce choix n'est pas possible (pas de sommation, ou pas assez d'argent). */
VOXELAISIMULATIONMODULE_API bool PlayerAnswers(FSimWorld& World, FNpcId Player, EPlayerAnswer Answer);
/** Il sort du cachot : au bout du temps, il est quitte ; avant, il devient hors-la-loi. */
VOXELAISIMULATIONMODULE_API void PlayerLeavesJail(FSimWorld& World, FNpcId Player, bool bServed);

/** Sa parole au prevot. Une par joueur et par affaire. Faux : refusee. Il peut mentir. */
VOXELAISIMULATIONMODULE_API bool PlayerTestifies(FSimWorld& World, FNpcId Player, uint32 CaseId, FNpcId Against);
/** Appele par la justice quand des habitants ont prouve qui c'etait : celui qui avait nomme un autre a menti. */
VOXELAISIMULATIONMODULE_API void CheckPlayerWitnesses(FSimWorld& World, uint32 CaseId);

VOXELAISIMULATIONMODULE_API int32 CountPlayerGood(const FSimWorld& World, FNpcId Player, FName Good);
VOXELAISIMULATIONMODULE_API void AddPlayerGood(FSimWorld& World, FNpcId Player, FName Good, int32 Quantity);   // SimTheft.cpp seulement
VOXELAISIMULATIONMODULE_API bool ValidatePlayers(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPlayerLaw& L);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPlayerGood& G);
