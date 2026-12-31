#pragma once

#include "CoreMinimal.h"

struct FSimWorld;

// =====================================================================
//  LA VRAIE PUISSANCE DES « DIEUX » ET DES GRANDS MAITRES (phase 11D, 18.3)
//
//  Personne ne la connait avant de les affronter. Cet en-tete est donc PRIVE au module, et quatre fichiers seulement ont le droit de l'inclure :
//  SimLegendTruth.cpp, SimLegend.cpp (il pose le pointeur, sans rien lire), et les essais. VoxelSim.Legend.SecretKept le verifie.
//  Rien ici ne doit atteindre : le reseau, un journal, une fiche, une sauvegarde, une demande au modele de langage, un recit.
//  Aucune REGLE de la simulation ne la lit non plus : si le monde changeait avec elle, l'observer la revelerait.
// =====================================================================
struct FLegendTruth
{
	TMap<FName, int64> Own;                  // par cle, « dieux » et grands maitres. Recherche seulement
};

namespace LegendLimits
{
	constexpr int64 GodMin = 2000, GodMax = 8000;
	constexpr int64 MasterMin = 20000;       // au-dessus du plus fort « dieu » possible : 8 000 + 5 000
}

/** Lit Content/SimServer/LegendSecrets.json. Absent : aucune valeur, et le jeu marche. Les messages d'erreur ne contiennent JAMAIS une valeur. */
bool ParseLegendTruth(const FString& Json, const FSimWorld& World, FLegendTruth& Out, TArray<FString>& OutErrors);
/** La force d'un « dieu », avec ce que lui donnent ses fideles ; celle d'un grand maitre, seule. -1 : non remplie. */
int64 LegendForce(const FSimWorld& World, FName Key);
