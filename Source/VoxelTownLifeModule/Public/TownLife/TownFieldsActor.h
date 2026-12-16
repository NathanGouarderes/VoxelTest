#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLife/TownFields.h"
#include "TownFieldsActor.generated.h"

class AChunckManager;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;
struct FTownPopulation;

// =====================================================================
//  VIE DES VILLES, phase 9 : ce qu'on VOIT dans les champs de CETTE machine.
//
//  La terre nue fait partie du terrain (FSettlementPlan::FillFieldSurfaces) : elle se voit a toute distance. Ici, ce qui
//  change avec les jours, pose dessus, sans collision et jamais replique :
//   - de pres (TownLife.FieldsNear) : sillons, pousses, epis, chaume et gerbes, plante par plante ;
//   - de loin (TownLife.FieldsRadius) : le couvert, en grands morceaux ; la terre labouree est celle du terrain.
//  Un lopin n'est refait que quand son etat change (un metre de sillon, un palier de pousse), dans un budget de temps
//  par image. Les trous creuses par les joueurs emportent les plantes.
// =====================================================================
UCLASS(NotPlaceable, Transient)
class VOXELTOWNLIFEMODULE_API ATownFieldsActor : public AActor
{
	GENERATED_BODY()

public:
	ATownFieldsActor();

	void UpdateFields(const FTownPopulation& Pop, const AChunckManager& Manager, double GameSeconds, const TArray<FVector>& ViewersCm);
	// Le terrain a ete creuse (ou bouche) ici : les plantes de cet endroit disparaissent.
	void NoteDig(const FTownPopulation& Pop, const FVector& Cm, float RadiusCm);
	// La population a change (nouveau plan) : les numeros de champ ne veulent plus rien dire. Les trous sont gardes.
	void ForgetPopulation();
	void HideAll();
	FString DescribeStats() const;

private:
	enum EPiece : uint8
	{
		Piece_Ridge, Piece_Wheat, Piece_Oats, Piece_Beans, Piece_Cabbage, Piece_Stubble, Piece_Sheaf, Piece_Weeds, Piece_Canopy, Piece_Count
	};
	struct FStripView
	{
		int32 Key = -1;                 // l'etat dessine
		bool bNear = false;
		int32 Comp[Piece_Count];        // rang dans Pool (INDEX_NONE : rien)
		TArray<float> Ground;           // sol (cm) aux noeuds [rang + 1] x [tous les 2 m] ; vide tant qu'il n'est pas vu de pres
		FStripView() { for (int32& C : Comp) C = INDEX_NONE; }
	};
	struct FWant { int64 Id = 0; int32 Key = 0; float Dist = 0.f; bool bNear = false; FTownStripState State; int32 Workers = 0; };

	bool EnsureMeshes();
	void BuildStrip(const FSettlementField& Field, int32 Strip, const FWant& W, const AChunckManager& Manager, FStripView& View);
	void ReleaseStrip(FStripView& View);
	void SetPiece(FStripView& View, EPiece Piece, const TArray<FTransform>& Xf, const TArray<FLinearColor>& Colors);

	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> Meshes;                       // [EPiece]
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Looks;                 // 0 cultures, 1 terre
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Pool;       // tous les composants crees
	TArray<int32> Free[Piece_Count];
	TMap<int64, FStripView> Views;                                            // champ << 32 | lopin
	struct FHole { FVector Cm; float Radius; };
	TArray<FHole> Holes;
	bool bMeshesTried = false;
	double NextScanReal = 0.0;
	TArray<FWant> Todo;
	double BuildMsMax = 0.0, BuildMsTotal = 0.0;
	int32 Builds = 0;
};
