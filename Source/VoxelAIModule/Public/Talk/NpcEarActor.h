#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Talk/TalkScene.h"
#include "NpcEarActor.generated.h"

// =====================================================================
//  PNJ, phase 8D : l'oreille d'un joueur. Un acteur par joueur, qui n'existe que chez lui et sur le serveur.
//
//  C'est le SEUL chemin par lequel une phrase quitte le serveur. Un joueur trop loin, ou derriere un mur, ne recoit pas un
//  texte cache : il ne recoit rien.
// =====================================================================
UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcEarActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcEarActor();
	virtual void Tick(float DeltaTime) override;
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;

	/** Ce que ce joueur entend. bFinal : dit autrement que prevu, un texte ecrit chez le joueur ne vaut plus. */
	UFUNCTION(Client, Reliable) void ClientHear(uint32 Serial, uint8 Line, uint32 Npc, const FString& Speaker, const FString& Text, float Seconds, bool bLow, bool bFinal);
	/** Le serveur n'a pas de modele : ce joueur peut ecrire avec le sien, a partir de ce qu'il a le droit d'entendre. */
	UFUNCTION(Client, Reliable) void ClientScene(const FTalkScene& Scene);
	/** Seules choses que le joueur dit au serveur : sa langue, et s'il a un modele. */
	UFUNCTION(Server, Reliable) void ServerSetListener(ETalkLanguage InLanguage, bool bInHasModel);

	ETalkLanguage Language = ETalkLanguage::French;    // serveur
	bool bHasModel = false;
	int32 LinesSent = 0;                               // serveur : pour verifier que rien ne part a qui n'entend pas

private:
	double NextTell = 0.0;
	int32 Told = -1;
	bool bLocalModel = false;
	bool bLocalModelKnown = false;
};
