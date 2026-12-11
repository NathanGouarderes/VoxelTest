// Carte du monde (mission terrain, phases 1 a 5) : construction, publication, somme de controle, commandes de debug.
// Fichier separe de ChunckManager.cpp, comme ChunckManagerRivers.cpp : ce sont des fonctions MEMBRES
// de AChunckManager, definies ici pour ne pas alourdir le coeur du manager.
// Le terrain NE LIT PAS encore la carte : rien ici n'est sur le chemin de generation des chunks.

#include "ChunckManager.h"
#include "World/FWorldMap.h"
#include "World/FWorldMapBuilder.h"
#include "World/FWorldMapClimate.h"
#include "World/FWorldMapGeology.h"
#include "World/FWorldMapHydrology.h"
#include "World/FWorldMapTectonics.h"
#include "World/WorldMapExport.h"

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
    void LogTectonicSummary(const TCHAR* Role, const FWorldMapTectonicReport& T)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : terres %lld km2 | de %d m a %d m | croute (echantillons macro) ocean %d, continent %d, arc %d, rift %d | failles %d"),
            Role, T.LandKm2, T.MinElevationM, T.MaxElevationM,
            T.CrustCells[0], T.CrustCells[1], T.CrustCells[2], T.CrustCells[3], T.FaultCells);
        if (T.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : %d plaques, %d volcans, seuil du masque %d | macro %.0f ms, volcans %.0f ms, cote fine %.0f ms, distance %.0f ms, altitude %.0f ms"),
                Role, T.Plates.Num(), T.Volcanoes.Num(), T.MaskThreshold,
                T.MacroMs, T.VolcanoMs, T.ReliefMaskMs, T.DistanceMs, T.HeightMs);
        }
    }

    /** Une ligne de bilan de la phase 3 (erosion, rivieres, lacs, temps). */
    void LogHydrologySummary(const TCHAR* Role, const FWorldMapHydrologyReport& R, int32 ReliefCellM)
    {
        const double CellKm2 = (double)ReliefCellM * ReliefCellM / 1.0e6;
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : %d bassins, rivieres sur %.0f km2, %d lacs (%.0f km2)"),
            Role, R.NumBasins, R.RiverCells * CellKm2, R.NumLakes, R.LakeCells * CellKm2);
        if (R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : erosion %d pas, sommet %d m -> %d m, %.1f km3 enleves, %d cases de cuvettes comblees | inondations %.0f ms, erosion %.0f ms, lissage %.0f ms, passe finale %.0f ms"),
                Role, R.Steps, R.MaxHeightBeforeM, R.MaxHeightAfterM, R.ErodedVolumeKm3x100 / 100.0, R.FilledCells,
                R.FloodMs, R.ErosionMs, R.DiffusionMs, R.FinalMs);
        }
    }

    /** Une ligne de bilan de la phase 4 (climat, glaciation, debit, temps). */
    void LogClimateSummary(const TCHAR* Role, const FWorldMapClimateReport& R, int32 MacroCellM)
    {
        const double CellKm2 = (double)MacroCellM * MacroCellM / 1.0e6;
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : climat des terres %.1f C (%.1f .. %.1f), pluie %d mm/an (%d .. %d), anciennement englace %.0f km2 (%.0f au bord de la mer), plus fort debit %.0f m3/s, %d lacs fermes"),
            Role, R.MeanTempCentiC / 100.0, R.MinTempCentiC / 100.0, R.MaxTempCentiC / 100.0, R.MeanPrecipMm, R.MinPrecipMm, R.MaxPrecipMm,
            R.GlaciatedCells * CellKm2, R.GlaciatedCoastCells * CellKm2, R.MaxDischargeLs / 1000.0, R.EndorheicLakes);
        if (R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : climat calcule en %.0f ms (champs %.0f, pluie %.0f, debit et glaciers %.0f)"),
                Role, R.FieldsMs + R.PrecipMs + R.ReliefMs, R.FieldsMs, R.PrecipMs, R.ReliefMs);
        }
    }

    /** Une ligne de bilan de la phase 5 : les trois roches les plus repandues, les sols, le temps. */
    void LogGeologySummary(const TCHAR* Role, const FWorldMapGeologyReport& R)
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
            Role, FWorldMapGeology::RockName(Top[0]), Pct(Top[0]), FWorldMapGeology::RockName(Top[1]), Pct(Top[1]),
            FWorldMapGeology::RockName(Top[2]), Pct(Top[2]), R.MeanSoilDm / 10.0, R.MaxSoilDm / 10.0);
        if (R.bComputed)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : geologie calculee en %.0f ms (macro %.0f, relief %.0f)"),
                Role, R.MacroMs + R.ReliefMs, R.MacroMs, R.ReliefMs);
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

void AChunckManager::OnWorldMapReady(FWorldMapPtr NewMap, const FWorldMapBuildReport& Report)
{
    bWorldMapBuildInFlight = false;
    WorldMapReport = Report;
    const TCHAR* Role = WorldMapDebug::NetRoleName(*this);
    if (!NewMap.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("WORLDMAP | %s : carte NON construite : %s"), Role, *Report.Message);
        return;
    }

    const uint32 Previous = WorldMapChecksum;
    // Publication : un lecteur qui tient encore l'ancienne carte la garde jusqu'au bout (compteur de references).
    WorldMap = NewMap;
    WorldMapChecksum = Report.Checksum;

    UE_LOG(LogTemp, Display,
        TEXT("WORLDMAP | %s : somme %08x | %s en %.0f ms (empreinte %.0f, lecture %.0f, calcul %.0f, somme %.0f, ecriture %.0f) | %.1f Mo en memoire, fichier %.1f Mo | %s"),
        Role, WorldMapChecksum, Report.bFromCache ? TEXT("relue du cache") : TEXT("calculee"),
        Report.TotalMs, Report.FingerprintMs, Report.LoadMs, Report.BuildMs, Report.ChecksumMs, Report.SaveMs,
        WorldMapDebug::ToMo(Report.MemoryBytes), WorldMapDebug::ToMo(Report.FileBytes), *Report.Message);
    WorldMapDebug::LogTectonicSummary(Role, Report.Tectonics);
    WorldMapDebug::LogHydrologySummary(Role, Report.Hydrology, NewMap.IsValid() ? NewMap->GetParams().ReliefCellM : 250);
    WorldMapDebug::LogClimateSummary(Role, Report.Climate, NewMap.IsValid() ? NewMap->GetParams().MacroCellM : 1000);
    WorldMapDebug::LogGeologySummary(Role, Report.Geology);

    // Second calcul (WorldMap.Rebuild) : meme machine, meme entrees -> la somme DOIT etre la meme.
    if (Previous != 0)
    {
        if (Previous == WorldMapChecksum)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : meme somme que la carte precedente : calcul deterministe sur cette machine"), Role);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : la somme a CHANGE (%08x -> %08x) : reglages modifies, ou calcul non deterministe"),
                Role, Previous, WorldMapChecksum);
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
    const TCHAR* Role = WorldMapDebug::NetRoleName(*this);
    if (!WorldMap.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : pas de carte (%s)"), Role,
            bWorldMapBuildInFlight ? TEXT("calcul en cours") : *WorldMapReport.Message);
        return;
    }
    const FWorldMap& Map = *WorldMap;
    const FWorldMapParams& P = Map.GetParams();
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : version %u, graine %d, somme %08x (serveur %08x), empreinte des entrees %08x"),
        Role, WorldMapGeneratorVersion, Map.GetSeed(), WorldMapChecksum, ServerWorldMapChecksum, Map.GetInputFingerprint());
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   domaine %d km, macro %d x %d au pas de %d m, relief %d x %d au pas de %d m, %.1f Mo"),
        P.DomainSizeKm, Map.GetSize(EWorldMapGrid::Macro), Map.GetSize(EWorldMapGrid::Macro), P.MacroCellM,
        Map.GetSize(EWorldMapGrid::Relief), Map.GetSize(EWorldMapGrid::Relief), P.ReliefCellM,
        WorldMapDebug::ToMo(Map.GetAllocatedBytes()));
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   %s en %.0f ms, cache %s (%s)"),
        WorldMapReport.bFromCache ? TEXT("relue") : TEXT("calculee"), WorldMapReport.TotalMs, *WorldMapReport.CachePath, *WorldMapReport.Message);
    WorldMapDebug::LogTectonicSummary(Role, WorldMapReport.Tectonics);   // avant le test du joueur : utile meme sans pion
    WorldMapDebug::LogHydrologySummary(Role, WorldMapReport.Hydrology, Map.GetParams().ReliefCellM);
    WorldMapDebug::LogClimateSummary(Role, WorldMapReport.Climate, Map.GetParams().MacroCellM);
    WorldMapDebug::LogGeologySummary(Role, WorldMapReport.Geology);

    // Au point du joueur : la carte (interpolee) contre le generateur actuel. Depuis la phase 2, ce sont deux
    // mondes differents (le terrain ne lira la carte qu'en phase 6) : l'ecart n'est qu'une information.
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn)
    {
        return;
    }
    const FIntVector V = WorldToVoxelGlobal(Pawn->GetActorLocation());
    const double MapH = (double)Map.SampleHeightVox256(V.X, V.Y) / 256.0;
    const double GenH = (double)TerrainGenerator.ComputeNaturalHeight((float)V.X, (float)V.Y);
    // Pixel du joueur dans les PNG (WorldMap.Export) : echantillon le plus proche.
    auto Pixel = [&Map](EWorldMapGrid G, int32 C) -> int64
        {
            const int64 Cell = Map.GetCellVox(G);
            return FMath::Clamp<int64>(((int64)C - Map.GetOriginVox() + Cell / 2) / Cell, 0, Map.GetSize(G) - 1);
        };
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   joueur en voxel (%d, %d) : carte %.1f vox, generateur %.1f vox (ecart %.1f m) | pixel relief (%lld, %lld), macro (%lld, %lld)"),
        V.X, V.Y, MapH, GenH, (MapH - GenH) * (double)VoxelSize / 100.0,
        Pixel(EWorldMapGrid::Relief, V.X), Pixel(EWorldMapGrid::Relief, V.Y),
        Pixel(EWorldMapGrid::Macro, V.X), Pixel(EWorldMapGrid::Macro, V.Y));

    // Tectonique au plus proche echantillon macro.
    const int32 MX = (int32)Pixel(EWorldMapGrid::Macro, V.X);
    const int32 MY = (int32)Pixel(EWorldMapGrid::Macro, V.Y);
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
        FWorldMapClimate::LatitudeCentiDegAt(Map.GetParams(), (int64)V.Y * (int64)VoxelSize / 100) / 100.0);

    // Hydrologie au plus proche echantillon de relief : surface drainee, debit, lac, bassin, chemin de l'eau jusqu'a la mer.
    const int32 RX = (int32)Pixel(EWorldMapGrid::Relief, V.X);
    const int32 RY = (int32)Pixel(EWorldMapGrid::Relief, V.Y);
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
