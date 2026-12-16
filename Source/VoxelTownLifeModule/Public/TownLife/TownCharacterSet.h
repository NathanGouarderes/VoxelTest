#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TownCharacterSet.generated.h"

class UAnimSequence;
class UMaterialInterface;
class USkeletalMesh;
class UVoxelBodyAsset;

// Ce qu'il faut pour montrer un habitant d'un sexe : son maillage et ses deux animations (chacun son squelette).
USTRUCT(BlueprintType)
struct FTownBodyLook
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Habitant") TObjectPtr<USkeletalMesh> Mesh;
	UPROPERTY(EditAnywhere, Category = "Habitant") TObjectPtr<UAnimSequence> Idle;
	// Marche « sur place » : c'est le code qui deplace le personnage, l'animation ne doit pas le deplacer aussi.
	UPROPERTY(EditAnywhere, Category = "Habitant") TObjectPtr<UAnimSequence> Walk;
	// Vitesse au sol pour laquelle la marche a ete faite (cm/s, personnage a sa taille d'origine) : la cadence est
	// reglee sur la vitesse reelle divisee par celle-ci, pour que les pieds ne glissent pas.
	UPROPERTY(EditAnywhere, Category = "Habitant") float WalkAnimSpeed = 224.f;
	// Course « sur place » (enfants qui jouent, gens qui fuient) et sa vitesse au sol. Vide : il marche plus vite.
	UPROPERTY(EditAnywhere, Category = "Habitant") TObjectPtr<UAnimSequence> Run;
	UPROPERTY(EditAnywhere, Category = "Habitant") float RunAnimSpeed = 450.f;
	// Corps voxel du meme squelette : pour un habitant sorti de la foule (ATownFighter).
	UPROPERTY(EditAnywhere, Category = "Habitant") TObjectPtr<UVoxelBodyAsset> VoxelBody;
};

// Les personnages de la vie des villes. Un seul fichier : /Game/TownLife/DA_TownCharacters.
UCLASS(BlueprintType)
class VOXELTOWNLIFEMODULE_API UTownCharacterSet : public UDataAsset
{
	GENERATED_BODY()

public:
	// Le fichier /Game/TownLife/DA_TownCharacters (nul s'il manque).
	static UTownCharacterSet* LoadDefault()
	{
		return LoadObject<UTownCharacterSet>(nullptr, TEXT("/Game/TownLife/DA_TownCharacters.DA_TownCharacters"));
	}

	UPROPERTY(EditAnywhere, Category = "Habitants") FTownBodyLook Male;
	UPROPERTY(EditAnywhere, Category = "Habitants") FTownBodyLook Female;
	// Materiau des vetements colores par metier (parametre « Color »). Vide : les materiaux du maillage.
	UPROPERTY(EditAnywhere, Category = "Habitants") TObjectPtr<UMaterialInterface> ClothMaterial;
	// Emplacement de materiau qui recoit cette couleur.
	UPROPERTY(EditAnywhere, Category = "Habitants") FName ClothSlot = TEXT("Cloth");
	// Rotation a ajouter pour que le maillage regarde vers l'avant (les mannequins d'Unreal regardent vers +Y).
	UPROPERTY(EditAnywhere, Category = "Habitants") float MeshYaw = -90.f;
};
