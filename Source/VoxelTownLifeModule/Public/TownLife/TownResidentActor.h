#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLife/TownGesture.h"
#include "TownResidentActor.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTownAnimInstance;
struct FTownBodyLook;

// Ce que fait un habitant affiche, en plus de se tenir ou de marcher : choisi par la foule (TownCrowdGesture.cpp).
struct FTownAct
{
	ETownGesture Gesture = ETownGesture::None;
	bool bMug = false;                       // une chope a la main
	bool bSit = false;                       // assis sur un tabouret (phase 9D)
	bool bLie = false;                       // couche sur le dos : Feet = ses pieds, Yaw = ou ils pointent
	bool bLook = false;                      // il tourne la tete vers LookAt
	FVector LookAt = FVector::ZeroVector;    // cm, monde
};

// Formes des outils : celles du moteur (cylindre, cube, cone), deux couleurs. Les memes pour tous.
struct FTownPropLook
{
	UStaticMesh* Cylinder = nullptr;
	UStaticMesh* Cube = nullptr;
	UStaticMesh* Cone = nullptr;
	UMaterialInterface* Wood = nullptr;
	UMaterialInterface* Metal = nullptr;
	UMaterialInterface* Cloth = nullptr;   // sac de semences
	UMaterialInterface* Straw = nullptr;   // gerbe
};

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
	void SetLook(const FTownBodyLook& Look, float InMeshYaw, const FTownPropLook& Props);
	// A chaque nouvel habitant : qui, sa taille, son vetement.
	void Assign(int32 InResident, uint32 Seed, float HeightCm, UMaterialInstanceDynamic* Cloth, FName ClothSlot);
	// Rendu a la reserve : cache, animation arretee.
	void Release();
	// A chaque image. SpeedCmS = vitesse au sol (0 : arrete). RealSeconds : horloge des gestes. Dt : duree de l'image.
	void Place(const FVector& Feet, float Yaw, float SpeedCmS, const FTownAct& Act, double RealSeconds, float Dt);

	UFUNCTION(BlueprintPure, Category = "Vie des villes") int32 GetResidentIndex() const { return ResidentIndex; }
	USkeletalMeshComponent* GetBody() const { return Body; }
	// Phase 9D : un bandage par partie du corps blessee (2 bits par EFightPart). 0 : aucun.
	void SetWounds(uint8 Wounds);
	// Phase 11E : l'embleme sur la poitrine. Shape vide et Mesh nul : aucun. Mesh : le modele de l'utilisateur.
	void SetEmblem(const FString& Shape, UMaterialInterface* Look, UStaticMesh* Mesh);

private:
	UPROPERTY(VisibleAnywhere, Category = "Vie des villes") TObjectPtr<USkeletalMeshComponent> Body;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PropShaft;   // le manche, la hampe ou la chope
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PropTip;     // le fer

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bandages[4];
	uint8 WoundsShown = 0;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Emblem[2];

	enum class EGait : uint8 { Idle, Walk, Run };   // dans l'ordre des animations de UTownAnimInstance

	UTownAnimInstance* GetAnim() const;
	// Rapproche la pose montree de celle voulue : un geste en remplace un autre sans a-coup.
	void Follow(const FTownGesturePose& Want, float Dt);
	void UpdateProp();

	int32 ResidentIndex = INDEX_NONE;
	float WalkAnimSpeed = 224.f;
	float RunAnimSpeed = 450.f;
	float MeshYaw = -90.f;
	float MeshHeight = 180.f;   // hauteur du maillage a l'echelle 1 (cm)
	float Scale = 1.f;
	EGait Gait = EGait::Idle;
	bool bHasRun = false;
	uint32 Seed = 0;
	FTownGesturePose Pose;      // la pose montree
	bool bFresh = true;         // premiere image : pas de transition
	ETownProp PropShown = ETownProp::None;
	FTownPropLook PropLook;     // maillages et materiaux gardes en vie par la foule
};
