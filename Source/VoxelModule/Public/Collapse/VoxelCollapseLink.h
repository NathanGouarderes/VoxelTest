#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VoxelCollapseLink.generated.h"

/**
 * Un par joueur, ajoute par le serveur sur son PlayerController. Ne parle que si un client trouve une autre somme :
 * il demande la ligne, le serveur lui envoie les voxels, par paquets.
 */
UCLASS()
class VOXELMODULE_API UVoxelCollapseLink : public UActorComponent
{
	GENERATED_BODY()
public:
	UVoxelCollapseLink();
	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void ServerAskPatch(int32 Seq);
	UFUNCTION(Client, Reliable)
	void ClientPatchPart(int32 Seq, int32 Part, int32 Parts, const TArray<uint8>& Bytes);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	static constexpr int32 PartBytes = 16 * 1024;
	int32 Budget = 64;                              // SERVEUR : demandes encore acceptees, une de plus par seconde
	double LastGain = 0.0;
	struct FSending { int32 Seq = 0; int32 Next = 0; TArray<uint8> Bytes; };
	TArray<FSending> Sending;                       // SERVEUR : un paquet par image, jamais tout d'un coup
	int32 Getting = -1;                             // CLIENT
	int32 Got = 0;
	TArray<uint8> Buffer;
};
