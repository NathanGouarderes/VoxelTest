#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// =====================================================================
//  PNJ, phase 11E : ce qu'un joueur a ENTENDU dire des religions. Avec qui l'a dit, et quand.
//
//  Vrai ou faux : la page ne corrige jamais personne. Deux versions contraires restent cote a cote.
//  Ces lignes ne servent qu'au joueur : aucune regle de la simulation ne les lit.
// =====================================================================
enum class EHeard : uint8
{
	None = 0,
	Opening = 1,      // ce qu'une ecole enseigne
	Prayer = 2,
	Sermon = 3,       // Subject : ce que disait le sermon
	Assembly = 4,     // Subject : ETopic ; Side : pour ou contre
	Fact = 5,         // quelqu'un a raconte quelque chose qui touche a la foi. Subject : EFactType
	Count
};

struct FSimHeard                         // World.Heard, dans l'ordre ou c'est arrive
{
	FNpcId Player, Who, About;
	int32  Day = 0;
	FName  School;                        // celle de celui qui parle, telle qu'il la montre. None : aucune
	uint8  Kind = 0;                      // EHeard
	uint8  Subject = 0;
	uint8  Variant = 0;                   // lequel des textes
	uint8  Degree = 0;                    // Fact : 0 vu, 1 on m'a dit, 2 il parait
	int8   Side = 0;
	bool   Same(const FSimHeard& O) const { return Player == O.Player && Who == O.Who && About == O.About && School == O.School && Kind == O.Kind && Subject == O.Subject && Variant == O.Variant && Side == O.Side; }
};

namespace Heard
{
	constexpr int32 MaxPerPlayer = 200;
	/** Un type de fait qui parle de religion : seuls ceux-la entrent dans la page. */
	VOXELAISIMULATIONMODULE_API bool IsAboutFaith(uint8 FactType);
	/** Garde la ligne. La meme chose, de la meme personne : la date change, c'est tout. */
	VOXELAISIMULATIONMODULE_API void Keep(FSimWorld& World, const FSimHeard& Line);
	VOXELAISIMULATIONMODULE_API void Of(const FSimWorld& World, FNpcId Player, TArray<FSimHeard>& Out);
	/** Deux versions contraires de la meme chose : la page les met cote a cote, sans dire qui a raison. */
	VOXELAISIMULATIONMODULE_API bool Contrary(const FSimHeard& A, const FSimHeard& B);
	/** La cle du texte, dans Speeches_fr.csv et Speeches_en.csv. Vide pour un fait. */
	VOXELAISIMULATIONMODULE_API FString SpeechKey(const FSimHeard& Line);
	/** Un joueur assiste a une ceremonie : trois presents le remarquent, au plus. C'est un fait, sans jugement. */
	VOXELAISIMULATIONMODULE_API int32 NoticeStranger(FSimWorld& World, FNpcId Player);
}

VOXELAISIMULATIONMODULE_API void SerializeHeard(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateHeard(const FSimWorld& World, FString& OutError);
