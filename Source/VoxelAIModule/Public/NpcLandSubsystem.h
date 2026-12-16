#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sim/SimWorld.h"
#include "NpcLandSubsystem.generated.h"

class AChunckManager;
struct FVoxelBrushOp;

/**
 * La simulation individuelle (FSimWorld), branchee sur le vrai monde. Serveur uniquement. Roadmap PNJ, phase 1.
 *
 * Un SEUL village pour l'instant : ses habitants vivent a l'heure de l'horloge du monde, sur la vraie terre autour de lui.
 * Rien de visible : la foule des villes (VoxelTownLifeModule) n'est ni lue ni changee. On regarde avec les commandes :
 *   VoxelAI.NpcSheet [id]     fiche d'un habitant (sans id : un paysan)
 *   VoxelAI.Land [x y]        la terre sous le joueur, ou en (x, y) metres
 *   VoxelAI.Fields [n]        les parcelles, de la meilleure a la pire
 *   VoxelAI.Village           resume et temps de calcul
 *
 * Deroulement : le plan des villes et l'horloge sont prets -> un thread calcule la grille de terres et cree la population
 * -> le thread principal recoit le tout, puis avance la simulation par petites tranches bornees en temps.
 * La simulation ne connait pas les voxels : ce module lui apporte le terrain (ISimLandSource) et les crateres.
 *
 * PAS ENCORE SAUVEGARDE avec le monde : un redemarrage recree le meme village a partir de la graine. Les crateres, eux,
 * reviennent avec le journal du monde, qui est rejoue ici.
 */
UCLASS()
class VOXELAIMODULE_API UNpcLandSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UNpcLandSubsystem* Get(const UWorld* World);

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	bool IsReady() const { return Village.IsValid(); }
	/** Le village simule, nullptr tant qu'il n'est pas pret. Thread principal seulement. */
	FSimWorld* GetVillage() { return Village.Get(); }

	/** Execute Command tout de suite si le village est pret, sinon des qu'il le sera. */
	void RunWhenReady(TFunction<void(UNpcLandSubsystem&)> Command);
	FString DescribeVillage() const;
	/** Metres du monde sous le premier joueur. Faux sans joueur. */
	bool GetPlayerMeters(FIntPoint& OutMeters) const;

protected:
	// Partie et PIE seulement : pas de population dans le niveau ouvert dans l'editeur.
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	// Ce que le thread de calcul rend. Partage : si le monde est detruit avant la fin, le calcul se termine dans le vide.
	struct FBuildResult
	{
		TUniquePtr<FSimWorld> Village;
		double LandMs = 0.0;
		double PeopleMs = 0.0;
		TAtomic<bool> bDone{ false };
	};

	TWeakObjectPtr<AChunckManager> Manager;
	FDelegateHandle BrushHandle;
	double NextSearchSeconds = 0.0;
	bool bGivenUp = false;                                   // aucun village utilisable : on ne cherche plus

	TSharedPtr<FBuildResult, ESPMode::ThreadSafe> Building;
	TUniquePtr<FSimWorld> Village;
	int32 SiteId = INDEX_NONE;
	double LandMs = 0.0;
	double PeopleMs = 0.0;

	// Mesures : moyenne et pire frame depuis le debut.
	double TickTotalMs = 0.0;
	double TickWorstMs = 0.0;
	int64  TickCount = 0;
	int64  EventCount = 0;

	TArray<TFunction<void(UNpcLandSubsystem&)>> Pending;

	bool TryStartBuild();
	void FinishBuild();
	void AdvanceVillage();
	void HandleBrushOp(const FVoxelBrushOp& Op);
	int32 ApplyOp(const FVoxelBrushOp& Op);
};
