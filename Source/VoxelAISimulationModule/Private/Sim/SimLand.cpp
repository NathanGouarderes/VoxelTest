#include "Sim/SimLand.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Algo/BinarySearch.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimLand, Log, All);

// =====================================================================
//  Outils prives. Noms prefixes "Land" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 LandOne = 1000;                           // 1,0 en pour mille
	constexpr int64 LandMicro = 1000000;                      // une unite de ble, en millioniemes
	constexpr int32 LandDaysPerYear = 365;

	// Racine carree ENTIERE (Newton) : meme resultat sur toutes les machines.
	int64 LandISqrt(int64 N)
	{
		if (N < 2) { return FMath::Max<int64>(N, 0); }
		int64 X = N;
		int64 Y = (X + 1) / 2;
		while (Y < X)
		{
			X = Y;
			Y = (X + N / X) / 2;
		}
		return X;
	}

	// Descend de 1000 (jusqu'a Easy) a 0 (a partir de Max), en ligne droite.
	int32 LandFade(int32 Value, int32 Easy, int32 Max)
	{
		if (Value <= Easy) { return LandOne; }
		if (Value >= Max) { return 0; }
		return (int32)((int64)(Max - Value) * LandOne / (Max - Easy));
	}

	int32 LandCellIndex(const FIntPoint& Cell, const FIntPoint& Tile)
	{
		return (Cell.X - Tile.X * SimLand::TileCells) + (Cell.Y - Tile.Y * SimLand::TileCells) * SimLand::TileCells;
	}

	// Une tuile complete, depuis ce que la source dit du terrain. Aucun etat partage : sur n'importe quel thread.
	void LandBuildTile(const ISimLandSource& Source, const FLandRules& Rules, int32 SeaLevelM, FSimLandTile& Out)
	{
		using namespace SimLand;
		TArray<FSimLandSample> Samples;
		Source.SampleTile(Out.Tile, Samples);
		checkf(Samples.Num() == SampleSide * SampleSide, TEXT("ISimLandSource::SampleTile : %d echantillons, %d attendus"), Samples.Num(), SampleSide * SampleSide);
		TArray<FSimWaterPoint> Water;
		const int32 ReachM = FMath::Max(Rules.FarWaterM, Rules.FloodReachM);
		Source.GatherWater(Out.Tile, ReachM, Water);

		for (int32 Y = 0; Y < TileCells; ++Y)
		{
			for (int32 X = 0; X < TileCells; ++X)
			{
				const int32 S = (X + 1) + (Y + 1) * SampleSide;
				const FSimLandSample& Sample = Samples[S];
				FSimLandCell& C = Out.Cells[X + Y * TileCells];
				C = FSimLandCell();
				C.AltitudeM = (int16)FMath::Clamp(FloorDiv(Sample.AltitudeCm + 50, 100), MIN_int16, MAX_int16);
				C.Soil = Sample.Soil;
				C.SoilDepthDm = Sample.SoilDepthDm;
				C.Use = Sample.Use;

				// Pente : difference entre les deux voisines, soit 40 m, en pour mille. +X = est, +Y = nord.
				const int64 RiseEast  = ((int64)Samples[S + 1].AltitudeCm - Samples[S - 1].AltitudeCm) * LandOne / (2 * CellMeters * 100);
				const int64 RiseNorth = ((int64)Samples[S + SampleSide].AltitudeCm - Samples[S - SampleSide].AltitudeCm) * LandOne / (2 * CellMeters * 100);
				const int64 Rise2 = RiseEast * RiseEast + RiseNorth * RiseNorth;
				C.SlopePercent = (uint8)FMath::Min<int64>(LandISqrt(Rise2) / 10, 255);
				// Soleil : un sol qui MONTE vers le nord regarde le sud. Soleil de midi a 45 degres, sans ombre portee des montagnes.
				C.SunPercent = (uint8)FMath::Clamp<int64>(100 * (LandOne + RiseNorth) / LandISqrt((int64)LandOne * LandOne + Rise2), 0, 200);

				// Eau : le point le plus proche (a egalite, le premier de la liste).
				const int64 CenterX = (int64)(Out.Tile.X * TileCells + X) * CellMeters + CellMeters / 2;
				const int64 CenterY = (int64)(Out.Tile.Y * TileCells + Y) * CellMeters + CellMeters / 2;
				int64 Best2 = MAX_int64;
				int32 Best = INDEX_NONE;
				for (int32 w = 0; w < Water.Num(); ++w)
				{
					const int64 DX = Water[w].X - CenterX;
					const int64 DY = Water[w].Y - CenterY;
					const int64 D2 = DX * DX + DY * DY;
					if (D2 < Best2) { Best2 = D2; Best = w; }
				}
				if (Best != INDEX_NONE)
				{
					const FSimWaterPoint& W = Water[Best];
					const int64 DistanceM = FMath::Max<int64>(0, LandISqrt(Best2) - W.HalfWidthM);
					C.WaterTensM = (uint8)FMath::Min<int64>(DistanceM / 10, WaterFar);
					if (DistanceM <= Rules.FloodReachM)
					{
						C.AboveWaterDm = (uint8)FMath::Clamp(((int64)Sample.AltitudeCm - W.SurfaceCm) / 10, (int64)0, (int64)WaterFar);
					}
					if (DistanceM < CellMeters / 2) { C.Use = ELandUse::Water; }
				}
				if (C.AltitudeM <= SeaLevelM) { C.Use = ELandUse::Water; }   // la mer

				C.FertilityHalfPercent = (uint8)(ComputeLandFactors(Rules, C, SeaLevelM).Product() / 5);
			}
		}
	}

	// Les positions des villages et des champs sont alignees sur des blocs de la taille d'une parcelle : deux parcelles
	// occupent le meme bloc ou n'ont aucune cellule en commun.
	FIntPoint LandBlockOfMeters(const FIntVector& Meters, int32 BlockCells)
	{
		const FIntPoint Cell = SimLand::CellOfMeters(Meters.X, Meters.Y);
		return FIntPoint(SimLand::FloorDiv(Cell.X, BlockCells), SimLand::FloorDiv(Cell.Y, BlockCells));
	}

	int32 LandParcelQuality(const FSimWorld& World, const FSimParcel& P)
	{
		if (!World.Land.IsValid()) { return FMath::Clamp(World.LandRules.ReferencePerMille, 0, LandOne); }
		constexpr int32 AllHoles = SimLand::HoleSide * SimLand::HoleSide;
		int64 Sum = 0;
		for (int32 Y = P.CellY; Y < P.CellY + P.SizeY; ++Y)
		{
			for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
			{
				const FSimLandCell* C = World.Land->Find(FIntPoint(X, Y));
				if (!C) { continue; }                              // hors de la grille : compte comme mort
				Sum += (int64)C->FertilityPerMille() * (AllHoles - FMath::CountBits(C->Holes)) / AllHoles;
			}
		}
		return (int32)(Sum / FMath::Max(1, (int32)P.SizeX * P.SizeY));
	}

	void LandMarkField(FSimWorld& World, const FSimParcel& P)
	{
		if (!World.Land.IsValid()) { return; }
		for (int32 Y = P.CellY; Y < P.CellY + P.SizeY; ++Y)
		{
			for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
			{
				if (FSimLandCell* C = World.Land->Find(FIntPoint(X, Y))) { C->Use = ELandUse::Field; }
			}
		}
	}

	void LandLink(FSimWorld& World, int32 ParcelIndex)
	{
		const FSimParcel& P = World.Parcels[ParcelIndex];
		if (World.ParcelByLocation.Num() < World.Locations.Num())
		{
			const int32 Old = World.ParcelByLocation.Num();
			World.ParcelByLocation.SetNum(World.Locations.Num());
			for (int32 i = Old; i < World.ParcelByLocation.Num(); ++i) { World.ParcelByLocation[i] = INDEX_NONE; }
		}
		for (const FLocationId Id : { P.Home, P.Place })
		{
			const int32 Index = (int32)Id.Value - 1;
			if (Id.IsValid() && World.ParcelByLocation.IsValidIndex(Index)) { World.ParcelByLocation[Index] = ParcelIndex; }
		}
	}

	// Le lieu « champ » d'une parcelle neuve. Un champ sans parcelle (vieille sauvegarde : la ferme commune) est repris avec ses outils.
	FLocationId LandMakePlace(FSimWorld& World, const FSimJobDef& Job, const FIntVector& PositionMeters)
	{
		for (FSimLocation& L : World.Locations)
		{
			if (L.Kind == ELocationKind::Workplace && L.Job == Job.Id && FindParcel(World, L.Id) == nullptr)
			{
				L.PositionMeters = PositionMeters;
				return L.Id;
			}
		}
		FSimLocation& L = World.Locations.AddDefaulted_GetRef();
		L.Id.Value = (uint32)World.Locations.Num();               // position + 1, comme tous les lieux
		L.Kind = ELocationKind::Workplace;
		L.PositionMeters = PositionMeters;
		L.Job = Job.Id;
		L.PlaceType = Job.PlaceType;
		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(Job.PlaceType) : FPlaceTypeIndex();
		return L.Id;
	}

	// Parcourt les blocs en anneaux carres autour du village, du plus proche au plus loin. Un seul passage pour tous les foyers.
	struct FLandBlockCursor
	{
		FIntPoint Center = FIntPoint::ZeroValue;
		int32 MaxRing = 0;
		int32 Ring = 0;
		int32 Step = 0;

		bool Next(FIntPoint& Out)
		{
			while (Ring <= MaxRing)
			{
				const int32 Side = 2 * Ring;                      // l'anneau a 4 cotes de Side blocs (1 seul bloc pour l'anneau 0)
				const int32 Count = Ring == 0 ? 1 : 4 * Side;
				if (Step >= Count) { ++Ring; Step = 0; continue; }
				const int32 Along = Ring == 0 ? 0 : Step % Side;
				switch (Ring == 0 ? 0 : Step / Side)
				{
				case 0:  Out = Center + FIntPoint(-Ring + Along, -Ring); break;   // bord sud, vers l'est
				case 1:  Out = Center + FIntPoint(Ring, -Ring + Along);  break;   // bord est, vers le nord
				case 2:  Out = Center + FIntPoint(Ring - Along, Ring);   break;   // bord nord, vers l'ouest
				default: Out = Center + FIntPoint(-Ring, Ring - Along);  break;   // bord ouest, vers le sud
				}
				++Step;
				return true;
			}
			return false;
		}
	};
}

// =====================================================================
//  Terrain invente (tests, banc d'essai)
// =====================================================================
void FSimUniformLand::SampleTile(const FIntPoint& Tile, TArray<FSimLandSample>& Out) const
{
	using namespace SimLand;
	Out.SetNum(SampleSide * SampleSide);
	for (int32 Y = 0; Y < SampleSide; ++Y)
	{
		for (int32 X = 0; X < SampleSide; ++X)
		{
			const int64 EastM  = (int64)(Tile.X * TileCells + X - 1) * CellMeters + CellMeters / 2;
			const int64 NorthM = (int64)(Tile.Y * TileCells + Y - 1) * CellMeters + CellMeters / 2;
			FSimLandSample& S = Out[X + Y * SampleSide];
			S.AltitudeCm = (int32)(BaseAltitudeCm + (EastM * RiseEastPerMille + NorthM * RiseNorthPerMille) / 10);   // m x pour mille / 10 = cm
			S.Soil = Soil;
			S.SoilDepthDm = SoilDepthDm;
			S.Use = ELandUse::Free;
		}
	}
}

void FSimUniformLand::GatherWater(const FIntPoint& Tile, int32 ReachM, TArray<FSimWaterPoint>& Out) const
{
	Out = Water;                                              // en donner trop est permis
}

// =====================================================================
//  La grille
// =====================================================================
FSimLandCell* FSimLandMap::Find(const FIntPoint& Cell)
{
	return const_cast<FSimLandCell*>(static_cast<const FSimLandMap*>(this)->Find(Cell));
}

const FSimLandCell* FSimLandMap::Find(const FIntPoint& Cell) const
{
	const FIntPoint Tile = SimLand::TileOfCell(Cell);
	const int32* Index = IndexByKey.Find(SimLand::TileKey(Tile));
	return Index ? &Tiles[*Index].Cells[LandCellIndex(Cell, Tile)] : nullptr;
}

int32 FSimLandFactors::Product() const
{
	int64 P = LandOne;
	for (const int32 F : { Soil, Depth, Slope, Sun, Altitude, Water }) { P = P * F / LandOne; }
	return (int32)FMath::Clamp<int64>(P, 0, LandOne);
}

FSimLandFactors ComputeLandFactors(const FLandRules& Rules, const FSimLandCell& Cell, int32 SeaLevelM)
{
	FSimLandFactors F;
	F.Soil = Rules.SoilPerMille[(int32)Cell.Soil];
	F.Depth = FMath::Min(LandOne, (int32)Cell.SoilDepthDm * LandOne / FMath::Max(1, Rules.FullSoilDepthDm));
	F.Slope = LandFade(Cell.SlopePercent, Rules.EasySlopePercent, Rules.MaxSlopePercent);
	F.Sun = (int32)Cell.SunPercent * LandOne / 100;           // un versant sud peut depasser 1000 : il compense une terre moyenne
	F.Altitude = LandFade((int32)Cell.AltitudeM - SeaLevelM, Rules.EasyAltitudeM, Rules.MaxAltitudeM);
	const int32 WaterM = Cell.WaterTensM == SimLand::WaterFar ? Rules.FarWaterM : (int32)Cell.WaterTensM * 10;
	F.Water = Rules.FarWaterPerMille + (int32)((int64)(LandOne - Rules.FarWaterPerMille) * LandFade(WaterM, Rules.NearWaterM, Rules.FarWaterM) / LandOne);
	return F;
}

int32 BuildLandAround(FSimLandMap& Map, const ISimLandSource& Source, const FLandRules& Rules, const FIntPoint& CenterMeters, int32 RadiusM)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_BuildLand);
	using namespace SimLand;
	int32 Built = 0;
	for (int32 TY = FloorDiv(CenterMeters.Y - RadiusM, TileMeters); TY <= FloorDiv(CenterMeters.Y + RadiusM, TileMeters); ++TY)
	{
		for (int32 TX = FloorDiv(CenterMeters.X - RadiusM, TileMeters); TX <= FloorDiv(CenterMeters.X + RadiusM, TileMeters); ++TX)
		{
			// Le point de la tuile le plus proche du centre est-il dans le disque ?
			const int64 DX = FMath::Max3(TX * TileMeters - CenterMeters.X, CenterMeters.X - (TX + 1) * TileMeters, 0);
			const int64 DY = FMath::Max3(TY * TileMeters - CenterMeters.Y, CenterMeters.Y - (TY + 1) * TileMeters, 0);
			if (DX * DX + DY * DY > (int64)RadiusM * RadiusM) { continue; }
			const FIntPoint Tile(TX, TY);
			if (Map.IndexByKey.Contains(TileKey(Tile))) { continue; }
			const int32 Index = Map.Tiles.AddDefaulted();
			Map.Tiles[Index].Tile = Tile;
			LandBuildTile(Source, Rules, Map.SeaLevelM, Map.Tiles[Index]);
			Map.IndexByKey.Add(TileKey(Tile), Index);
			++Built;
		}
	}
	return Built;
}

// =====================================================================
//  Les parcelles
// =====================================================================
const FSimParcel* FindParcel(const FSimWorld& World, FLocationId HomeOrPlace)
{
	const int32 Index = (int32)HomeOrPlace.Value - 1;
	if (!HomeOrPlace.IsValid() || !World.ParcelByLocation.IsValidIndex(Index)) { return nullptr; }
	const int32 Parcel = World.ParcelByLocation[Index];
	return World.Parcels.IsValidIndex(Parcel) ? &World.Parcels[Parcel] : nullptr;
}

void AssignParcels(FSimWorld& World)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_AssignParcels);
	const FSimJobDef* LandJob = World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
	if (!LandJob) { return; }
	const FLandRules& Rules = World.LandRules;

	// 1) Les foyers paysans, dans l'ordre du TABLEAU : c'est lui qui departage, donc le resultat est reproductible.
	TArray<uint8> HomeSeen;
	HomeSeen.SetNumZeroed(World.Locations.Num());
	TArray<uint8> ParcelWorked;
	ParcelWorked.SetNumZeroed(World.Parcels.Num());
	TArray<FLocationId> Landless;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.State.Job != LandJob->Id || !FindLocation(World, R.State.Home)) { continue; }
		uint8& Seen = HomeSeen[(int32)R.State.Home.Value - 1];
		if (Seen) { continue; }                                // un seul champ par foyer, meme avec deux paysans
		Seen = 1;
		if (const FSimParcel* P = FindParcel(World, R.State.Home)) { ParcelWorked[(int32)(P - World.Parcels.GetData())] = 1; }
		else { Landless.Add(R.State.Home); }
	}
	if (Landless.Num() == 0) { return; }

	// 2) Une terre dont le foyer n'a plus de paysan passe a un foyer qui en manque, avec ses outils et son grain.
	//    Sans cela, chaque generation ouvrirait de nouveaux champs et la liste des lieux grossirait sans fin.
	int32 NextLandless = 0;
	for (int32 p = 0; p < ParcelWorked.Num() && NextLandless < Landless.Num(); ++p)
	{
		if (ParcelWorked[p]) { continue; }
		FSimParcel& P = World.Parcels[p];
		World.ParcelByLocation[(int32)P.Home.Value - 1] = INDEX_NONE;
		P.Home = Landless[NextLandless++];
		LandLink(World, p);
	}
	if (NextLandless >= Landless.Num()) { return; }

	// 3) Sinon, une terre neuve : la plus proche du village qui soit libre et cultivable.
	const int32 Block = FMath::Clamp(Rules.ParcelCells, 1, 255);
	TSet<FIntPoint> Taken;                                     // recherche seulement, jamais parcouru
	int64 SumX = 0, SumY = 0, Houses = 0;
	for (const FSimLocation& L : World.Locations)
	{
		Taken.Add(LandBlockOfMeters(L.PositionMeters, Block));   // ni sur une maison, ni sur un atelier, ni sur un autre champ
		if (L.Kind == ELocationKind::House) { SumX += L.PositionMeters.X; SumY += L.PositionMeters.Y; ++Houses; }
	}
	if (Houses == 0) { return; }
	const FIntVector Village((int32)(SumX / Houses), (int32)(SumY / Houses), 0);
	const int32 BlockMeters = Block * SimLand::CellMeters;

	FLandBlockCursor Cursor;
	Cursor.Center = LandBlockOfMeters(Village, Block);
	Cursor.MaxRing = FMath::Max(0, Rules.MaxParcelDistanceM / BlockMeters);
	FIntPoint At;
	while (NextLandless < Landless.Num() && Cursor.Next(At))
	{
		FSimParcel P;
		P.CellX = At.X * Block;
		P.CellY = At.Y * Block;
		P.SizeX = P.SizeY = (uint8)Block;
		const FIntPoint Center = P.CenterMeters();
		const int64 DX = Center.X - Village.X;
		const int64 DY = Center.Y - Village.Y;
		if (DX * DX + DY * DY > (int64)Rules.MaxParcelDistanceM * Rules.MaxParcelDistanceM || Taken.Contains(At)) { continue; }

		int32 AltitudeM = Village.Z;
		if (World.Land.IsValid())
		{
			bool bFree = true;
			for (int32 Y = P.CellY; Y < P.CellY + Block && bFree; ++Y)
			{
				for (int32 X = P.CellX; X < P.CellX + Block && bFree; ++X)
				{
					const FSimLandCell* C = World.Land->Find(FIntPoint(X, Y));
					bFree = C != nullptr && C->Use == ELandUse::Free;
				}
			}
			if (!bFree) { continue; }
			const FSimLandCell* Middle = World.Land->Find(SimLand::CellOfMeters(Center.X, Center.Y));
			AltitudeM = Middle ? Middle->AltitudeM : 0;
		}
		P.QualityPerMille = (uint16)LandParcelQuality(World, P);
		if (P.QualityPerMille < Rules.MinParcelPerMille) { continue; }

		P.Home = Landless[NextLandless++];
		P.Place = LandMakePlace(World, *LandJob, FIntVector(Center.X, Center.Y, AltitudeM));
		const int32 Index = World.Parcels.Add(P);
		LandLink(World, Index);
		LandMarkField(World, P);
	}
	if (NextLandless < Landless.Num())
	{
		UE_LOG(LogSimLand, Log, TEXT("%d foyer(s) paysan(s) sans terre : plus rien de libre et de cultivable a moins de %d m"),
			Landless.Num() - NextLandless, Rules.MaxParcelDistanceM);
	}
}

void RebuildLandDerived(FSimWorld& World)
{
	if (World.Land.IsValid())
	{
		for (const FSimLandDamage& D : World.LandDamage)
		{
			if (FSimLandCell* C = World.Land->Find(FIntPoint(D.X, D.Y))) { C->Holes |= D.Holes; }
		}
	}
	World.ParcelByLocation.Reset();
	World.ParcelByLocation.Init(INDEX_NONE, World.Locations.Num());
	for (int32 p = 0; p < World.Parcels.Num(); ++p)
	{
		LandLink(World, p);
		LandMarkField(World, World.Parcels[p]);
		World.Parcels[p].QualityPerMille = (uint16)LandParcelQuality(World, World.Parcels[p]);
	}
}

// =====================================================================
//  La recolte
// =====================================================================
int32 SeasonPerMilleAt(const FLandRules& Rules, FSimTime Time)
{
	return Rules.SeasonPerMille[FMath::Clamp(SimCalendar::ToDate(Time).Month, 0, 11)];
}

int32 ParcelDailyMinutes(const FLandRules& Rules, const FSimParcel& Parcel)
{
	return (int32)FMath::Clamp<int64>((int64)Rules.WorkMinutesPerHectareDay * Parcel.AreaM2() / 10000, 1, MAX_uint16);
}

int64 HarvestMicro(const FLandRules& Rules, const FSimParcel& Parcel, int32 Season, int32 UsefulMinutes)
{
	// unites = (m2 / 10 000) x (unites/ha/an) / 365 x (qualite / 1000) x (saison / 1000) x (minutes / minutes demandees)
	// Les deux divisions par 1000 sont absorbees par le passage en millioniemes. Au plus 2e13 pour un hectare : loin de 2^63.
	const int64 Top = (int64)Parcel.AreaM2() * Rules.YieldPerHectareYear * Parcel.QualityPerMille * Season * UsefulMinutes;
	return Top / ((int64)10000 * LandDaysPerYear * ParcelDailyMinutes(Rules, Parcel));
}

bool HasParcelWork(const FSimWorld& World, const FSimParcel& Parcel, int32 SessionMinutes)
{
	const int32 Today = (int32)(World.Now / SimTime::Day);
	const int32 Done = Parcel.WorkedDay == Today ? Parcel.WorkedMinutes : 0;
	const FSimLocation* Place = FindLocation(World, Parcel.Place);
	const int32 UnderWay = Place ? Place->Occupants * SessionMinutes : 0;   // ceux du foyer qui y sont deja
	return Done + UnderWay < ParcelDailyMinutes(World.LandRules, Parcel);
}

int32 HarvestParcel(FSimWorld& World, FLocationId Place, int32 Minutes)
{
	const FSimParcel* Found = FindParcel(World, Place);
	if (!Found) { return 0; }
	FSimParcel& P = World.Parcels[(int32)(Found - World.Parcels.GetData())];
	const int32 Today = (int32)(World.Now / SimTime::Day);
	if (P.WorkedDay != Today)
	{
		if (P.WorkedDay / LandDaysPerYear != Today / LandDaysPerYear) { P.YearHarvest = 0; }
		P.WorkedDay = Today;
		P.WorkedMinutes = 0;
	}
	// Une terre ne donne pas plus parce qu'on s'y met a trois : au-dela du travail qu'elle demande, rien.
	const int32 Useful = FMath::Clamp(Minutes, 0, FMath::Max(0, ParcelDailyMinutes(World.LandRules, P) - (int32)P.WorkedMinutes));
	P.WorkedMinutes = (uint16)(P.WorkedMinutes + Useful);

	const int64 Micro = HarvestMicro(World.LandRules, P, SeasonPerMilleAt(World.LandRules, World.Now), Useful) + P.RemainderMicro;
	const int32 Units = (int32)(Micro / LandMicro);
	P.RemainderMicro = (int32)(Micro % LandMicro);            // la fraction attend la prochaine seance
	P.YearHarvest = (uint16)FMath::Min<int32>(P.YearHarvest + Units, MAX_uint16);
	return Units;
}

// =====================================================================
//  Les crateres
// =====================================================================
int32 ApplyCrater(FSimWorld& World, const FInt64Vector& CenterCm, int32 RadiusCm)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Crater);
	using namespace SimLand;
	if (!World.Land.IsValid() || RadiusCm <= 0) { return 0; }
	auto CellOf = [](int64 Cm) { return (int32)FMath::FloorToInt64((double)Cm / (CellMeters * 100)); };   // exact : bien en dessous de 2^53
	const FIntPoint Min(CellOf(CenterCm.X - RadiusCm), CellOf(CenterCm.Y - RadiusCm));
	const FIntPoint Max(CellOf(CenterCm.X + RadiusCm), CellOf(CenterCm.Y + RadiusCm));
	const int64 Radius2 = (int64)RadiusCm * RadiusCm;

	int32 Touched = 0;
	for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
	{
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			FSimLandCell* C = World.Land->Find(FIntPoint(X, Y));
			if (!C) { continue; }
			// La boule coupe le sol de la cellule selon un disque : une explosion en l'air ou une galerie profonde n'abime pas le champ.
			const int64 DZ = CenterCm.Z - (int64)C->AltitudeM * 100;
			uint16 New = 0;
			for (int32 b = 0; b < HoleSide * HoleSide; ++b)
			{
				const int64 DX = ((int64)X * CellMeters + (b % HoleSide) * HoleMeters) * 100 + HoleMeters * 50 - CenterCm.X;
				const int64 DY = ((int64)Y * CellMeters + (b / HoleSide) * HoleMeters) * 100 + HoleMeters * 50 - CenterCm.Y;
				if (DX * DX + DY * DY + DZ * DZ < Radius2) { New |= (uint16)(1u << b); }
			}
			if ((New & ~C->Holes) == 0) { continue; }          // rien de neuf : un second coup au meme endroit ne compte pas deux fois
			C->Holes |= New;
			++Touched;

			// L'etat sauvegarde, trie par (Y, X) : il ne depend pas de l'ordre des explosions.
			FSimLandDamage D;
			D.X = X;
			D.Y = Y;
			const int32 At = Algo::LowerBound(World.LandDamage, D, [](const FSimLandDamage& A, const FSimLandDamage& B)
				{ return A.Y != B.Y ? A.Y < B.Y : A.X < B.X; });
			if (World.LandDamage.IsValidIndex(At) && World.LandDamage[At].X == X && World.LandDamage[At].Y == Y)
			{
				World.LandDamage[At].Holes |= New;
			}
			else
			{
				D.Holes = New;
				World.LandDamage.Insert(D, At);
			}
		}
	}
	if (Touched == 0) { return 0; }
	for (FSimParcel& P : World.Parcels)                       // seules les parcelles qui touchent le cratere sont relues
	{
		if (P.CellX <= Max.X && P.CellX + P.SizeX > Min.X && P.CellY <= Max.Y && P.CellY + P.SizeY > Min.Y)
		{
			P.QualityPerMille = (uint16)LandParcelQuality(World, P);
		}
	}
	return Touched;
}

// =====================================================================
//  Verification et debug
// =====================================================================
bool ValidateParcels(const FSimWorld& World, FString& OutError)
{
	TSet<FIntPoint> Cells;                                    // recherche seulement
	TSet<uint32> Homes;
	for (int32 p = 0; p < World.Parcels.Num(); ++p)
	{
		const FSimParcel& P = World.Parcels[p];
		const FSimLocation* Home = FindLocation(World, P.Home);
		const FSimLocation* Place = FindLocation(World, P.Place);
		if (!Home || Home->Kind != ELocationKind::House || !Place || Place->Kind != ELocationKind::Workplace)
		{
			OutError = FString::Printf(TEXT("Parcelle %d : maison ou champ invalide"), p);
			return false;
		}
		if (FindParcel(World, P.Home) != &P || FindParcel(World, P.Place) != &P)
		{
			OutError = FString::Printf(TEXT("Parcelle %d : index des lieux faux"), p);
			return false;
		}
		bool bAlready = false;
		Homes.Add(P.Home.Value, &bAlready);
		if (bAlready)
		{
			OutError = FString::Printf(TEXT("Maison %u : deux parcelles"), P.Home.Value);
			return false;
		}
		for (int32 Y = P.CellY; Y < P.CellY + P.SizeY; ++Y)
		{
			for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
			{
				Cells.Add(FIntPoint(X, Y), &bAlready);
				if (bAlready)
				{
					OutError = FString::Printf(TEXT("Parcelle %d : la cellule (%d, %d) est deja a quelqu'un"), p, X, Y);
					return false;
				}
			}
		}
		if (P.RemainderMicro < 0 || P.RemainderMicro >= LandMicro)
		{
			OutError = FString::Printf(TEXT("Parcelle %d : reste de recolte impossible (%d)"), p, P.RemainderMicro);
			return false;
		}
	}
	return true;
}

FString DescribeLand(const FSimWorld& World)
{
	int64 Quality = 0, Harvest = 0;
	int32 Worst = MAX_int32, BestQ = 0;
	for (const FSimParcel& P : World.Parcels)
	{
		Quality += P.QualityPerMille;
		Harvest += P.YearHarvest;
		Worst = FMath::Min(Worst, (int32)P.QualityPerMille);
		BestQ = FMath::Max(BestQ, (int32)P.QualityPerMille);
	}
	const int32 N = World.Parcels.Num();
	FString Text = FString::Printf(TEXT("Terres : %d parcelles, qualite %lld pour mille en moyenne (%d a %d), %lld de ble cette annee ; %d cellules abimees"),
		N, N > 0 ? Quality / N : 0, N > 0 ? Worst : 0, BestQ, Harvest, World.LandDamage.Num());
	if (!World.Land.IsValid()) { return Text + TEXT(" ; pas de grille de terres (qualite de reference)"); }

	int64 Cells = 0, Uses[(int32)ELandUse::Count] = {}, Arable = 0, Flood = 0, Fertility = 0;
	for (const FSimLandTile& T : World.Land->Tiles)
	{
		for (const FSimLandCell& C : T.Cells)
		{
			++Cells;
			++Uses[(int32)C.Use];
			Fertility += C.FertilityPerMille();
			Arable += C.FertilityPerMille() >= World.LandRules.MinParcelPerMille ? 1 : 0;
			Flood += C.AboveWaterDm < 30 ? 1 : 0;
		}
	}
	const int64 D = FMath::Max<int64>(1, Cells);
	Text += FString::Printf(TEXT("\nGrille : %d tuiles, %lld cellules de %d m, %.0f Ko ; cultivable %lld %%, fertilite moyenne %lld pour mille, a moins de 3 m au-dessus de l'eau %lld %%"),
		World.Land->Tiles.Num(), Cells, SimLand::CellMeters, World.Land->GetAllocatedBytes() / 1024.0, Arable * 100 / D, Fertility / D, Flood * 100 / D);
	for (int32 u = 0; u < (int32)ELandUse::Count; ++u) { Text += FString::Printf(TEXT(" ; %s %lld"), LandUseName((ELandUse)u), Uses[u]); }
	return Text;
}

FString FormatLandCell(const FLandRules& Rules, const FSimLandMap& Map, const FIntPoint& Cell)
{
	const FSimLandCell* C = Map.Find(Cell);
	if (!C) { return FString::Printf(TEXT("cellule (%d, %d) : hors de la grille"), Cell.X, Cell.Y); }
	const FSimLandFactors F = ComputeLandFactors(Rules, *C, Map.SeaLevelM);
	const FString Water = C->WaterTensM == SimLand::WaterFar ? FString(TEXT("loin")) : FString::Printf(TEXT("a %d m"), C->WaterTensM * 10);
	const FString Flood = C->AboveWaterDm == SimLand::WaterFar ? FString(TEXT("a l'abri des crues"))
		: FString::Printf(TEXT("%d,%d m au-dessus de la riviere"), C->AboveWaterDm / 10, C->AboveWaterDm % 10);
	return FString::Printf(TEXT("cellule (%d, %d), %s : altitude %d m, pente %d %%, soleil %d %%, %s sur %d cm, eau %s, %s, %d/16 detruit ; ")
		TEXT("fertilite %d pour mille = terre %d x epaisseur %d x pente %d x soleil %d x altitude %d x eau %d"),
		Cell.X, Cell.Y, LandUseName(C->Use), C->AltitudeM, C->SlopePercent, C->SunPercent, LandSoilName(C->Soil), C->SoilDepthDm * 10,
		*Water, *Flood, FMath::CountBits(C->Holes), C->FertilityPerMille(), F.Soil, F.Depth, F.Slope, F.Sun, F.Altitude, F.Water);
}

const TCHAR* LandSoilName(ELandSoil Soil)
{
	switch (Soil)
	{
	case ELandSoil::Loam:  return TEXT("limon");
	case ELandSoil::Clay:  return TEXT("argile");
	case ELandSoil::Chalk: return TEXT("calcaire");
	case ELandSoil::Stony: return TEXT("terre a cailloux");
	case ELandSoil::Sand:  return TEXT("sable");
	case ELandSoil::Rock:  return TEXT("roche nue");
	default:               return TEXT("terre inconnue");
	}
}

const TCHAR* LandUseName(ELandUse Use)
{
	switch (Use)
	{
	case ELandUse::Free:     return TEXT("libre");
	case ELandUse::Field:    return TEXT("champ");
	case ELandUse::Building: return TEXT("batiment");
	case ELandUse::Road:     return TEXT("route");
	case ELandUse::Water:    return TEXT("eau");
	default:                 return TEXT("?");
	}
}

// =====================================================================
//  Sauvegarde
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimParcel& P)
{
	Ar << P.CellX;
	Ar << P.CellY;
	Ar << P.Home;
	Ar << P.Place;
	Ar << P.WorkedDay;
	Ar << P.RemainderMicro;
	Ar << P.YearHarvest;
	Ar << P.WorkedMinutes;
	Ar << P.SizeX;
	Ar << P.SizeY;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimLandDamage& D)
{
	Ar << D.X;
	Ar << D.Y;
	Ar << D.Holes;
	return Ar;
}
