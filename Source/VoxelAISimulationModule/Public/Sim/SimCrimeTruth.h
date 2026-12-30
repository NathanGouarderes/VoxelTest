#pragma once

#include "Sim/SimCrimeBook.h"

struct FSimWorld;

// =====================================================================
//  LA VERITE. N'incluez ce fichier QUE pour executer un acte, sauvegarder, afficher la fiche de debug ou essayer.
//  L'enquete, le juge, la vengeance et la conversation n'ont pas le droit : l'essai Crime.TruthIsLocked lit les sources
//  et echoue si un autre fichier l'inclut.
// =====================================================================
struct VOXELAISIMULATIONMODULE_API FCrimeTruth
{
	static uint32 Record(FSimWorld& World, FSimCrime Crime);          // donne l'Id et la date
	static const TArray<FSimCrime>& Rows(const FSimWorld& World);
	static TArray<FSimCrime>& MutableRows(FSimWorld& World);          // essais seulement : echanger un coupable en secret
	static int32 ThiefCount(const FSimWorld& World, FNpcId Npc);
	static int32 ThiefLastDay(const FSimWorld& World, FNpcId Npc);    // tres ancien s'il n'a jamais vole
	static void  ThiefScared(FSimWorld& World, FNpcId Npc, int32 UntilDay);   // surpris : il se tient tranquille
	static void  ThiefSucceeded(FSimWorld& World, FNpcId Npc);
	static void  Serialize(FArchive& Ar, FSimCrimeBook& Book);
	static FString Describe(const FSimWorld& World, int32 MaxLines);
};
VOXELAISIMULATIONMODULE_API const TCHAR* CrimeKindName(ECrimeKind Kind);
