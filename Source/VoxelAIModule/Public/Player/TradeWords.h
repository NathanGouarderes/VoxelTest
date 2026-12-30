#pragma once

#include "CoreMinimal.h"
#include "Sim/SimPlayerTrade.h"

// =====================================================================
//  Phase 10E, section 25 : une phrase de joueur devient une demande, identique a celle d'un bouton.
//
//  Trois lecteurs possibles, un seul resultat. D'abord des regles (ici) : elles suffisent pour « Je te prends deux faux pour
//  trente deniers ». Sinon, le modele de langage du SERVEUR, s'il y en a un : il ne rend qu'un petit JSON, relu ici avec la
//  meme mefiance. Dans tous les cas le joueur voit ce qui a ete compris et le confirme avant que cela compte.
//
//  La limite du vendeur n'est connue d'aucune fonction de ce fichier : elle ne peut donc pas partir dans une demande au modele.
// =====================================================================
struct FTradeGoodName { FName Good; FString Text; };          // le nom du catalogue, et celui que l'on lit

struct FTradeHeard
{
	bool bUnderstood = false;
	FTradeOffer Offer;
};

namespace TradeWords
{
	constexpr int32 MaxChars = 200;

	/** Minuscules, sans accents, sans ponctuation, bornee a 200 caracteres. */
	VOXELAIMODULE_API FString Clean(const FString& Said);
	/** Les regles. bSelling : ce que le joueur etait en train de faire. */
	VOXELAIMODULE_API FTradeHeard Read(const FString& Said, TConstArrayView<FTradeGoodName> Goods, bool bSelling, FName Current);
	/** Une courte liste de mots, francais et anglais. Le serveur s'en sert ; le client n'a pas son mot a dire. */
	VOXELAIMODULE_API bool IsRude(const FString& Said);

	/** La demande au modele : les biens de l'etal, puis la phrase dans son propre champ. */
	VOXELAIMODULE_API FString BuildRequest(const FString& Said, TConstArrayView<FTradeGoodName> Goods, const FString& Model);
	/** Sa reponse. Un champ inconnu, un bien absent, un nombre impossible : rien n'est compris. */
	VOXELAIMODULE_API FTradeHeard ReadModel(const FString& Answer, TConstArrayView<FTradeGoodName> Goods);

	/** Ce que le vendeur repond, et ce que l'on a compris. Phrases preparees. */
	VOXELAIMODULE_API FString Say(const FTradeAnswer& A, const FString& Good, bool bSell);
	VOXELAIMODULE_API FString Understood(const FTradeOffer& O, const FString& Good);
}
