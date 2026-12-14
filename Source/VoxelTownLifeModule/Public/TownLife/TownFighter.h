#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "TownLife/TownPopulation.h"
#include "TownFighter.generated.h"

class UMaterialInterface;
class UVoxelBodyComponent;

// =====================================================================
//  VIE DES VILLES, phase 6 : un habitant SORTI DE LA FOULE, que l'on peut frapper.
//
//  Dans la foule, un habitant n'est qu'un calcul (emploi du temps) montre par chaque machine : on ne peut pas le
//  toucher. Ici il devient un VRAI acteur, cree par le serveur et replique : capsule (on ne le traverse pas),
//  maillage anime et corps voxel (UVoxelBodyComponent, celui que le coup de poing sait creuser).
//
//  Le maillage est CACHE (bVisible = false) : ce sont les cubes, attaches aux os, que l'on voit. Il continue de
//  calculer ses os (voir SetRefreshBonesWhenHidden), sinon les cubes resteraient figes.
//
//  Chaque machine « reserve » l'habitant aupres de UTownLifeSubsystem : sa foule ne le montre plus.
// =====================================================================
UCLASS(NotPlaceable, Transient)
class VOXELTOWNLIFEMODULE_API ATownFighter : public ACharacter
{
	GENERATED_BODY()

public:
	ATownFighter();

	// Serveur, entre SpawnActorDeferred et FinishSpawning : qui est cet habitant.
	void InitResident(const FTownResident& Resident);

	uint32 GetResidentSeed() const { return ResidentSeed; }
	UVoxelBodyComponent* GetVoxelBody() const { return VoxelBody; }
	// Nombre de cubes affiches (0 : serveur dedie, ou corps voxel absent).
	int32 CountCubes() const;
	// Faux : le reglage par defaut d'un ACharacter (les os ne sont recalcules que si le maillage est rendu) ; les
	// cubes d'un maillage cache se figent alors. Vrai : les os sont toujours recalcules. Debug : TownLife.Fighter bones.
	void SetRefreshBonesWhenHidden(bool bRefresh);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Avant BeginPlay du corps voxel : maillage, animation, taille, asset du corps.
	void ApplyLook();
	// Apres : couleurs des cubes et maillage cache.
	void PaintCubesAndHideMesh();

	UPROPERTY(VisibleAnywhere, Category = "Habitant") TObjectPtr<UVoxelBodyComponent> VoxelBody;

	// Repliques une fois, a l'apparition : ils suffisent a chaque machine pour batir le meme personnage.
	UPROPERTY(Replicated) uint32 ResidentSeed = 0;
	UPROPERTY(Replicated) uint8 TradeIndex = 0;
	UPROPERTY(Replicated) bool bFemale = false;
	UPROPERTY(Replicated) uint8 HeightCm = 170;

	UPROPERTY() TObjectPtr<UMaterialInterface> ClothMaterial;
};
