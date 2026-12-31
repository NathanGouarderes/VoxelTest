#pragma once

#include "CoreMinimal.h"
#include "Sim/SimGroup.h"
#include "Sim/SimAssembly.h"
#include "Sim/SimBondage.h"
#include "Sim/SimRank.h"
#include "Sim/SimPlaces.h"

struct FSimWorld;
struct FSimDate;

// Phase 11C : ce que font les groupes. La donnee est dans SimGroup.h, l'assemblee dans SimAssembly.h.

struct FSocietyRules
{
	bool           bEnabled = true;      // coupe : exactement la phase 11B
	FGroupRules    Groups;
	FAssemblyRules Assembly;
	FRankRules     Rank;
	FBondageRules     Bond;
};

/** Ce que ce groupe vaut pour lui, sans le monde autour. Au-dessus de 0 : il y gagne. */
struct FGroupGainView
{
	EGroupKind Kind = EGroupKind::Craft;
	bool  bFits = false;                 // meme metier, meme ecole, meme secret
	int32 Members = 0;
	int32 LikesHead = 0;                 // -100 a 100
	int32 Dues = 0;                      // ce qu'il paie, pour mille de sa bourse ordinaire
	int32 Faith = 50, Curiosity = 0, Discipline = 0, Courage = 0, Sociability = 0;
	bool  bNeedsIt = false;              // il se cache, on le tient, ou il est pauvre
};
VOXELAISIMULATIONMODULE_API int32 GroupGain(const FGroupGainView& View);
VOXELAISIMULATIONMODULE_API int32 GroupGainOf(const FSimWorld& World, const FNpcRecord& Record, const FSimGroup& Group);

VOXELAISIMULATIONMODULE_API bool SocietyOn(const FSimWorld& World);
/** Les bandes suivent les camps des hors-la-loi. A appeler des qu'un camp change ; vrai meme si la phase est coupee. */
VOXELAISIMULATIONMODULE_API void SyncBands(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SerializeSocietyBlock(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API void ResetSociety(FSimWorld& World);
VOXELAISIMULATIONMODULE_API int64 SocietyMoney(const FSimWorld& World);      // caisses des groupes, guet, pecules
VOXELAISIMULATIONMODULE_API bool ValidateSociety(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeSociety(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SocietyVillageDay(FSimWorld& World, const FSimDate& Date);
/** Deux personnes viennent de se parler : l'une pense peut-etre a fonder quelque chose, ou invite l'autre. */
VOXELAISIMULATIONMODULE_API void SocietyMeeting(FSimWorld& World, FNpcId A, FNpcId B);
/** La guilde de ce metier donne son avis sur un nouvel atelier. Vrai aussi quand elle n'existe pas. */
VOXELAISIMULATIONMODULE_API bool GuildAllowsShop(FSimWorld& World, const FNpcRecord& Who, const FSimJobDef& Job);
/** Ce qu'un membre ajoute a la qualite de son ouvrage, et le prix sous lequel il ne vend pas. */
VOXELAISIMULATIONMODULE_API int32 GuildQualityPerMille(const FSimWorld& World, const FNpcRecord& Who);
VOXELAISIMULATIONMODULE_API int32 GuildFloorPerMille(const FSimWorld& World, const FNpcRecord& Seller);
/** Les personnes que celui-ci connait dans sa societe secrete : trois au plus, toujours les memes. */
VOXELAISIMULATIONMODULE_API void SecretMatesOf(const FSimWorld& World, FNpcId Npc, TArray<FNpcId>& Out);
/** Un membre d'une societe secrete peut aider cette maison a passer la frontiere. Invalide : personne. */
VOXELAISIMULATIONMODULE_API FNpcId SecretHelper(const FSimWorld& World, FNpcId Fugitive);
/** L'origine du groupe, racontee : le fondateur, l'annee, la raison. Toujours la meme pour le meme groupe. */
VOXELAISIMULATIONMODULE_API FString GroupPast(const FSimWorld& World, const FSimGroup& Group);
