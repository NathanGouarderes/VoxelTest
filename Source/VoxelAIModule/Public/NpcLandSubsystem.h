#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sim/SimWorld.h"
#include "Sim/SimFieldView.h"
#include "NpcLandSubsystem.generated.h"

class AChunckManager;
class ANpcFieldViewActor;
class APlayerController;
struct FVoxelBrushOp;

/**
 * La simulation individuelle (FSimWorld), branchee sur le vrai monde. Serveur uniquement. Roadmap PNJ, phase 1.
 *
 * Un SEUL village pour l'instant : ses habitants vivent a l'heure de l'horloge du monde, sur la vraie terre autour de lui.
 * Phase 5 : ce qui se voit des champs (SimFieldView.h) part vers toutes les machines par ANpcFieldViewActor ; la vie des
 * villes y dessine les sillons et les paysans a la place de ses propres champs pour ce village. On regarde aussi avec :
 *   VoxelAI.NpcSheet [id]     fiche d'un habitant (sans id : un paysan)
 *   VoxelAI.Land [x y]        la terre sous le joueur, ou en (x, y) metres
 *   VoxelAI.Fields [n]        les parcelles, de la meilleure a la pire
 *   VoxelAI.Village           resume et temps de calcul
 *   VoxelAI.Rumour, .Tell, .Infect, .Bonds, .Family   phase 8 : rumeurs, conversations, maladies, liens, couples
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
	void ReadOldDamage();                                        // phase 12A : les trous d'avant cette partie
	bool bOldDamageRead = false;

	/** Execute Command tout de suite si le village est pret, sinon des qu'il le sera. */
	void RunWhenReady(TFunction<void(UNpcLandSubsystem&)> Command);
	FString DescribeVillage() const;
	/** La simulation a change hors de son pas (une commande, une fuite) : la vue des champs sera relue a la prochaine frame. */
	void NoteVillageChanged() { ++EventCount; }
	/** Le dossier de ce joueur dans la simulation (cree au besoin) : le meme pour ses trous et pour ce qu'il entend. */
	FNpcId NpcOfPlayer(const APlayerController& PC);
	AChunckManager* GetManager() const { return Manager.Get(); }
	ANpcFieldViewActor* GetFieldActor() const { return FieldActor.Get(); }
	/** Metres du monde sous le premier joueur. Faux sans joueur. */
	bool GetPlayerMeters(FIntPoint& OutMeters) const;

	/** Phase 12A : LA porte du combat (serveur). Creuse vraiment, puis tout le reste suit : victimes, batiments, temoins, peur.
	 *  Author : NpcOfPlayer(PC), l'identite d'un habitant, ou rien si personne ne sait. Rend faux chez un client. */
	bool Attack(const FVector& CenterCm, float RadiusM, int32 Energy, FNpcId Author = FNpcId(), EAttackKind Kind = EAttackKind::Blast, bool bMasked = false);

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

	// Phase 5 : la vue des champs, refaite quand la simulation a traite des evenements ou change de jour.
	TWeakObjectPtr<ANpcFieldViewActor> FieldActor;
	FSimFieldView FieldView;
	int64  FieldViewEvents = -1;                             // EventCount a la derniere relecture
	int64  FieldViewDay = -1;
	int32  FieldViewReads = 0;
	double FieldViewMsTotal = 0.0;
	double FieldViewMsWorst = 0.0;
	void RefreshFieldView();

	bool TryStartBuild();
	void FinishBuild();
	void AdvanceVillage();
	void HandleBrushOp(const FVoxelBrushOp& Op);
	bool DigForBuried(const FVoxelBrushOp& Op, int32 VoxCm);   // vrai : ce trou degage quelqu'un, personne n'en accuse le joueur
	void StrikeVillage(const FVoxelBrushOp& Op, int32 VoxCm, TArray<TPair<FLocationId, int32>>&& Missing);   // phase 12A
	// Pose par Attack pendant qu'il creuse : l'evenement du terrain ne dit ni qui, ni avec quoi.
	const FSimAttack* Striking = nullptr;
	// Phase 12B : ce que les voxels disent d'une chute, traduit pour la simulation.
	void HandleCollapse(const struct FCollapseNews& News);
	void AskOldStates();
	void PlacesOf(TConstArrayView<struct FCollapsePart> Parts, TArray<struct FSimFallen>& Out) const;
	bool CollapsesAreTold() const;
	FDelegateHandle CollapseHandle;
	FNpcId LastStriker;                                          // l'auteur du lot en cours, si son crime n'est pas deja dans le registre
	double WaitSince = 0.0;
	int32 ReactionBatch = 0;                                 // tant qu'il reste des gens a faire choisir, l'heure du village attend
	int32 ApplyOp(const FVoxelBrushOp& Op);
	// Phase 8C : qui a creuse ce trou ? Les habitants accusent le joueur qu'ils voient.
	void AccuseDigger(FIntPoint HoleMeters);
	int64 LastHoleMinute = -1;
	FIntPoint LastHoleMeters = FIntPoint::ZeroValue;
};
