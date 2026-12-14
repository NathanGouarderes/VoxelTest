#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownResidentActor.generated.h"

class UAnimSequence;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
struct FTownBodyLook;

// =====================================================================
//  Un habitant proche, en personnage anime. Local a la machine (non replique), sans collision : c'est la meme
//  personne que la silhouette, seul l'habillage change. ResidentIndex dit qui c'est dans la population.
//  Les acteurs sont reutilises : quand un habitant s'eloigne, le sien sert au suivant (du meme sexe).
// =====================================================================
UCLASS(NotPlaceable, Transient)
class VOXELTOWNLIFEMODULE_API ATownResidentActor : public AActor
{
	GENERATED_BODY()

public:
	ATownResidentActor();

	// Une fois a la creation : le maillage (le sexe ne change plus ensuite).
	void SetLook(const FTownBodyLook& Look, float InMeshYaw);
	// A chaque nouvel habitant : qui, sa taille, son vetement.
	void Assign(int32 InResident, uint32 Seed, float HeightCm, UMaterialInstanceDynamic* Cloth, FName ClothSlot);
	// Rendu a la reserve : cache, animation arretee.
	void Release();
	// A chaque image. SpeedCmS = vitesse au sol (0 : arrete).
	void Place(const FVector& Feet, float Yaw, float SpeedCmS);

	UFUNCTION(BlueprintPure, Category = "Vie des villes") int32 GetResidentIndex() const { return ResidentIndex; }
	USkeletalMeshComponent* GetBody() const { return Body; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Vie des villes") TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<UAnimSequence> Idle;
	UPROPERTY() TObjectPtr<UAnimSequence> Walk;

	int32 ResidentIndex = INDEX_NONE;
	float WalkAnimSpeed = 224.f;
	float MeshYaw = -90.f;
	float MeshHeight = 180.f;   // hauteur du maillage a l'echelle 1 (cm)
	float Scale = 1.f;
	bool bWalking = false;
	bool bPlaying = false;      // une animation est lancee
	float Start01 = 0.f;        // ou commencer l'animation (0..1) : pour que la foule ne bouge pas a l'unisson
};
