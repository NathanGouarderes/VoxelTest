#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "PNJBase.generated.h"

class UNpcArchetype;
class UVoxelBodyComponent;

/**
 * PNJ INCARNE : la "coquille" d'un personnage pres d'un joueur.
 *
 * Pourquoi ACharacter et pas AActor (tuto "Architecture d'un PNJ", phase 0) :
 *  - un AAIController ne peut posseder qu'un APawn : sans pawn, pas de MoveTo ;
 *  - ACharacter fournit capsule, skeletal mesh, et un mouvement deja replique et lisse chez les clients.
 *
 * Volontairement MINCE : corps, controleur, identite. Pas "tout ce qu'un PNJ sait faire".
 *  - ce qui differe d'un type a l'autre (mesh, corps voxel, taille, vitesse) = UNpcArchetype (une DONNEE) ;
 *  - la facon de decider = le controleur (AVoxelAIController) ;
 *  - une capacite (se battre, forger) = un composant, ajoute ou retire en jeu.
 *
 * Le mouvement est un UVoxelCharacterMovementComponent : le PNJ tient sur les DONNEES du terrain
 * meme quand le mesh/la collision de son chunk n'existe pas encore (meme sol que les joueurs).
 *
 * Cycle de vie cote serveur (UNpcSpawnSubsystem::SpawnNpc) :
 *   SpawnActorDeferred (constructeur) -> ApplyArchetype + SetSimNpcId -> FinishSpawning (BeginPlay).
 * Cote client : l'acteur est cree depuis sa classe, puis Archetype arrive par replication
 * -> OnRep_Archetype -> meme code d'application, AVANT BeginPlay (proprietes initiales).
 */
UCLASS(Blueprintable)
class VOXELAIMODULE_API APNJBase : public ACharacter
{
	GENERATED_BODY()

public:
	APNJBase(const FObjectInitializer& ObjectInitializer);

	/**
	 * Applique un archetype : mesh, anim, capsule, decalage du mesh, corps voxel, vitesse.
	 * SERVEUR : a appeler entre SpawnActorDeferred et FinishSpawning (avant BeginPlay).
	 * L'appeler deux fois avec le meme archetype donne le meme resultat qu'une fois.
	 * Renvoie false si l'archetype est nul ou si le corps voxel a refuse le changement (BeginPlay deja passe).
	 */
	UFUNCTION(BlueprintCallable, Category = "PNJ")
	bool ApplyArchetype(UNpcArchetype* NewArchetype);

	UFUNCTION(BlueprintPure, Category = "PNJ")
	UNpcArchetype* GetArchetype() const { return Archetype; }

	UFUNCTION(BlueprintPure, Category = "PNJ")
	UVoxelBodyComponent* GetVoxelBody() const { return VoxelBody; }

	/** Lien vers le dossier de simulation (FNpcId::Value). 0 = aucun. Serveur seulement, non replique. */
	void SetSimNpcId(uint32 InId) { SimNpcId = InId; }
	uint32 GetSimNpcId() const { return SimNpcId; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	/** Arrive chez le client quand Archetype est recu. Meme chemin de code que le serveur. */
	UFUNCTION()
	void OnRep_Archetype();

	/** Replique UNE fois, a la creation (COND_InitialOnly) : l'archetype ne change jamais ensuite. */
	UPROPERTY(ReplicatedUsing = OnRep_Archetype, VisibleInstanceOnly, Category = "PNJ")
	TObjectPtr<UNpcArchetype> Archetype;

	/** Le corps voxel. Son asset (Body) vient de l'archetype ; son MeshCube se regle dans le Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "PNJ")
	TObjectPtr<UVoxelBodyComponent> VoxelBody;

	/** Identifiant du dossier de simulation. uint32 : meme taille que FNpcId::Value. */
	UPROPERTY(VisibleInstanceOnly, Category = "PNJ")
	uint32 SimNpcId = 0;

private:
	/** Pousse chaque champ de l'archetype vers son destinataire. Partage par serveur et client. */
	bool PushArchetypeToComponents();
};
