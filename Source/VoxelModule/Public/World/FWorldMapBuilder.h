#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"
#include "World/FWorldMapClimate.h"
#include "World/FWorldMapGeology.h"
#include "World/FWorldMapHydrology.h"
#include "World/FWorldMapSpawn.h"
#include "World/FWorldMapTectonics.h"

/** Ce qui s'est passe pendant LoadOrBuild : affiche par le manager et par WorldMap.Info. */
struct FWorldMapBuildReport
{
    bool bOk = false;
    bool bFromCache = false;        // vrai : relue sur disque, aucun calcul
    bool bCacheWritten = false;     // vrai : calculee puis ecrite sur disque
    FString CachePath;
    FString Message;                // pourquoi le cache a ete ecarte, ou pourquoi tout a echoue
    double FingerprintMs = 0.0;
    double LoadMs = 0.0;
    double BuildMs = 0.0;
    double ChecksumMs = 0.0;
    double SaveMs = 0.0;
    double TotalMs = 0.0;
    int64 MemoryBytes = 0;          // champs de la carte en memoire
    int64 FileBytes = 0;            // taille du fichier de cache (lu ou ecrit)
    uint32 Checksum = 0;
    FWorldMapTectonicReport Tectonics;   // phase 2 : bilan (complet apres un calcul, statistiques seules apres le cache)
    FWorldMapHydrologyReport Hydrology;  // phase 3 : idem
    FWorldMapClimateReport Climate;      // phase 4 : idem
    FWorldMapGeologyReport Geology;      // phase 5 : idem
    FWorldMapSpawnReport Spawn;          // phase 6 : ancrage du monde sur la carte (refait a chaque chargement)
    double PrepareMs = 0.0;              // phase 6 : altitudes extremes + ancrage, apres le calcul ou la lecture
};

/**
 * Fichier de cache de la carte : Saved/World/<graine>_<version>.vxmap.
 * C'est AUSSI le format que le serveur enverra a un client dont la somme differe (telechargement, plus tard) :
 * SaveToBytes / LoadFromBytes ne touchent pas au disque pour pouvoir servir aux deux.
 *
 * Format (petit-boutiste) :
 *   uint32 Magic 'VXWM' | uint32 FormatVersion | uint32 WorldMapGeneratorVersion
 *   int32 Seed | int32 VoxelSizeCm | int32 SeaLevelVox | int32 DomainSizeKm | int32 MacroCellM | int32 ReliefCellM
 *   uint32 InputFingerprint | uint32 Checksum | int32 nombre de champs
 *   puis, pour chaque champ dans l'ordre d'EWorldMapField : int32 taille brute | int32 taille compressee | octets zlib
 * Un champ par bloc compresse : la memoire de travail ne depasse jamais la taille du plus gros champ (20 Mo).
 */
struct VOXELMODULE_API FWorldMapFile
{
    static constexpr uint32 Magic = 0x4D575856u;   // octets 'V','X','W','M' dans le fichier
    static constexpr uint32 FormatVersion = 1;

    static FString GetCachePath(int32 Seed);

    /** Serialise Map (sa somme Checksum est ecrite dans l'en-tete). */
    static bool SaveToBytes(const FWorldMap& Map, uint32 Checksum, TArray<uint8>& OutBytes, FString& OutError);

    /**
     * Relit une carte. Refuse (OutError) si l'en-tete ne correspond pas EXACTEMENT a ce qu'on attend
     * (version, graine, reglages, empreinte des entrees) ou si la somme recalculee differe de celle de l'en-tete.
     */
    static bool LoadFromBytes(const TArray<uint8>& Bytes, const FWorldMapParams& Params, int32 Seed, int32 VoxelSizeCm,
        int32 SeaLevelVox, uint32 InputFingerprint, FWorldMap& OutMap, uint32& OutChecksum, FString& OutError);

    /** Ecrit dans un fichier temporaire au nom unique, puis le renomme : jamais de fichier a moitie ecrit,
     *  meme si deux instances (serveur et client en PIE) ecrivent la meme carte en meme temps. */
    static bool WriteAtomic(const FString& Path, const TArray<uint8>& Bytes, FString& OutError);
};

/** Construction de la carte. Fonctions pures : appelables sur un worker, aucun UObject. */
struct VOXELMODULE_API FWorldMapBuilder
{
    /**
     * Empreinte des DONNEES D'ENTREE : tous les reglages qui changent la carte sans etre dans l'en-tete du cache.
     * Depuis la phase 2, la carte ne depend plus du generateur de terrain actuel : ce sont les reglages de tectonique,
     * puis (phase 3) ceux de l'erosion et de l'hydrologie.
     */
    static uint32 ComputeInputFingerprint(const FWorldMapParams& Params);

    /**
     * Derniere etape, apres un calcul OU une lecture du cache : altitudes extremes (borne haute du terrain) et
     * ancrage du monde (FWorldMapSpawn). Rien de tout cela n'est dans le fichier : c'est deduit des champs.
     */
    static void PrepareForGame(FWorldMap& Map, FWorldMapBuildReport& Report);

    /** Cache si valable, sinon calcul puis ecriture du cache. bForceRebuild : ignore le cache en lecture. */
    static bool LoadOrBuild(const FWorldMapParams& Params, int32 Seed, int32 VoxelSizeCm, int32 SeaLevelVox,
        bool bForceRebuild, FWorldMap& OutMap, FWorldMapBuildReport& Report);
};
