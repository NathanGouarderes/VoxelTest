#pragma once

#include "CoreMinimal.h"
#include "FVoxelDataStructure.h"
#include "Structs/FChunkEditLayer.h"        // FChunkEditLayer et FVoxelBrushOp (ADAPTER : si FVoxelBrushOp est defini ailleurs, inclus ce header-la)
#include "Settlement/FSettlementPlan.h"

// =====================================================================
//  Sauvegarde des journaux du monde (SERVEUR uniquement)
//
//  Le monde n'est PAS sauvegarde voxel par voxel : le terrain et les villes de base se
//  regenerent a l'identique (meme graine, meme code). On ne sauve que ce que les joueurs
//  et les PNJ ont change :
//    - les pinceaux (cratere, remplissage)        -> FVoxelBrushOp, une fois chacun ;
//    - les editions ponctuelles (SetVoxelAt)        -> coordonnees MONDE + valeur du voxel ;
//    - le journal des villes (phase 7)              -> rejoue sur le plan de base, puis compacte ;
//    - l'etat de la croissance (foyers, chantiers)  -> pour que les chantiers reprennent ou ils en etaient.
//
//  Format du fichier (petit-boutiste) :
//    En-tete 28 octets, NON compresse :
//      uint32 Magic 'VXSV' | uint32 FileVersion | int64 date (Unix, UTC)
//      int32 taille du corps | int32 taille compressee | uint32 CRC32 du corps
//    Corps compresse (zlib) :
//      int32 BodyVersion | versions du moteur | empreinte du monde
//      puis des SECTIONS : uint32 etiquette | int32 version | int64 taille | contenu
//      et une etiquette 0 pour finir.
//  Une section inconnue (sauvegarde d'un jeu plus recent) est sautee grace a sa taille :
//  on pourra ajouter le journal des zones, l'eau, les PNJ... sans casser les vieux fichiers.
// =====================================================================

// Une edition ponctuelle, en coordonnees MONDE : ne depend pas de ChunkSize.
struct FSavedPointEdit
{
	FIntVector GlobalVoxel = FIntVector::ZeroValue;
	FVoxelDataStructure Value;
};

// Une ligne du journal des villes, sans la mecanique de replication (ReplicationID...).
struct FSavedSettlementEdit
{
	int32 Seq = 0;
	uint8 Op = 0;            // ESettlementEditOp
	int32 BuildingId = 0;
	FBuildingDesc Building;
};

struct FSavedSettlementBlock
{
	bool bPresent = false;
	uint32 BaselineChecksum = 0;   // somme du plan de BASE (avant phase 7) : le journal ne se rejoue que sur lui
	int32 NextBuildingId = 1;
	TArray<FSavedSettlementEdit> Edits;
	TArray<uint8> GrowthState;     // FSettlementGrowthSim::SerializeState
};

// Identite du TERRAIN de base (mission terrain, phase 6). Le journal (crateres, editions) est relatif a ce terrain :
// sur un autre terrain, il poserait les crateres au mauvais endroit. Une sauvegarde sans cette section date
// d'avant la phase 6 : generateur version 1 (bruits en couches).
struct FSavedTerrainIdentity
{
	bool bPresent = false;
	int32 TerrainGeneratorVersion = 1;
	uint32 WorldMapGeneratorVersion = 0;
	uint32 WorldMapChecksum = 0;
	int64 AnchorXVox = 0;
	int64 AnchorYVox = 0;
};

struct FWorldJournalSaveData
{
	// Empreinte du monde : sert a detecter une sauvegarde faite avec d'autres reglages.
	int32 ChunkSize = 0;
	int32 VoxelSizeCm = 0;
	int64 MasterSeed = 0;
	int32 VoxelBytes = 0;          // sizeof(FVoxelDataStructure) au moment de la sauvegarde
	int64 SavedUnixTime = 0;       // dans l'en-tete, hors CRC : sauver deux fois le meme monde donne le meme corps

	int32 NextBrushSeq = 0;
	TArray<FVoxelBrushOp> BrushOps;      // uniques, tries par Seq croissant
	TArray<FSavedPointEdit> PointEdits;  // tries par Z, Y, X : fichier identique si rien n'a change

	FSavedSettlementBlock Settlements;
	FSavedTerrainIdentity Terrain;
};

enum class EWorldJournalLoad : uint8
{
	NoFile,          // premiere partie : rien a charger
	Loaded,
	LoadedBackup,    // le fichier principal etait absent ou abime : on a pris le .bak
	Unreadable       // les deux sont illisibles
};

struct VOXELMODULE_API FWorldJournalSaveFile
{
	static constexpr uint32 Magic = 0x56535856u;   // octets 'V','X','S','V' dans le fichier
	static constexpr uint32 FileVersion = 1;
	static constexpr int32 HeaderBytes = 28;

	// GAME THREAD : la serialisation par etiquettes de FBuildingDesc lit la reflexion d'Unreal.
	// Data n'est pas modifie (non const uniquement parce que FArchive << prend des references).
	static bool EncodeBody(FWorldJournalSaveData& Data, TArray<uint8>& OutBody);
	static bool DecodeBody(const TArray<uint8>& Body, FWorldJournalSaveData& OutData, FString& OutError);

	// N'IMPORTE QUEL THREAD : compression, CRC, disque.
	// Ecrit Path.tmp, garde l'ancien fichier en Path.bak, puis renomme Path.tmp en Path.
	static bool CompressAndWriteAtomic(const FString& Path, const TArray<uint8>& Body, uint32 BodyCrc, int64 UnixTime, FString& OutError);
	static bool ReadAndDecompress(const FString& Path, TArray<uint8>& OutBody, int64& OutUnixTime, FString& OutError);

	// Lit Path ; s'il est absent ou abime, Path.bak. OutLoadedPath = le fichier reellement lu.
	static EWorldJournalLoad LoadWithBackup(const FString& Path, FWorldJournalSaveData& OutData, FString& OutLoadedPath, FString& OutReport);
};

// Les traitements purs (sans acteur, sans verrou) : testables hors du moteur.
struct VOXELMODULE_API FWorldJournalOps
{
	// Ramasse les pinceaux (une seule fois chacun : un cratere est recopie dans chaque chunk de sa boite)
	// et les editions ponctuelles (converties en coordonnees monde). A appeler SOUS les verrous du monde.
	static void CollectFromLayers(const TMap<FIntVector, FChunkEditLayer>& Layers, int32 ChunkSize,
		TArray<FVoxelBrushOp>& OutOps, TArray<FSavedPointEdit>& OutEdits);

	// Tri deterministe avant ecriture (HORS verrou : peut prendre du temps sur un gros monde).
	static void SortForSave(TArray<FVoxelBrushOp>& Ops, TArray<FSavedPointEdit>& Edits);

	// Renumerote les Seq en 0..N-1 sans changer leur ordre (seul l'ordre compte : "le dernier gagne").
	// Bouche les trous laisses par les pinceaux qui ne touchaient aucun chunk. Renvoie N.
	static int32 RenumberBrushOps(TArray<FVoxelBrushOp>& Ops);

	// Rejoue le journal des villes sur le plan de base, puis le COMPACTE : une ligne par batiment
	// ajoute, modifie ou retire, quelle que soit la longueur de son histoire.
	// OutCompacted rejoue sur le plan de base (chez un client) donne exactement OutPlan.
	// OutIgnored : lignes qui ne s'appliquaient pas (batiment introuvable...).
	static void ReplaySettlements(const FSettlementPlan& Baseline, const FSavedSettlementBlock& Block,
		FSettlementPlan& OutPlan, TArray<FSavedSettlementEdit>& OutCompacted, int32& OutIgnored);
};
