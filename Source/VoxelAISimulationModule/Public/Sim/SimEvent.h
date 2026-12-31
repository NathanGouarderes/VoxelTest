#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

// Types d'evenements. Valeurs SAUVEGARDEES : ne jamais renumeroter, ajouter a la fin.
enum class ESimEventType : uint8
{
	Death           = 0,   // Primary meurt
	MarriageAttempt = 1,   // Primary cherche un conjoint
	Birth           = 2,   // Primary = mere, Secondary = pere
	Housekeeping    = 3,   // menage annuel : aucun personnage
	ActivityEnd = 4,       // Primary = le PNJ. Valide seulement si Seq == State.Activity.EndEventSeq.
	VillageDay  = 5,       // chaque nuit a 3 h : meteo, champs, greniers, gages. Aucun personnage.
	Shock       = 6,       // phase 7 : emotions d'un trou de joueur, distribuees par paquets (World.PendingShocks). Aucun personnage.
	Encounter   = 7,       // phase 8 : Primary et Secondary se rencontrent pendant leur activite (SimBond.h)
	IllnessEnd  = 8,       // phase 8 : la maladie de Primary finit (guerison ou mort). Relit l'etat : perime si elle a change.
	FightStep   = 9,       // phase 9 : l'echange suivant d'un combat, pres d'un joueur seulement. Reserve.
	InjuryEnd   = 10,      // phase 9 : une blessure de Primary finit (guerison, sequelle ou mort). Relit l'etat, comme IllnessEnd.
	PlotStep    = 11,      // phase 9 : l'etape suivante du projet de Primary. Perime si World.Plots dit une autre minute.
	CaseStep    = 12,      // phase 9B : l'etape suivante d'une affaire. Reserve.
	CorpseFound = 13,      // phase 9 : Primary passe la ou git Secondary, et le voit
	Brawl       = 14,      // phase 9 : une dispute tourne aux coups (hors de la decision en cours)
	TripStep    = 15,      // phase 10D : Primary passe un camp, ou arrive. Perime si World.Journeys attend un autre numero
	Ceremony    = 16,      // phase 11A : la fin de la ceremonie, une fois par semaine. Aucun personnage.
	LawArrives  = 17,      // phase 11B : un messager arrive de la capitale. Aucun personnage.
	Assembly    = 18,      // phase 11C : la fin de l'assemblee, le vote. Aucun personnage.
	Feast       = 19,      // phase 11D : la fin d'une fete. Aucun personnage.
	Rescue      = 20,      // phase 12A : Primary meurt sous les gravats, si on ne l'a pas sorti. Sans personnage : une foule qui court, une fausse alerte.
	Count
};

struct FSimEvent
{
	FSimTime      Time = 0;                      // quand il se produit
	uint64        Seq  = 0;                      // unique et croissant : departage les egalites, graine de l'evenement
	ESimEventType Type = ESimEventType::Death;
	FNpcId        Primary;                       // personnage principal
	FNpcId        Secondary;                     // second personnage (le pere d'une naissance), invalide sinon
};

// Ordre TOTAL de la file : le plus tot d'abord, puis le plus petit Seq.
struct FSimEventEarlier
{
	bool operator()(const FSimEvent& A, const FSimEvent& B) const
	{
		return (A.Time != B.Time) ? (A.Time < B.Time) : (A.Seq < B.Seq);
	}
};

// Ce que la chronique retient. Valeurs SAUVEGARDEES : ne jamais renumeroter.
enum class EChronicleType : uint8
{
	Birth    = 0,   // A = enfant, B = mere
	Death    = 1,   // A = defunt
	Marriage = 2,   // A et B = les epoux
	Famine   = 3,   // A = mort de faim
	LandTaken       = 4,   // A = chef du foyer qui prend une terre
	LandDeal        = 5,   // A = celui qui garde la terre, B = celui qui la lui cede contre dedommagement
	LandArbitration = 6,   // A = celui a qui le village la donne, B = le deboute
	LandCleared     = 7,   // A = chef du foyer qui a fini de defricher ou de batir ses terrasses
	Annulment       = 8,   // phase 8 : A = celui qui etait parti, B = celui qui restait ; leur mariage n'existe plus
	Illness         = 9,   // phase 8 : A = mort de maladie
	Childbirth      = 10,  // phase 8 : A = morte en couches, ou nouveau-ne mort dans ses 28 premiers jours
	Wounds          = 11,  // phase 9 : A = mort de ses blessures
	Killing         = 12,  // phase 9 : A = trouve mort, tue. Par qui : la chronique ne le sait pas.
	Fire            = 13,  // phase 9 : A = mort dans l'incendie de sa maison
	Execution       = 14,  // phase 9B : A = mis a mort par la justice
	Disaster        = 15,  // phase 12A : A = mort dans une destruction
	Count
};

// Des DONNEES, pas du texte : le texte se fabrique a l'affichage.
struct FChronicleEntry
{
	FSimTime       Time = 0;
	EChronicleType Type = EChronicleType::Birth;
	FNpcId         A;
	FNpcId         B;
};

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimEvent& Event);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FChronicleEntry& Entry);