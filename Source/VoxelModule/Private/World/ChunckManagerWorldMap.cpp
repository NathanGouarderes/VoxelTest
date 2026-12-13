// Carte du monde (mission terrain) : construction, publication, somme de controle, commandes de debug.
// Fichier separe de ChunckManager.cpp, comme ChunckManagerRivers.cpp : ce sont des fonctions MEMBRES
// de AChunckManager, definies ici pour ne pas alourdir le coeur du manager.
// Depuis la phase 6, le terrain LIT la carte : LoadWorldMapBlocking la branche dans TerrainConfig au debut de BeginPlay.

#include "ChunckManager.h"
#include "World/FWorldMap.h"
#include "World/FWorldMapBuilder.h"
#include "World/FWorldMapClimate.h"
#include "World/FWorldMapGeology.h"
#include "World/FWorldMapHydrology.h"
#include "World/FWorldMapTectonics.h"
#include "World/WorldMapExport.h"
#include "Structs/FTerrainMapSampler.h"
#include "World/WorldMapRegistry.h"

#include "Async/Async.h"
#include "Engine/World.h"
#include "EngineUtils.h"                  // TActorIterator
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Tasks/Task.h"

namespace WorldMapDebug
{
    /** Role de cette machine, pour que les logs du serveur et des clients se lisent cote a cote. */
    const TCHAR* NetRoleName(const AActor& Actor)
    {
        switch (Actor.GetNetMode())
        {
        case NM_DedicatedServer: return TEXT("serveur dedie");
        case NM_ListenServer:    return TEXT("serveur");
        case NM_Client:          return TEXT("client");
        default:                 return TEXT("solo");
        }
    }

    /** Le manager du monde de la console (en PIE, chaque fenetre a son monde). */
    AChunckManager* FindManager(UWorld* World)
    {
        if (!World)
        {
            return nullptr;
        }
        TActorIterator<AChunckManager> It(World);   // le premier suffit : les doublons s'autodetruisent (BeginPlay)
        return It ? *It : nullptr;
    }

    double ToMo(int64 Bytes)
    {
        return (double)Bytes / (1024.0 * 1024.0);
    }

    /** Une ligne de bilan de la phase 2 (surface, extremes, croutes, volcans, temps). */
    void LogTectonicSummary(const TCHAR* NetRole, const FWorldMapTectonicReport& T)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : terres %lld km2 | de %d m a %d m | croute (echantillons macro) ocean %d, continent %d, arc %d, rift %d | failles %d"),
            NetRole, T.LandKm2, T.MinElevationM, T.MaxElevationM,
            T.CrustCells[0], T.CrustCells[1], T.CrustCells[2], T.CrustCells[3], T.FaultCells);
        if (T.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : %d plaques, %d volcans, seuil du masque %d | macro %.0f ms, volcans %.0f ms, cote fine %.0f ms, distance %.0f ms, altitude %.0f ms"),
                NetRole, T.Plates.Num(), T.Volcanoes.Num(), T.MaskThreshold,
                T.MacroMs, T.VolcanoMs, T.ReliefMaskMs, T.DistanceMs, T.HeightMs);
        }
    }

    /** Une ligne de bilan de la phase 3 (erosion, rivieres, lacs, temps). */
    void LogHydrologySummary(const TCHAR* NetRole, const FWorldMapHydrologyReport& R, int32 ReliefCellM)
    {
        const double CellKm2 = (double)ReliefCellM * ReliefCellM / 1.0e6;
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : %d bassins, rivieres sur %.0f km2, %d lacs (%.0f km2)"),
            NetRole, R.NumBasins, R.RiverCells * CellKm2, R.NumLakes, R.LakeCells * CellKm2);
        if (R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : erosion %d pas, sommet %d m -> %d m, %.1f km3 enleves, %d cases de cuvettes comblees | inondations %.0f ms, erosion %.0f ms, lissage %.0f ms, passe finale %.0f ms"),
                NetRole, R.Steps, R.MaxHeightBeforeM, R.MaxHeightAfterM, R.ErodedVolumeKm3x100 / 100.0, R.FilledCells,
                R.FloodMs, R.ErosionMs, R.DiffusionMs, R.FinalMs);
        }
    }

    /** Une ligne de bilan de la phase 4 (climat, glaciation, debit, temps). */
    void LogClimateSummary(const TCHAR* NetRole, const FWorldMapClimateReport& R, int32 MacroCellM)
    {
        const double CellKm2 = (double)MacroCellM * MacroCellM / 1.0e6;
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : climat des terres %.1f C (%.1f .. %.1f), pluie %d mm/an (%d .. %d), anciennement englace %.0f km2 (%.0f au bord de la mer), plus fort debit %.0f m3/s, %d lacs fermes"),
            NetRole, R.MeanTempCentiC / 100.0, R.MinTempCentiC / 100.0, R.MaxTempCentiC / 100.0, R.MeanPrecipMm, R.MinPrecipMm, R.MaxPrecipMm,
            R.GlaciatedCells * CellKm2, R.GlaciatedCoastCells * CellKm2, R.MaxDischargeLs / 1000.0, R.EndorheicLakes);
        if (R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : climat calcule en %.0f ms (champs %.0f, pluie %.0f, debit et glaciers %.0f)"),
                NetRole, R.FieldsMs + R.PrecipMs + R.ReliefMs, R.FieldsMs, R.PrecipMs, R.ReliefMs);
        }
    }

    /** Une ligne de bilan de la phase 5 : les trois roches les plus repandues, les sols, le temps. */
    void LogGeologySummary(const TCHAR* NetRole, const FWorldMapGeologyReport& R)
    {
        // Les trois plus grandes parts, sans trier tout le tableau (13 valeurs).
        int32 Top[3] = { 0, 0, 0 };
        for (int32 K = 0; K < 3; ++K)
        {
            for (int32 Rock = 1; Rock < (int32)EWorldMapRock::Count; ++Rock)
            {
                const bool bTaken = (K > 0 && Top[0] == Rock) || (K > 1 && Top[1] == Rock);
                if (!bTaken && (Top[K] == 0 || R.RockCells[Rock] > R.RockCells[Top[K]]))
                {
                    Top[K] = Rock;
                }
            }
        }
        auto Pct = [&R](int32 Rock) { return R.LandCells > 0 ? 100.0 * R.RockCells[Rock] / R.LandCells : 0.0; };
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : roches %s %.0f %%, %s %.0f %%, %s %.0f %% ; sol %.1f m en moyenne (max %.1f m)"),
            NetRole, FWorldMapGeology::RockName(Top[0]), Pct(Top[0]), FWorldMapGeology::RockName(Top[1]), Pct(Top[1]),
            FWorldMapGeology::RockName(Top[2]), Pct(Top[2]), R.MeanSoilDm / 10.0, R.MaxSoilDm / 10.0);
        if (R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : geologie calculee en %.0f ms (macro %.0f, relief %.0f)"),
                NetRole, R.MacroMs + R.ReliefMs, R.MacroMs, R.ReliefMs);
        }
    }

    /** WorldMap.Geology : surface de chaque roche affleurante sur les terres, et sa durete. */
    void LogGeology(const AChunckManager& Manager)
    {
        if (!Manager.WorldMap.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | pas de carte"));
            return;
        }
        const FWorldMapParams& P = Manager.WorldMap->GetParams();
        const FWorldMapGeologyReport& R = Manager.WorldMapReport.Geology;
        const double CellKm2 = (double)P.ReliefCellM * P.ReliefCellM / 1.0e6;
        LogGeologySummary(TEXT("geologie"), R);
        for (int32 Rock = 1; Rock < (int32)EWorldMapRock::Count; ++Rock)
        {
            if (R.RockCells[Rock] > 0)
            {
                UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   %-18s %8.0f km2  %5.1f %%  durete %d/10"), FWorldMapGeology::RockName(Rock),
                    R.RockCells[Rock] * CellKm2, R.LandCells > 0 ? 100.0 * R.RockCells[Rock] / R.LandCells : 0.0,
                    (int32)WorldMapRockHardness[Rock]);
            }
        }
    }

    /** Nom de la direction (rose a 8 directions) d'un angle WindDir (256 = un tour, 0 = est, sens trigonometrique). */
    const TCHAR* CompassName(int32 Angle256)
    {
        static const TCHAR* Names[8] = { TEXT("est"), TEXT("nord-est"), TEXT("nord"), TEXT("nord-ouest"),
            TEXT("ouest"), TEXT("sud-ouest"), TEXT("sud"), TEXT("sud-est") };
        return Names[((Angle256 + 16) / 32) & 7];
    }

    /** WorldMap.Climate : bilan du climat et part des terres dans chaque zone. */
    void LogClimate(const AChunckManager& Manager)
    {
        if (!Manager.WorldMap.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | pas de carte"));
            return;
        }
        const FWorldMapParams& P = Manager.WorldMap->GetParams();
        const FWorldMapClimateReport& R = Manager.WorldMapReport.Climate;
        const double MacroKm2 = (double)P.MacroCellM * P.MacroCellM / 1.0e6;
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | latitude du centre %.2f degres (de %.2f au sud a %.2f au nord du domaine)"),
            P.Climate.CenterLatitudeCentiDeg / 100.0,
            FWorldMapClimate::LatitudeCentiDegAt(P, -(int64)P.DomainSizeKm * 500) / 100.0,
            FWorldMapClimate::LatitudeCentiDegAt(P, (int64)P.DomainSizeKm * 500) / 100.0);
        LogClimateSummary(TEXT("climat"), R, P.MacroCellM);
        for (int32 Z = 1; Z < (int32)EWorldMapClimate::Count; ++Z)
        {
            if (R.ZoneCells[Z] > 0)
            {
                UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   %-24s %8.0f km2  %5.1f %%"), FWorldMapClimate::ZoneName(Z),
                    R.ZoneCells[Z] * MacroKm2, R.LandCells > 0 ? 100.0 * R.ZoneCells[Z] / R.LandCells : 0.0);
            }
        }
    }

    /** Coordonnee (km, origine au centre du monde) de l'echantillon I de la grille de relief. */
    double ReliefIndexToKm(const FWorldMapParams& P, int32 I)
    {
        return ((double)I * P.ReliefCellM - (double)P.DomainSizeKm * 500.0) / 1000.0;
    }

    /** WorldMap.Rivers : les plus grandes rivieres (apres un calcul) et les plus grands lacs (toujours). */
    void LogRivers(const AChunckManager& Manager, int32 MaxLines)
    {
        if (!Manager.WorldMap.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | pas de carte"));
            return;
        }
        const FWorldMapParams& P = Manager.WorldMap->GetParams();
        const double CellKm2 = (double)P.ReliefCellM * P.ReliefCellM / 1.0e6;
        const FWorldMapHydrologyReport& R = Manager.WorldMapReport.Hydrology;
        if (!R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | carte relue du cache : la liste des rivieres n'est connue qu'apres un calcul (WorldMap.Rebuild)"));
        }
        for (int32 K = 0; K < R.Rivers.Num() && K < MaxLines; ++K)
        {
            const FWorldMapRiver& V = R.Rivers[K];
            const uint8 Flow = (uint8)Manager.WorldMap->GetValue(EWorldMapField::Discharge, V.MouthI, V.MouthJ);
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | riviere %d (bassin %d) : %.0f km2 draines, ~%.1f m3/s, %d km, source (%.1f, %.1f) km -> embouchure (%.1f, %.1f) km"),
                K + 1, V.BasinId, V.AreaCells * CellKm2, Flow > 0 ? WorldMapFlow::DecodeAreaCells(Flow) / 1000.0 : 0.0, V.LengthM / 1000,
                ReliefIndexToKm(P, V.SourceI), ReliefIndexToKm(P, V.SourceJ), ReliefIndexToKm(P, V.MouthI), ReliefIndexToKm(P, V.MouthJ));
        }
        for (int32 K = 0; K < R.Lakes.Num() && K < MaxLines; ++K)
        {
            const FWorldMapLake& L = R.Lakes[K];
            // Debit de sortie (phase 4) : code 0 = au plus 1 litre par seconde, le lac est ferme (l'evaporation l'emporte).
            const uint8 Out = L.OutletI >= 0 ? (uint8)Manager.WorldMap->GetValue(EWorldMapField::Discharge, L.OutletI, L.OutletJ) : 0;
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | lac %d : %.1f km2, surface a %.1f m, profondeur %.0f m, exutoire (%.1f, %.1f) km, %s"),
                L.Id, L.Cells * CellKm2, L.LevelCm / 100.0, L.MaxDepthCm / 100.0,
                ReliefIndexToKm(P, L.OutletI), ReliefIndexToKm(P, L.OutletJ),
                Out > 0 ? *FString::Printf(TEXT("sortie ~%.1f m3/s"), WorldMapFlow::DecodeAreaCells(Out) / 1000.0) : TEXT("ferme (sans ecoulement)"));
        }
    }

    const TCHAR* CrustName(int32 Crust)
    {
        switch ((EWorldMapCrust)Crust)
        {
        case EWorldMapCrust::Oceanic:     return TEXT("oceanique");
        case EWorldMapCrust::Continental: return TEXT("continentale");
        case EWorldMapCrust::VolcanicArc: return TEXT("arc volcanique");
        case EWorldMapCrust::Rift:        return TEXT("rift");
        default:                          return TEXT("?");
        }
    }

    const TCHAR* VolcanoKindName(EWorldMapVolcanoKind Kind)
    {
        switch (Kind)
        {
        case EWorldMapVolcanoKind::Arc:          return TEXT("arc");
        case EWorldMapVolcanoKind::Rift:         return TEXT("rift");
        case EWorldMapVolcanoKind::Hotspot:      return TEXT("point chaud");
        case EWorldMapVolcanoKind::HotspotTrail: return TEXT("ancien (point chaud)");
        default:                                 return TEXT("?");
        }
    }

    /** WorldMap.Plates : les plaques (recalculees : elles ne dependent que de la graine et des reglages) et les volcans. */
    void LogPlates(const AChunckManager& Manager)
    {
        if (!Manager.WorldMap.IsValid())
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | pas de carte"));
            return;
        }
        const FWorldMap& Map = *Manager.WorldMap;
        const FWorldMapParams& P = Map.GetParams();
        TArray<FWorldMapPlate> Plates;
        FWorldMapTectonics::MakePlates(P.Tectonics, (uint32)Map.GetSeed(), (int64)P.DomainSizeKm * 1000, Plates);

        // Surface de chaque plaque, comptee sur la grille macro.
        TArray<int32> Cells;
        Cells.SetNumZeroed(Plates.Num() + 1);
        const int32 N = Map.GetSize(EWorldMapGrid::Macro);
        for (int32 J = 0; J < N; ++J)
        {
            for (int32 I = 0; I < N; ++I)
            {
                const int32 Id = Map.GetValue(EWorldMapField::PlateId, I, J);
                if (Cells.IsValidIndex(Id))
                {
                    ++Cells[Id];
                }
            }
        }
        const double CellKm2 = (double)P.MacroCellM * P.MacroCellM / 1.0e6;
        for (int32 K = 0; K < Plates.Num(); ++K)
        {
            const FWorldMapPlate& Pl = Plates[K];
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | plaque %d : germe (%lld, %lld) km, vitesse (%d, %d) mm/an, %.0f km2"),
                K + 1, Pl.SeedXM / 1000, Pl.SeedYM / 1000, Pl.VelXMmPerYear, Pl.VelYMmPerYear, Cells[K + 1] * CellKm2);
        }
        const FWorldMapTectonicReport& T = Manager.WorldMapReport.Tectonics;
        if (!T.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | carte relue du cache : la liste des volcans n'est connue qu'apres un calcul (WorldMap.Rebuild)"));
            return;
        }
        for (const FWorldMapVolcano& V : T.Volcanoes)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | volcan %s : (%lld, %lld) km, %d m de haut, %d km de rayon"),
                VolcanoKindName(V.Kind), V.XM / 1000, V.YM / 1000, V.HeightM, V.RadiusM / 1000);
        }
    }
}

void AChunckManager::StartWorldMapBuild(bool bForceRebuild)
{
    if (!WorldMapParams.bEnabled)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : carte desactivee (WorldMapParams.bEnabled)"), WorldMapDebug::NetRoleName(*this));
        return;
    }
    if (!TerrainConfig.IsValid())
    {
        return;
    }
    if (bWorldMapBuildInFlight)
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | calcul deja en cours : demande ignoree"));
        return;
    }
    bWorldMapBuildInFlight = true;

    // Tout est COPIE avant de partir sur un worker : l'editeur peut changer les reglages pendant le calcul,
    // et le worker ne doit jamais lire un membre de l'acteur (il peut mourir avant la fin, fin de PIE).
    const FWorldMapParams Params = WorldMapParams;
    const int32 Seed = TerrainConfig->Global.MasterSeed;      // la graine qui fait le terrain
    const int32 VoxelSizeCm = (int32)VoxelSize;
    const int32 SeaLevelVox = (int32)TerrainConfig->Global.SeaLevel;
    TWeakObjectPtr<AChunckManager> WeakThis(this);

    // Depuis la phase 2, la carte ne lit plus la config du terrain : graine, taille de voxel et niveau de la mer suffisent.
    UE::Tasks::Launch(UE_SOURCE_LOCATION, [Params, Seed, VoxelSizeCm, SeaLevelVox, bForceRebuild, WeakThis]()
        {
            TSharedPtr<FWorldMap, ESPMode::ThreadSafe> Map = MakeShared<FWorldMap, ESPMode::ThreadSafe>();
            FWorldMapBuildReport Report;
            FWorldMapBuilder::LoadOrBuild(Params, Seed, VoxelSizeCm, SeaLevelVox, bForceRebuild, *Map, Report);

            // Publication au game thread. La carte passe en const : plus personne ne la modifiera.
            FWorldMapPtr Published = Report.bOk ? FWorldMapPtr(Map) : FWorldMapPtr();
            AsyncTask(ENamedThreads::GameThread, [WeakThis, Published, Report]()
                {
                    if (AChunckManager* Manager = WeakThis.Get())
                    {
                        Manager->OnWorldMapReady(Published, Report);
                    }
                });
        });
}

void AChunckManager::LoadWorldMapBlocking()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_LoadWorldMapBlocking);
    if (!TerrainConfig.IsValid())
    {
        return;
    }
    TerrainConfig->WorldMap.Reset();
    if (!WorldMapParams.bEnabled)
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : carte desactivee (WorldMapParams.bEnabled) : ANCIEN generateur en couches"),
            WorldMapDebug::NetRoleName(*this));
        return;
    }

    // Meme appel que StartWorldMapBuild, mais ici, sur le game thread : la suite de BeginPlay en a besoin tout de suite.
    // Pas de course possible avec un calcul asynchrone : aucun n'a encore ete lance a ce stade.
    TSharedPtr<FWorldMap, ESPMode::ThreadSafe> Map = MakeShared<FWorldMap, ESPMode::ThreadSafe>();
    FWorldMapBuildReport Report;
    FWorldMapBuilder::LoadOrBuild(WorldMapParams, TerrainConfig->Global.MasterSeed, (int32)VoxelSize,
        (int32)TerrainConfig->Global.SeaLevel, /*bForceRebuild*/ false, *Map, Report);
    OnWorldMapReady(Report.bOk ? FWorldMapPtr(Map) : FWorldMapPtr(), Report);
    if (!WorldMap.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("WORLDMAP | %s : pas de carte : ANCIEN generateur en couches (%s)"),
            WorldMapDebug::NetRoleName(*this), *Report.Message);
        return;
    }

    // Branchement : la config porte la carte ; chaque copie (zones, villes, rivieres) et chaque job la portera aussi.
    TerrainConfig->WorldMap = WorldMap;
    // Rivieres locales : l'ancien « bord de l'ile » (RiverParams.IslandMin / IslandMax, regle dans le niveau pour le
    // terrain en couches) ne veut plus rien dire sur la carte, qui a sa propre mer : une riviere qui le franchissait
    // etait refusee (« fin bord d'ile »), et AUCUNE riviere ne restait. Sur la carte, les rivieres finissent a la mer,
    // a une confluence ou au bord de la region de calcul.
    if (RiverParams.bUseIslandBounds)
    {
        RiverParams.bUseIslandBounds = false;
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : bord d'ile des rivieres ignore (la carte a sa propre mer)"), WorldMapDebug::NetRoleName(*this));
    }
    // Et les autres modules (meteo...) la trouvent ici, sans dependre du ChunckManager.
    FWorldMapRegistry::Publish(GetWorld(), WorldMap);
    const FWorldMapSpawnReport& S = Report.Spawn;
    UE_LOG(LogTemp, Display,
        TEXT("WORLDMAP | %s : terrain branche sur la carte | altitudes %d .. %d vox | origine du monde = case relief (%d, %d), %d m, mer a %d km, %s, relief en vue +%d m (niveau de repli %d), cherchee en %.0f ms"),
        WorldMapDebug::NetRoleName(*this), WorldMap->GetMinHeightVox(), WorldMap->GetMaxHeightVox(), S.CellI, S.CellJ,
        S.AltitudeM, S.SeaDistanceKm, FWorldMapClimate::ZoneName(S.ClimateZone), S.ReliefInViewM, S.RelaxLevel, Report.PrepareMs);
}

void AChunckManager::OnWorldMapReady(FWorldMapPtr NewMap, const FWorldMapBuildReport& Report)
{
    bWorldMapBuildInFlight = false;
    WorldMapReport = Report;
    const TCHAR* NetRole = WorldMapDebug::NetRoleName(*this);
    if (!NewMap.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("WORLDMAP | %s : carte NON construite : %s"), NetRole, *Report.Message);
        return;
    }

    const uint32 Previous = WorldMapChecksum;
    // Publication : un lecteur qui tient encore l'ancienne carte la garde jusqu'au bout (compteur de references).
    // Le TERRAIN, lui, garde la carte branchee au demarrage (TerrainConfig->WorldMap) : un nouveau calcul
    // (WorldMap.Rebuild) ne change pas le monde en cours de partie, il ne sert qu'a mesurer et a comparer.
    WorldMap = NewMap;
    WorldMapChecksum = Report.Checksum;

    UE_LOG(LogTemp, Display,
        TEXT("WORLDMAP | %s : somme %08x | %s en %.0f ms (empreinte %.0f, lecture %.0f, calcul %.0f, somme %.0f, ecriture %.0f) | %.1f Mo en memoire, fichier %.1f Mo | %s"),
        NetRole, WorldMapChecksum, Report.bFromCache ? TEXT("relue du cache") : TEXT("calculee"),
        Report.TotalMs, Report.FingerprintMs, Report.LoadMs, Report.BuildMs, Report.ChecksumMs, Report.SaveMs,
        WorldMapDebug::ToMo(Report.MemoryBytes), WorldMapDebug::ToMo(Report.FileBytes), *Report.Message);
    WorldMapDebug::LogTectonicSummary(NetRole, Report.Tectonics);
    WorldMapDebug::LogHydrologySummary(NetRole, Report.Hydrology, NewMap.IsValid() ? NewMap->GetParams().ReliefCellM : 250);
    WorldMapDebug::LogClimateSummary(NetRole, Report.Climate, NewMap.IsValid() ? NewMap->GetParams().MacroCellM : 1000);
    WorldMapDebug::LogGeologySummary(NetRole, Report.Geology);

    // Second calcul (WorldMap.Rebuild) : meme machine, meme entrees -> la somme DOIT etre la meme.
    if (Previous != 0)
    {
        if (Previous == WorldMapChecksum)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : meme somme que la carte precedente : calcul deterministe sur cette machine"), NetRole);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : la somme a CHANGE (%08x -> %08x) : reglages modifies, ou calcul non deterministe"),
                NetRole, Previous, WorldMapChecksum);
        }
    }

    if (HasAuthority())
    {
        ServerWorldMapChecksum = WorldMapChecksum;   // repliquee : chaque client compare a la sienne
    }
    else
    {
        CheckWorldMapChecksum();   // la valeur du serveur est peut-etre deja arrivee
    }
}

void AChunckManager::OnRep_ServerWorldMapChecksum()
{
    CheckWorldMapChecksum();   // la carte locale n'existe peut-etre pas encore : OnWorldMapReady refera le test
}

void AChunckManager::CheckWorldMapChecksum()
{
    if (HasAuthority() || ServerWorldMapChecksum == 0u || WorldMapChecksum == 0u)
    {
        return;   // il faut les deux valeurs
    }
    if (ServerWorldMapChecksum == WorldMapChecksum)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | client : carte identique au serveur (%08x)"), WorldMapChecksum);
        return;
    }
    UE_LOG(LogTemp, Error, TEXT("WORLDMAP | client : DESYNCHRONISATION, carte %08x ici, %08x sur le serveur. ")
        TEXT("Version du jeu, reglages ou calcul non deterministe (flottants, ordre d'iteration) ?"),
        WorldMapChecksum, ServerWorldMapChecksum);
    RequestWorldMapFromServer();
}

void AChunckManager::RequestWorldMapFromServer()
{
    // Chemin PREVU, pas encore implemente :
    //   1) le client demande la carte par un RPC serveur (fiable) ;
    //   2) le serveur la serialise avec FWorldMapFile::SaveToBytes (le meme format que le cache disque,
    //      environ 40 a 60 Mo compresses en fin de mission) et l'envoie par morceaux de quelques dizaines de Ko,
    //      a debit limite : la replication normale ne transporte pas un tel volume ;
    //   3) le client la relit avec FWorldMapFile::LoadFromBytes, verifie la somme, l'ecrit dans son cache
    //      et la publie avec OnWorldMapReady.
    // D'ici la, le client garde SA carte : son monde peut differer de celui du serveur.
    UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | client : telechargement de la carte pas encore implemente, la carte locale est gardee"));
}

void AChunckManager::WorldMapInfo()
{
    const TCHAR* NetRole = WorldMapDebug::NetRoleName(*this);
    if (!WorldMap.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : pas de carte (%s)"), NetRole,
            bWorldMapBuildInFlight ? TEXT("calcul en cours") : *WorldMapReport.Message);
        return;
    }
    const FWorldMap& Map = *WorldMap;
    const FWorldMapParams& P = Map.GetParams();
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : version %u, graine %d, somme %08x (serveur %08x), empreinte des entrees %08x"),
        NetRole, WorldMapGeneratorVersion, Map.GetSeed(), WorldMapChecksum, ServerWorldMapChecksum, Map.GetInputFingerprint());
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   domaine %d km, macro %d x %d au pas de %d m, relief %d x %d au pas de %d m, %.1f Mo"),
        P.DomainSizeKm, Map.GetSize(EWorldMapGrid::Macro), Map.GetSize(EWorldMapGrid::Macro), P.MacroCellM,
        Map.GetSize(EWorldMapGrid::Relief), Map.GetSize(EWorldMapGrid::Relief), P.ReliefCellM,
        WorldMapDebug::ToMo(Map.GetAllocatedBytes()));
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   %s en %.0f ms, cache %s (%s)"),
        WorldMapReport.bFromCache ? TEXT("relue") : TEXT("calculee"), WorldMapReport.TotalMs, *WorldMapReport.CachePath, *WorldMapReport.Message);
    WorldMapDebug::LogTectonicSummary(NetRole, WorldMapReport.Tectonics);   // avant le test du joueur : utile meme sans pion
    WorldMapDebug::LogHydrologySummary(NetRole, WorldMapReport.Hydrology, Map.GetParams().ReliefCellM);
    WorldMapDebug::LogClimateSummary(NetRole, WorldMapReport.Climate, Map.GetParams().MacroCellM);
    WorldMapDebug::LogGeologySummary(NetRole, WorldMapReport.Geology);

    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   origine du monde (voxel 0, 0) a %lld, %lld vox du centre de la carte | terrain %s"),
        Map.GetAnchorXVox(), Map.GetAnchorYVox(),
        TerrainGenerator.UsesWorldMap() ? TEXT("branche sur la carte") : TEXT("ANCIEN generateur (pas de carte branchee)"));

    // Au point du joueur : la carte seule (interpolee) contre le terrain (carte + detail local, zones exclues).
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn)
    {
        return;
    }
    const FIntVector V = WorldToVoxelGlobal(Pawn->GetActorLocation());
    const double MapH = (double)Map.SampleHeightVox256(V.X, V.Y) / 256.0;
    const double GenH = (double)TerrainGenerator.ComputeNaturalHeight((float)V.X, (float)V.Y);
    // Pixel du joueur dans les PNG (WorldMap.Export) : echantillon le plus proche (origine deplacee comprise).
    auto Pixel = [&Map](EWorldMapGrid G, int32 C, bool bAxisY) -> int64
        {
            return Map.NearestCell(G, (int64)C, bAxisY);
        };
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   joueur en voxel (%d, %d) : carte %.1f vox, terrain %.1f vox (detail %.1f m) | pixel relief (%lld, %lld), macro (%lld, %lld)"),
        V.X, V.Y, MapH, GenH, (MapH - GenH) * (double)VoxelSize / 100.0,
        Pixel(EWorldMapGrid::Relief, V.X, false), Pixel(EWorldMapGrid::Relief, V.Y, true),
        Pixel(EWorldMapGrid::Macro, V.X, false), Pixel(EWorldMapGrid::Macro, V.Y, true));

    // Tectonique au plus proche echantillon macro.
    const int32 MX = (int32)Pixel(EWorldMapGrid::Macro, V.X, false);
    const int32 MY = (int32)Pixel(EWorldMapGrid::Macro, V.Y, true);
    const int32 Faults = Map.GetValue(EWorldMapField::Faults, MX, MY);
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   plaque %d, croute %s, soulevement %.2f mm/an, volcanisme %d/255, failles%s%s%s%s%s"),
        Map.GetValue(EWorldMapField::PlateId, MX, MY),
        WorldMapDebug::CrustName(Map.GetValue(EWorldMapField::CrustType, MX, MY)),
        Map.GetValue(EWorldMapField::Uplift, MX, MY) / 100.0,
        Map.GetValue(EWorldMapField::Volcanism, MX, MY),
        Faults == 0 ? TEXT(" : aucune") : TEXT(" :"),
        (Faults & WorldMapFaultFlags::Convergent) ? TEXT(" chevauchement") : TEXT(""),
        (Faults & WorldMapFaultFlags::Divergent) ? TEXT(" divergente") : TEXT(""),
        (Faults & WorldMapFaultFlags::Transform) ? TEXT(" decrochement") : TEXT(""),
        (Faults & WorldMapFaultFlags::Subduction) ? TEXT(" subduction") : TEXT(""));

    // Climat au plus proche echantillon macro. Le vent est stocke VERS ou il souffle ; on l'annonce d'ou il vient.
    const int32 Wind = Map.GetValue(EWorldMapField::WindDir, MX, MY);
    const int32 Zone = Map.GetValue(EWorldMapField::ClimateZone, MX, MY);
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   climat %s : %.1f C en moyenne (ecart ete-hiver %.1f C), %d mm/an, vent de %s (%.0f degres) a %.1f m/s, ancienne glace %d/255, latitude %.2f"),
        FWorldMapClimate::ZoneName(Zone),
        Map.GetValue(EWorldMapField::Temperature, MX, MY) / 100.0,
        Map.GetValue(EWorldMapField::TemperatureRange, MX, MY) * 0.25,
        Map.GetValue(EWorldMapField::Precipitation, MX, MY),
        WorldMapDebug::CompassName(Wind + 128), ((Wind + 128) & 255) * 360.0 / 256.0,
        Map.GetValue(EWorldMapField::WindSpeed, MX, MY) * 0.25,
        Map.GetValue(EWorldMapField::Glaciation, MX, MY),
        FWorldMapClimate::LatitudeCentiDegAt(Map.GetParams(), Map.WorldVoxToDomainM((int64)V.Y, true)) / 100.0);

    // Hydrologie au plus proche echantillon de relief : surface drainee, debit, lac, bassin, chemin de l'eau jusqu'a la mer.
    const int32 RX = (int32)Pixel(EWorldMapGrid::Relief, V.X, false);
    const int32 RY = (int32)Pixel(EWorldMapGrid::Relief, V.Y, true);
    const int32 Flow = Map.GetValue(EWorldMapField::FlowDir, RX, RY);
    // Roche et sol (phase 5), sur terre comme sur le fond marin.
    const int32 Rock = Map.GetValue(EWorldMapField::Rock, RX, RY);
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   roche %s (durete %d/10), sol ou depot meuble %.1f m"),
        FWorldMapGeology::RockName(Rock), Rock < (int32)EWorldMapRock::Count ? (int32)WorldMapRockHardness[Rock] : 0,
        Map.GetValue(EWorldMapField::SoilDepth, RX, RY) / 10.0);
    if (Flow == WorldMapFlow::None)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   en mer (pas d'ecoulement)"));
        return;
    }
    const double CellKm2 = (double)Map.GetParams().ReliefCellM * Map.GetParams().ReliefCellM / 1.0e6;
    const int64 AreaCells = WorldMapFlow::DecodeAreaCells((uint8)Map.GetValue(EWorldMapField::DrainageArea, RX, RY));
    TArray<FIntPoint> Path;
    const int64 ToSeaM = FWorldMapHydrology::TraceDownstream(Map, RX, RY, 100000, Path);
    const uint8 FlowCode = (uint8)Map.GetValue(EWorldMapField::Discharge, RX, RY);
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   ecoulement vers %d, surface drainee ~%.2f km2, debit ~%.3f m3/s, lac %d, bassin %d, %.1f km jusqu'a la mer (%d cases)"),
        Flow, AreaCells * CellKm2, FlowCode > 0 ? WorldMapFlow::DecodeAreaCells(FlowCode) / 1000.0 : 0.0, Map.GetValue(EWorldMapField::LakeId, RX, RY), Map.GetValue(EWorldMapField::Basin, RX, RY),
        ToSeaM / 1000.0, Path.Num());
}

void AChunckManager::WorldMapExportPng(const FString& FieldName)
{
    if (!WorldMap.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | export : pas de carte"));
        return;
    }
    TArray<EWorldMapField> Fields;
    if (FieldName.IsEmpty() || FieldName.Equals(TEXT("all"), ESearchCase::IgnoreCase))
    {
        for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
        {
            Fields.Add((EWorldMapField)i);
        }
    }
    else
    {
        EWorldMapField F;
        if (!FindWorldMapField(FieldName, F))
        {
            FString Names;
            for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
            {
                Names += FString(TEXT(" ")) + GetWorldMapFieldInfo((EWorldMapField)i).Name;
            }
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | champ '%s' inconnu. Champs :%s, ou all"), *FieldName, *Names);
            return;
        }
        Fields.Add(F);
    }

    FWorldMapExport::PreloadOnGameThread();
    // Sur un worker : 19 PNG de 3201 x 3201 prendraient plusieurs secondes sur le game thread.
    // Le pointeur partage garde la carte en vie meme si une nouvelle est publiee entre-temps.
    const FWorldMapPtr Map = WorldMap;
    UE::Tasks::Launch(UE_SOURCE_LOCATION, [Map, Fields]()
        {
            const FString Dir = FWorldMapExport::GetExportDir(*Map);
            for (const EWorldMapField F : Fields)
            {
                const FString Path = Dir / (FString(GetWorldMapFieldInfo(F).Name) + TEXT(".png"));
                FString Info;
                if (FWorldMapExport::ExportFieldPng(*Map, F, Path, Info))
                {
                    UE_LOG(LogTemp, Display, TEXT("WORLDMAP | export %s -> %s"), *Info, *Path);
                }
                else
                {
                    UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | export %s echoue : %s"), GetWorldMapFieldInfo(F).Name, *Info);
                }
            }
        });
}

// ---- Commandes de console ----

static FAutoConsoleCommandWithWorldAndArgs GWorldMapInfoCommand(
    TEXT("WorldMap.Info"),
    TEXT("Carte du monde : somme (locale et serveur), taille, temps de calcul, et au point du joueur carte contre generateur."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->WorldMapInfo();
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapExportCommand(
    TEXT("WorldMap.Export"),
    TEXT("WorldMap.Export [champ|all] : ecrit chaque champ en PNG dans Saved/World/Export/<graine>_<version>/ (sur un worker)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->WorldMapExportPng(Args.Num() > 0 ? Args[0] : FString());
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapPlatesCommand(
    TEXT("WorldMap.Plates"),
    TEXT("Carte du monde : plaques (germe, vitesse, surface) et volcans (type, position, taille)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (const AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                WorldMapDebug::LogPlates(*Manager);
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapRiversCommand(
    TEXT("WorldMap.Rivers"),
    TEXT("Carte du monde : les plus grandes rivieres et les plus grands lacs. Argument facultatif : nombre de lignes (10 par defaut)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (const AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                WorldMapDebug::LogRivers(*Manager, Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 10);
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapClimateCommand(
    TEXT("WorldMap.Climate"),
    TEXT("Carte du monde : latitude, temperatures, pluie, ancienne glaciation, et surface de chaque zone climatique."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (const AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                WorldMapDebug::LogClimate(*Manager);
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapGeologyCommand(
    TEXT("WorldMap.Geology"),
    TEXT("Carte du monde : surface et durete de chaque roche affleurante, epaisseur des sols."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (const AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                WorldMapDebug::LogGeology(*Manager);
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapRebuildCommand(
    TEXT("WorldMap.Rebuild"),
    TEXT("Recalcule la carte sans lire le cache, mesure le temps, et compare la somme a la carte precedente (test de determinisme)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->StartWorldMapBuild(/*bForceRebuild*/ true);
            }
        }));

// ---- Terrain branche sur la carte (phase 6) ----

void AChunckManager::TerrainInfo()
{
    const TCHAR* NetRole = WorldMapDebug::NetRoleName(*this);
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn || !TerrainGenerator.IsReady())
    {
        UE_LOG(LogTemp, Warning, TEXT("TERRAIN | %s : pas de joueur ou generateur pas pret"), NetRole);
        return;
    }
    const FIntVector V = WorldToVoxelGlobal(Pawn->GetActorLocation());
    const float X = (float)V.X;
    const float Y = (float)V.Y;
    const float Natural = TerrainGenerator.ComputeNaturalHeight(X, Y);
    uint8 Surface = 0;
    const float Final = TerrainGenerator.ComputeHeightAndSurface(X, Y, Surface);
    UE_LOG(LogTemp, Display, TEXT("TERRAIN | %s : joueur en voxel (%d, %d, %d) | sol naturel %.1f vox, avec zones %.1f vox (materiau impose %d) | plafond %.0f vox"),
        NetRole, V.X, V.Y, V.Z, Natural, Final, Surface, TerrainGenerator.GetMaxPossibleHeight());
    if (!TerrainGenerator.UsesWorldMap())
    {
        UE_LOG(LogTemp, Display, TEXT("TERRAIN |   ANCIEN generateur en couches (pas de carte branchee)"));
        return;
    }

    const FTerrainMapSampler& S = TerrainGenerator.GetMapSampler();
    FTerrainMapHeightParts Parts;
    S.HeightWithParts(X, Y, Parts);
    const float VoxPerM = 100.0f / VoxelSize;
    UE_LOG(LogTemp, Display, TEXT("TERRAIN |   carte %.1f vox + detail %.2f m | relief %.0f %%, fond de vallee %.0f %%, attenuation cotiere %.0f %%"),
        Parts.MapVox, Parts.DetailVox / VoxPerM, Parts.Roughness * 100.0f, Parts.Valley * 100.0f, Parts.CoastFade * 100.0f);

    const FTerrainColumnGeology G = TerrainGenerator.ComputeColumnGeology(X, Y);
    const int32 Ground = FMath::FloorToInt(Natural) - 1;   // premier voxel solide sous la surface
    UE_LOG(LogTemp, Display, TEXT("TERRAIN |   roche %s, climat %s, sol %.1f m, strates decalees de %d vox | materiaux : surface %d, -1 m %d, -5 m %d, -20 m %d"),
        FWorldMapGeology::RockName(G.Rock), FWorldMapClimate::ZoneName(G.Zone), G.SoilVox / VoxPerM, G.StrataShiftVox,
        TerrainGenerator.MaterialIdAt(G, Natural, V.X, V.Y, Ground, 0),
        TerrainGenerator.MaterialIdAt(G, Natural, V.X, V.Y, Ground - FMath::RoundToInt(VoxPerM), 0),
        TerrainGenerator.MaterialIdAt(G, Natural, V.X, V.Y, Ground - FMath::RoundToInt(5.0f * VoxPerM), 0),
        TerrainGenerator.MaterialIdAt(G, Natural, V.X, V.Y, Ground - FMath::RoundToInt(20.0f * VoxPerM), 0));
}

void AChunckManager::TerrainBench(int32 Columns)
{
    if (!TerrainConfig.IsValid() || !TerrainGenerator.IsReady())
    {
        return;
    }
    Columns = FMath::Clamp(Columns, 1000, 4000000);
    const int32 Side = FMath::Max(1, (int32)FMath::Sqrt((float)Columns));
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const FIntVector O = (PC && PC->GetPawn()) ? WorldToVoxelGlobal(PC->GetPawn()->GetActorLocation()) : FIntVector::ZeroValue;

    // L'ancien generateur, sur une COPIE de la config sans carte : meme machine, memes colonnes, meme instant.
    TSharedPtr<FTerrainConfig, ESPMode::ThreadSafe> LegacyCfg = MakeShared<FTerrainConfig, ESPMode::ThreadSafe>(*TerrainConfig);
    LegacyCfg->WorldMap.Reset();
    FTerrainGenerator Legacy;
    Legacy.SetConfig(LegacyCfg);

    // Une colonne = ce que fait le worker : hauteur, geologie, puis le materiau de chaque voxel d'un chunk (32 en z).
    auto Run = [&](const FTerrainGenerator& Gen) -> double
        {
            volatile uint32 Sink = 0;
            const double T0 = FPlatformTime::Seconds();
            for (int32 j = 0; j < Side; ++j)
            {
                for (int32 i = 0; i < Side; ++i)
                {
                    const int32 gx = O.X + i * 3;   // pas de 30 cm : des colonnes voisines mais pas identiques
                    const int32 gy = O.Y + j * 3;
                    uint8 Surf = 0;
                    const float H = Gen.ComputeHeightAndSurface((float)gx, (float)gy, Surf);
                    const FTerrainColumnGeology G = Gen.ComputeColumnGeology((float)gx, (float)gy);
                    const int32 Top = FMath::FloorToInt(H);
                    for (int32 z = 0; z < ChunkSize; ++z)
                    {
                        Sink = Sink + Gen.MaterialIdAt(G, H, gx, gy, Top - z, 0, Surf);
                    }
                }
            }
            return (FPlatformTime::Seconds() - T0) * 1.0e9 / ((double)Side * Side);
        };
    const double MapNs = Run(TerrainGenerator);
    const double LegacyNs = Run(Legacy);
    UE_LOG(LogTemp, Display, TEXT("TERRAIN | banc sur %d colonnes (un thread) : %s %.0f ns par colonne, ancien generateur %.0f ns, rapport x%.2f"),
        Side * Side, TerrainGenerator.UsesWorldMap() ? TEXT("carte") : TEXT("generateur actuel (sans carte)"),
        MapNs, LegacyNs, LegacyNs > 0.0 ? MapNs / LegacyNs : 0.0);
}

static FAutoConsoleCommandWithWorldAndArgs GTerrainInfoCommand(
    TEXT("Terrain.Info"),
    TEXT("Terrain au point du joueur : altitude de la carte, detail local, roche, sol, climat, materiaux en profondeur."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->TerrainInfo();
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GTerrainReliefCommand(
    TEXT("Terrain.Relief"),
    TEXT("Terrain.Relief [rayon_km=10] [pas_m=50] : altitude min, max, moyenne et ecart type, pente moyenne et maximale autour du joueur."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            AChunckManager* M = WorldMapDebug::FindManager(World);
            if (!M || !M->TerrainGenerator.IsReady())
            {
                return;
            }
            const double RadiusM = Args.Num() > 0 ? FMath::Clamp(FCString::Atod(*Args[0]), 0.1, 100.0) * 1000.0 : 10000.0;
            const double StepM = Args.Num() > 1 ? FMath::Clamp(FCString::Atod(*Args[1]), 5.0, 2000.0) : 50.0;
            FVector Center = FVector::ZeroVector;
            if (APlayerController* PC = World->GetFirstPlayerController())
            {
                Center = PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : PC->GetFocalLocation();
            }
            const double VoxM = (double)M->VoxelSize / 100.0;
            const int32 Half = FMath::CeilToInt(RadiusM / StepM);
            const int32 Side = 2 * Half + 1;
            TArray<float> H;
            H.SetNumUninitialized(Side * Side);
            const double T0 = FPlatformTime::Seconds();
            for (int32 J = 0; J < Side; ++J)
            {
                for (int32 I = 0; I < Side; ++I)
                {
                    const double XM = Center.X / 100.0 + (I - Half) * StepM;
                    const double YM = Center.Y / 100.0 + (J - Half) * StepM;
                    H[I + J * Side] = (float)(M->TerrainGenerator.ComputeHeight((float)(XM / VoxM), (float)(YM / VoxM)) * VoxM);
                }
            }
            double Sum = 0.0, Sum2 = 0.0, SlopeSum = 0.0;
            float Min = TNumericLimits<float>::Max(), Max = TNumericLimits<float>::Lowest(), SlopeMax = 0.0f;
            int32 Steep = 0;
            for (int32 J = 0; J < Side; ++J)
            {
                for (int32 I = 0; I < Side; ++I)
                {
                    const float V = H[I + J * Side];
                    Min = FMath::Min(Min, V);
                    Max = FMath::Max(Max, V);
                    Sum += V;
                    Sum2 += (double)V * V;
                    if (I + 1 < Side && J + 1 < Side)
                    {
                        const float Sx = (H[I + 1 + J * Side] - V) / (float)StepM;
                        const float Sy = (H[I + (J + 1) * Side] - V) / (float)StepM;
                        const float Sl = FMath::Sqrt(Sx * Sx + Sy * Sy);
                        SlopeSum += Sl;
                        SlopeMax = FMath::Max(SlopeMax, Sl);
                        Steep += Sl > 0.25f ? 1 : 0;
                    }
                }
            }
            const int32 Num = Side * Side;
            const int32 NumSlopes = (Side - 1) * (Side - 1);
            const double Mean = Sum / Num;
            UE_LOG(LogTemp, Display, TEXT("TERRAIN RELIEF | %.1f km autour de (%.0f, %.0f) m, pas %.0f m : altitude %.0f .. %.0f m (moyenne %.0f, ecart type %.1f m) | pente moyenne %.1f %%, max %.0f %%, %.1f %% du terrain au-dessus de 25 %% | %.0f ms"),
                RadiusM / 1000.0, Center.X / 100.0, Center.Y / 100.0, StepM, Min, Max, Mean, FMath::Sqrt(FMath::Max(Sum2 / Num - Mean * Mean, 0.0)),
                100.0 * SlopeSum / NumSlopes, 100.0 * SlopeMax, 100.0 * Steep / NumSlopes, (FPlatformTime::Seconds() - T0) * 1000.0);
        }));

static FAutoConsoleCommandWithWorldAndArgs GTerrainBenchCommand(
    TEXT("Terrain.Bench"),
    TEXT("Terrain.Bench [colonnes=250000] : temps par colonne (hauteur, geologie, 32 materiaux), carte contre ancien generateur."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->TerrainBench(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 250000);
            }
        }));
