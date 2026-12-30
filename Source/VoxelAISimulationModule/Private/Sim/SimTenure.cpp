#include "Sim/SimTenure.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimTenure, Log, All);

// =====================================================================
//  Outils prives. Noms prefixes "Tenure" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 TenureOne = 1000;

	int32 TenureToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	// Racine carree ENTIERE (Newton) : meme resultat sur toutes les machines.
	int64 TenureISqrt(int64 N)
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

	// Les terres sont alignees sur des blocs de la taille d'une parcelle : deux terres occupent le meme bloc ou n'ont
	// aucune cellule en commun. Le bloc d'une terre est celui de son coin sud-ouest.
	FIntPoint TenureBlockSize(const FLandRules& Rules) { return FIntPoint(FMath::Clamp(Rules.ParcelCellsX, 1, 255), FMath::Clamp(Rules.ParcelCellsY, 1, 255)); }
	FIntPoint TenureBlockOfCell(const FIntPoint& Cell, const FIntPoint& Block) { return FIntPoint(SimLand::FloorDiv(Cell.X, Block.X), SimLand::FloorDiv(Cell.Y, Block.Y)); }
	FIntPoint TenureBlockOfMeters(const FIntVector& Meters, const FIntPoint& Block) { return TenureBlockOfCell(SimLand::CellOfMeters(Meters.X, Meters.Y), Block); }

	// Le Step-ieme bloc de l'anneau carre Ring autour de Center (anneau 0 : le centre seul). Un anneau a 8 x Ring blocs.
	FIntPoint TenureRingBlock(const FIntPoint& Center, int32 Ring, int32 Step)
	{
		if (Ring == 0) { return Center; }
		const int32 Side = 2 * Ring;
		const int32 Along = Step % Side;
		switch (Step / Side)
		{
		case 0:  return Center + FIntPoint(-Ring + Along, -Ring);   // bord sud, vers l'est
		case 1:  return Center + FIntPoint(Ring, -Ring + Along);    // bord est, vers le nord
		case 2:  return Center + FIntPoint(Ring - Along, Ring);     // bord nord, vers l'ouest
		default: return Center + FIntPoint(-Ring, Ring - Along);    // bord ouest, vers le sud
		}
	}

	// Ce qu'on lit d'un rectangle de cellules, en un seul passage.
	struct FTenureSurvey
	{
		bool  bAllowed = true;           // aucune cellule hors de la grille, batie, route, eau, ou champ d'un autre
		int32 Quality = 0;               // sans terrasses
		int32 QualityTerraced = 0;       // avec
		int32 Exposed = 0;               // pour mille des cellules noyees par une crue ordinaire
		int32 SlopePercent = 0;          // moyenne
		int32 PrepMinutes = 0;           // selon l'usage de chaque cellule
		int32 ForestCells = 0;
		int32 Cells = 0;
		bool  bRows = false;             // pente surtout nord-sud : les bandes iront d'est en ouest
		int32 AltitudeM = 0;             // au milieu
	};

	// Lire des cellules voisines sans chercher leur tuile a chaque fois : un bloc de 9 x 12 cellules touche au plus quatre tuiles.
	struct FTenureCellReader
	{
		const FSimLandMap& Map;
		FIntPoint Tile = FIntPoint(MAX_int32, MAX_int32);
		const FSimLandTile* Current = nullptr;

		explicit FTenureCellReader(const FSimLandMap& InMap) : Map(InMap) {}

		const FSimLandCell* Find(int32 X, int32 Y)
		{
			const FIntPoint Want = SimLand::TileOfCell(FIntPoint(X, Y));
			if (Want != Tile)
			{
				Tile = Want;
				const int32* Index = Map.IndexByKey.Find(SimLand::TileKey(Want));
				Current = Index ? &Map.Tiles[*Index] : nullptr;
			}
			if (!Current) { return nullptr; }
			return &Current->Cells[(X - Want.X * SimLand::TileCells) + (Y - Want.Y * SimLand::TileCells) * SimLand::TileCells];
		}
	};

	// bAcceptField : la terre est deja un champ (la sienne, celle d'un foyer sans paysan). FallbackUse : l'usage suppose sans grille.
	// FloodLineDm : la hauteur jusqu'ou celui qui regarde CROIT que l'eau monte. Il voit la hauteur des cellules, pas la crue.
	void TenureSurvey(const FSimWorld& World, const FIntPoint& Cell, const FIntPoint& Size, bool bAcceptField, ELandUse FallbackUse,
		int32 FloodLineDm, FTenureSurvey& Out)
	{
		Out = FTenureSurvey();
		Out.Cells = Size.X * Size.Y;
		if (!World.Land.IsValid())
		{
			Out.Quality = Out.QualityTerraced = World.LandRules.ReferencePerMille;
			Out.PrepMinutes = PrepMinutesForCell(World.Tenure, (uint8)FallbackUse) * Out.Cells;
			Out.ForestCells = FallbackUse == ELandUse::Forest ? Out.Cells : 0;
			return;
		}
		const FTenureRules& T = World.Tenure;
		int64 Sum = 0, SumTerraced = 0, Slope = 0;
		int32 Exposed = 0;
		FTenureCellReader Reader(*World.Land);
		for (int32 Y = Cell.Y; Y < Cell.Y + Size.Y; ++Y)
		{
			for (int32 X = Cell.X; X < Cell.X + Size.X; ++X)
			{
				const FSimLandCell* C = Reader.Find(X, Y);
				const bool bUse = C && (C->Use == ELandUse::Free || C->Use == ELandUse::Fallow || C->Use == ELandUse::Forest
					|| (bAcceptField && C->Use == ELandUse::Field));
				if (!bUse) { Out.bAllowed = false; return; }   // le village refuse : maison, route, eau, ou champ d'un autre
				Sum += CellFertilityPerMille(World, *C);
				SumTerraced += CellFertilityPerMille(World, *C, T.TerraceSlopePerMille);
				Slope += C->SlopePercent;
				Exposed += C->AboveWaterDm != SimLand::WaterFar && C->AboveWaterDm < FloodLineDm ? 1 : 0;
				Out.PrepMinutes += PrepMinutesForCell(T, (uint8)C->Use);
				Out.ForestCells += C->Use == ELandUse::Forest ? 1 : 0;
			}
		}
		Out.Quality = (int32)(Sum / Out.Cells);
		Out.QualityTerraced = (int32)(SumTerraced / Out.Cells);
		Out.SlopePercent = (int32)(Slope / Out.Cells);
		Out.Exposed = Exposed * TenureOne / Out.Cells;

		// Les bandes suivent les courbes de niveau : on compare la montee vers l'est et vers le nord, entre les coins.
		auto Altitude = [&Reader](int32 X, int32 Y) { const FSimLandCell* C = Reader.Find(X, Y); return C ? (int32)C->AltitudeM : 0; };
		const int32 SW = Altitude(Cell.X, Cell.Y), SE = Altitude(Cell.X + Size.X - 1, Cell.Y);
		const int32 NW = Altitude(Cell.X, Cell.Y + Size.Y - 1), NE = Altitude(Cell.X + Size.X - 1, Cell.Y + Size.Y - 1);
		const int32 RiseEast = FMath::Abs(SE + NE - SW - NW) * TenureOne / FMath::Max(1, Size.X);   // par cellule, les deux cotes n'ont pas la meme longueur
		const int32 RiseNorth = FMath::Abs(NW + NE - SW - SE) * TenureOne / FMath::Max(1, Size.Y);
		Out.bRows = Out.SlopePercent > World.LandRules.EasySlopePercent && RiseNorth > RiseEast;
		Out.AltitudeM = Altitude(Cell.X + Size.X / 2, Cell.Y + Size.Y / 2);
	}

	// Ce que voit un foyer : sa maison, son caractere, ce qu'il perdrait a quitter sa terre.
	struct FTenureContext
	{
		int32 ClearTaboo = 0;                                      // phase 11A : ce que sa foi lui fait perdre a defricher
		FLocationId Home;
		FIntVector  HomeMeters = FIntVector::ZeroValue;
		int32       OwnParcel = INDEX_NONE;
		bool        bLandless = true;
		int32       Prudence = 0;            // pour mille
		int32       HabitPerMille = 0;
		int32       SearchM = 0;
		int32       ChangeMeals = 0;         // ce que coute de quitter sa terre
		ECrop       WinterCrop = ECrop::Wheat;
		ECrop       SpringCrop = ECrop::Oats;
		FSimHouseBelief Belief;              // ce qu'il croit : erreur sur la qualite, risques, hauteur des crues
		FIntPoint   Block = FIntPoint(1, 1);
		int32       BadYearPerMille = 0;     // le risque d'une mauvaise annee, a ses yeux
		int32       FloodYearPerMille = 0;   // et celui d'une crue, peur comprise
		int32       FloodYearNoFear = 0;     // phase 7 : la meme crue sans la peur du caractere (pour ne pas compter la peur deux fois)
		FNpcId      Head;                    // phase 7 : celui dont les emotions et les phobies jugent le risque
		FEmotionRiskView EmoRisk;            // phase 7 : son humeur, lue une fois pour toutes les parcelles
	};

	// Les blocs pris et les terres qu'on peut reprendre, vus une fois pour toute la decision.
	struct FTenureMap
	{
		FIntPoint Block = FIntPoint(1, 1);
		TSet<FIntPoint> Taken;                   // champs, friches, lieux : recherche seulement, jamais parcouru
		TMap<FIntPoint, int32> WildByBlock;      // bloc -> position dans WildPlots (recherche seulement)
		TMap<FIntPoint, int32> VacantByBlock;    // bloc -> position dans Parcels : un champ dont le foyer n'a plus de paysan
	};

	void TenureAddRectBlocks(TSet<FIntPoint>& Taken, const FIntPoint& Block, int32 CellX, int32 CellY, int32 SizeX, int32 SizeY)
	{
		// Une terre d'une autre taille (vieille sauvegarde) deborde sur plusieurs blocs : tous sont pris.
		for (int32 Y = SimLand::FloorDiv(CellY, Block.Y); Y <= SimLand::FloorDiv(CellY + SizeY - 1, Block.Y); ++Y)
		{
			for (int32 X = SimLand::FloorDiv(CellX, Block.X); X <= SimLand::FloorDiv(CellX + SizeX - 1, Block.X); ++X) { Taken.Add(FIntPoint(X, Y)); }
		}
	}

	void TenureBuildMap(const FSimWorld& World, const TArray<uint8>& ParcelWorked, FTenureMap& Out)
	{
		Out.Block = TenureBlockSize(World.LandRules);
		for (int32 p = 0; p < World.Parcels.Num(); ++p)
		{
			const FSimParcel& P = World.Parcels[p];
			TenureAddRectBlocks(Out.Taken, Out.Block, P.CellX, P.CellY, P.SizeX, P.SizeY);
			if (!ParcelWorked[p]) { Out.VacantByBlock.Add(TenureBlockOfCell(FIntPoint(P.CellX, P.CellY), Out.Block), p); }
		}
		for (int32 w = 0; w < World.WildPlots.Num(); ++w)
		{
			const FSimWildPlot& W = World.WildPlots[w];
			if (W.SizeX == 0) { continue; }
			TenureAddRectBlocks(Out.Taken, Out.Block, W.CellX, W.CellY, W.SizeX, W.SizeY);
			Out.WildByBlock.Add(TenureBlockOfCell(FIntPoint(W.CellX, W.CellY), Out.Block), w);
		}
		for (const FSimLocation& L : World.Locations) { Out.Taken.Add(TenureBlockOfMeters(L.PositionMeters, Out.Block)); }   // ni maison, ni atelier
	}

	// La note d'une terre, en repas par an (section 7). Entiers, produits intermediaires en 64 bits.
	void TenureScore(const FSimWorld& World, const FTenureContext& Ctx, FLandOption& O)
	{
		const FFarmRules& Farm = World.Farm;
		const FTenureRules& T = World.Tenure;
		const int64 AreaM2 = (int64)O.Size.X * O.Size.Y * SimLand::CellAreaM2;

		// Recolte : deux soles sur trois portent, chacune sa culture ; une terre de force ordinaire ; semences deduites.
		int64 Kg = 0;
		for (const ECrop Crop : { Ctx.WinterCrop, Ctx.SpringCrop })
		{
			const FCropRule& R = Farm.Crops[(int32)Crop];
			const int64 Quality = R.PoorSoilPerMille + (int64)(TenureOne - R.PoorSoilPerMille) * O.QualityPerMille / TenureOne;
			const int64 PerHa = (int64)R.YieldPerHectare * Quality / TenureOne * Farm.StartSoilPerMille / TenureOne - R.SeedPerHectare;
			Kg += AreaM2 / FFarmRules::NumSoles * PerHa / 10000;
		}
		const int64 Harvest = FMath::Max<int64>(0, Kg) * FMath::Max(1, World.Economy.PortionsPerKg);

		// Risque, tel que le foyer le CROIT : (1 + sinistres vecus + racontes x poids) / (5 + annees connues). Une mauvaise annee
		// emporte une part de tout ; une crue, les cellules qu'il croit basses.
		// Phase 7 : vu a travers ses emotions et ses phobies. Sans elles, exactement Min(1000, mauvaise annee + crue).
		const FIntPoint OptionCenter((O.Cell.X * 2 + O.Size.X) * SimLand::CellMeters / 2, (O.Cell.Y * 2 + O.Size.Y) * SimLand::CellMeters / 2);
		const int64 Risk = EmotionRiskPerMille(World, Ctx.EmoRisk,
			(int32)((int64)Ctx.BadYearPerMille * T.BadYearLossPerMille / TenureOne),
			(int32)((int64)Ctx.FloodYearPerMille * O.ExposedPerMille / TenureOne),
			(int32)((int64)Ctx.FloodYearNoFear * O.ExposedPerMille / TenureOne), OptionCenter);

		// Trajet : aller et retour chaque jour de travail, pris sur la journee. Exprime en part de la recolte.
		const int64 WalkMs = (int64)2 * O.DistanceM * 1000 * 1000 / FMath::Max(1, World.DailyLife.WalkSpeedMmPerSecond);
		const int64 DayMs = (int64)FMath::Max(1, Farm.FullDayMinutes) * 60 * 1000;

		int64 Terms[(int32)ELandTerm::Count] = {};
		Terms[(int32)ELandTerm::Harvest] = Harvest;
		Terms[(int32)ELandTerm::Risk] = Harvest * Risk / TenureOne;
		Terms[(int32)ELandTerm::Prudence] = Harvest * Risk / TenureOne * Ctx.Prudence / TenureOne;
		Terms[(int32)ELandTerm::Travel] = Harvest * WalkMs / DayMs;
		Terms[(int32)ELandTerm::Work] = (int64)O.PrepMinutes * T.WorkDayMeals / FMath::Max(1, Farm.FullDayMinutes) / FMath::Max(1, T.AmortizeYears);
		Terms[(int32)ELandTerm::Rent] = Harvest * (T.RentPerMille + TitheRate(World)) / TenureOne;
		Terms[(int32)ELandTerm::Change] = (O.Origin == ELandOrigin::Own ? 0 : Ctx.ChangeMeals) + (O.HasClearing() ? Harvest * Ctx.ClearTaboo / TenureOne : 0);   // phase 11A : la foret est sacree

		int64 Value = Harvest;
		for (int32 t = (int32)ELandTerm::Risk; t < (int32)ELandTerm::Count; ++t) { Value -= Terms[t]; }
		for (int32 t = 0; t < (int32)ELandTerm::Count; ++t) { O.Terms[t] = (int32)FMath::Clamp<int64>(Terms[t], MIN_int32, MAX_int32); }
		O.Value = (int32)FMath::Clamp<int64>(Value, MIN_int32, MAX_int32);
	}

	int32 TenureDistanceM(const FTenureContext& Ctx, const FIntPoint& Cell, const FIntPoint& Size)
	{
		const int64 DX = (int64)(2 * Cell.X + Size.X) * SimLand::CellMeters / 2 - Ctx.HomeMeters.X;
		const int64 DY = (int64)(2 * Cell.Y + Size.Y) * SimLand::CellMeters / 2 - Ctx.HomeMeters.Y;
		return (int32)FMath::Min<int64>(TenureISqrt(DX * DX + DY * DY), MAX_int32);
	}

	// Une terre deja en champ : la sienne, ou celle d'un foyer sans paysan. Elle garde ses bandes, ses terrasses, son travail en cours.
	void TenureParcelOption(const FSimWorld& World, const FTenureContext& Ctx, int32 ParcelIndex, ELandOrigin Origin, FLandOption& O)
	{
		const FSimParcel& P = World.Parcels[ParcelIndex];
		FTenureSurvey S;
		TenureSurvey(World, FIntPoint(P.CellX, P.CellY), FIntPoint(P.SizeX, P.SizeY), true, ELandUse::Field, Ctx.Belief.FloodLineDm, S);
		O = FLandOption();
		O.Cell = FIntPoint(P.CellX, P.CellY);
		O.Size = FIntPoint(P.SizeX, P.SizeY);
		O.Origin = Origin;
		O.ParcelIndex = ParcelIndex;
		// Des terrasses commencees seront finies. Sa propre terre, il la connait un peu mieux chaque annee ; celle d'un autre, a l'oeil.
		const int32 OwnYears = Origin == ELandOrigin::Own ? FMath::Max(1, (TenureToday(World) - P.HeldSinceDay) / SimCalendar::DaysPerYear) : 0;
		O.QualityPerMille = BeliefQualityPerMille(World, Ctx.Belief, TenureBlockOfCell(O.Cell, Ctx.Block),
			P.HasFlag(ParcelFlag::Terraces) ? S.QualityTerraced : S.Quality, OwnYears);
		O.ExposedPerMille = S.Exposed;
		O.PrepMinutes = FMath::Max(0, P.PrepMinutesLeft);
		O.DistanceM = TenureDistanceM(Ctx, O.Cell, O.Size);
		O.Flags = P.Flags & (uint8)~ParcelFlag::Shaken;
	}

	// Une terre neuve (bloc libre) ou une friche : bandes, terrasses et defrichement se decident ici. Faux si le village refuse.
	bool TenureNewOption(const FSimWorld& World, const FTenureContext& Ctx, const FIntPoint& Cell, const FIntPoint& Size, ELandOrigin Origin,
		int32 WildIndex, FLandOption& O)
	{
		const FTenureRules& T = World.Tenure;
		ELandUse Fallback = ELandUse::Free;
		if (WildIndex != INDEX_NONE)
		{
			const int32 Years = (TenureToday(World) - World.WildPlots[WildIndex].SinceDay) / SimCalendar::DaysPerYear;
			Fallback = Years >= T.FallowToForestYears ? ELandUse::Forest : ELandUse::Fallow;
		}
		FTenureSurvey S;
		TenureSurvey(World, Cell, Size, false, Fallback, Ctx.Belief.FloodLineDm, S);
		if (!S.bAllowed) { return false; }
		const bool bTerraces = S.SlopePercent >= T.TerraceFromSlopePercent;
		O = FLandOption();
		O.Cell = Cell;
		O.Size = Size;
		O.WildIndex = WildIndex;
		// Ce qu'il croit voir : la vraie terre n'entre que bruitee par ses prejuges et son manque d'experience.
		O.QualityPerMille = BeliefQualityPerMille(World, Ctx.Belief, TenureBlockOfCell(Cell, Ctx.Block), bTerraces ? S.QualityTerraced : S.Quality, 0);
		if (O.QualityPerMille < World.LandRules.MinParcelPerMille) { return false; }   // ne vaut pas le labour, a ses yeux
		O.Origin = WildIndex != INDEX_NONE ? ELandOrigin::Fallow : (S.ForestCells * 2 > S.Cells ? ELandOrigin::Forest : Origin);
		O.ExposedPerMille = S.Exposed;
		O.PrepMinutes = S.PrepMinutes + (bTerraces ? (int32)((int64)T.TerraceMinutesPerHa * S.Cells * SimLand::CellAreaM2 / 10000) : 0);
		O.DistanceM = TenureDistanceM(Ctx, Cell, Size);
		O.Flags = (S.bRows ? ParcelFlag::RowSoles : 0) | (bTerraces ? ParcelFlag::Terraces : 0) | (S.ForestCells > 0 ? ParcelFlag::Clearing : 0);
		return true;
	}

	// Les terres qu'un foyer regarde : la sienne, les plus proches de sa maison (libres, friches, champs sans paysan), puis quelques-unes
	// au hasard jusqu'a sa distance de recherche. Jamais plus de MaxOptions : le cout ne depend pas de la taille du village.
	void TenureGatherOptions(const FSimWorld& World, const FTenureMap& Map, const FTenureContext& Ctx, TArray<FLandOption>& Out)
	{
		const FTenureRules& T = World.Tenure;
		Out.Reset();
		const int32 MaxOptions = FMath::Clamp(T.MaxOptions, 1, 255);
		if (Ctx.OwnParcel != INDEX_NONE)
		{
			TenureParcelOption(World, Ctx, Ctx.OwnParcel, ELandOrigin::Own, Out.AddDefaulted_GetRef());
		}

		auto AlreadyIn = [&Out](const FIntPoint& Cell)
		{
			for (const FLandOption& O : Out) { if (O.Cell == Cell) { return true; } }
			return false;
		};
		// Renvoie l'origine de la terre ajoutee, ou Own si rien n'a ete ajoute.
		auto TryBlock = [&](const FIntPoint& At, bool bFree, bool bWild, bool bVacant) -> ELandOrigin
		{
			FLandOption O;
			const FIntPoint Origin(At.X * Map.Block.X, At.Y * Map.Block.Y);
			if (const int32* W = Map.WildByBlock.Find(At))
			{
				const FSimWildPlot& Plot = World.WildPlots[*W];
				if (!bWild || Plot.SizeX == 0 || AlreadyIn(FIntPoint(Plot.CellX, Plot.CellY))) { return ELandOrigin::Own; }
				if (!TenureNewOption(World, Ctx, FIntPoint(Plot.CellX, Plot.CellY), FIntPoint(Plot.SizeX, Plot.SizeY), ELandOrigin::Fallow, *W, O)) { return ELandOrigin::Own; }
			}
			else if (const int32* V = Map.VacantByBlock.Find(At))
			{
				const FSimParcel& P = World.Parcels[*V];
				if (!bVacant || !Ctx.bLandless || AlreadyIn(FIntPoint(P.CellX, P.CellY))) { return ELandOrigin::Own; }
				TenureParcelOption(World, Ctx, *V, ELandOrigin::Vacant, O);
			}
			else
			{
				if (!bFree || Map.Taken.Contains(At) || AlreadyIn(Origin)) { return ELandOrigin::Own; }
				if (!TenureNewOption(World, Ctx, Origin, Map.Block, ELandOrigin::Free, INDEX_NONE, O)) { return ELandOrigin::Own; }
			}
			if (O.DistanceM > Ctx.SearchM) { return ELandOrigin::Own; }
			Out.Add(O);
			return O.Origin;
		};

		const FIntPoint Center = TenureBlockOfMeters(Ctx.HomeMeters, Map.Block);
		const int32 MaxRing = FMath::Max(1, Ctx.SearchM / FMath::Max(1, FMath::Min(Map.Block.X, Map.Block.Y) * SimLand::CellMeters));

		// 1) Autour de la maison, anneau apres anneau : les plus proches de chaque sorte.
		int32 Free = 0, Wild = 0, Vacant = 0, Scanned = 0;
		const int32 WantVacant = Ctx.bLandless ? T.VacantOptions : 0;
		for (int32 Ring = 0; Ring <= MaxRing && Out.Num() < MaxOptions && Scanned < T.ScanBlocks; ++Ring)
		{
			const int32 Count = Ring == 0 ? 1 : 8 * Ring;
			for (int32 Step = 0; Step < Count && Out.Num() < MaxOptions && Scanned < T.ScanBlocks; ++Step)
			{
				if (Free >= T.NearestOptions && Wild >= T.WildOptions && Vacant >= WantVacant) { break; }
				++Scanned;
				const ELandOrigin Added = TryBlock(TenureRingBlock(Center, Ring, Step), Free < T.NearestOptions, Wild < T.WildOptions, Vacant < WantVacant);
				Free += Added == ELandOrigin::Free || Added == ELandOrigin::Forest ? 1 : 0;
				Wild += Added == ELandOrigin::Fallow ? 1 : 0;
				Vacant += Added == ELandOrigin::Vacant ? 1 : 0;
			}
			if (Free >= T.NearestOptions && Wild >= T.WildOptions && Vacant >= WantVacant) { break; }
		}

		// 1b) Les champs de voisins qu'il a retenus (imitation) : la meme terre si elle se libere, ou un bloc a cote.
		static const FIntPoint Around[5] = { FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
		for (int32 k = 0; k < 3 && Out.Num() < MaxOptions; ++k)
		{
			if (Ctx.Belief.KnownSeen[k] == 0) { continue; }
			for (int32 a = 0; a < 5 && Out.Num() < MaxOptions; ++a)
			{
				TryBlock(FIntPoint(Ctx.Belief.KnownX[k] + Around[a].X, Ctx.Belief.KnownY[k] + Around[a].Y), true, true, true);
			}
		}

		// 2) Quelques terres plus loin, au hasard : un flux par foyer et par jour. L'anneau est tire d'abord : les terres proches
		//    sont aussi probables que les lointaines, comme pour quelqu'un qui connait surtout les environs.
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::LandChoice), Ctx.Home.Value), (uint64)TenureToday(World)));
		for (int32 t = 0; t < T.SampleTries && Out.Num() < MaxOptions; ++t)
		{
			const int32 Ring = (int32)Rng.RangeInt(1, MaxRing);
			const int32 Step = (int32)Rng.RangeInt(0, 8 * Ring - 1);
			TryBlock(TenureRingBlock(Center, Ring, Step), true, true, true);
		}

		// Le seigneur veut ses tenures travaillees : tant qu'un champ sans paysan attend preneur a portee, il n'en concede pas de neuf
		// a un foyer sans terre. Sans cette regle, chaque generation ouvrirait de nouveaux champs et la liste des lieux grossirait sans fin.
		// Les options sont NOTEES D'ABORD : un champ sans paysan qui ne vaut rien (tout creuse, par exemple) ne doit pas fermer
		// les terres neuves, sinon le foyer sans terre n'a plus aucune option acceptable et rien ne le debloque.
		for (FLandOption& O : Out) { TenureScore(World, Ctx, O); }
		if (Out.ContainsByPredicate([](const FLandOption& O) { return O.Origin == ELandOrigin::Vacant && O.Value > 0; }))
		{
			Out.RemoveAll([](const FLandOption& O) { return O.Origin != ELandOrigin::Vacant && O.Origin != ELandOrigin::Own; });
		}
		// Meilleure d'abord. A egalite : la sienne, puis l'ordre des cellules. Jamais l'ordre d'une table.
		Out.StableSort([](const FLandOption& A, const FLandOption& B)
		{
			if (A.Value != B.Value) { return A.Value > B.Value; }
			if ((A.Origin == ELandOrigin::Own) != (B.Origin == ELandOrigin::Own)) { return A.Origin == ELandOrigin::Own; }
			return A.Cell.Y != B.Cell.Y ? A.Cell.Y < B.Cell.Y : A.Cell.X < B.Cell.X;
		});
	}

	const FSimJobDef* TenureLandJob(const FSimWorld& World)
	{
		return World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
	}

	// Un foyer paysan, vu par la decision.
	struct FTenureHome
	{
		FLocationId Home;
		FNpcId      Head;
		FSimTime    HeadBirth = 0;
		int32       Parcel = INDEX_NONE;
	};

	// Les foyers paysans, dans l'ordre du TABLEAU (c'est lui qui departage) : un passage sur la population.
	void TenureFindHomes(const FSimWorld& World, const FSimJobDef& LandJob, TArray<FTenureHome>& Homes, TArray<uint8>& ParcelWorked)
	{
		TArray<int32> SlotOfHome;
		SlotOfHome.Init(INDEX_NONE, World.Locations.Num());
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.State.Job != LandJob.Id || !FindLocation(World, R.State.Home)) { continue; }
			int32& Slot = SlotOfHome[(int32)R.State.Home.Value - 1];
			if (Slot == INDEX_NONE)
			{
				Slot = Homes.AddDefaulted();
				Homes[Slot].Home = R.State.Home;
				Homes[Slot].Head = R.Identity.Id;
				Homes[Slot].HeadBirth = R.Identity.BirthTime;
			}
			else if (R.Identity.BirthTime < Homes[Slot].HeadBirth)
			{
				Homes[Slot].Head = R.Identity.Id;                  // le plus age mene le foyer
				Homes[Slot].HeadBirth = R.Identity.BirthTime;
			}
		}
		ParcelWorked.Init(0, World.Parcels.Num());
		for (FTenureHome& H : Homes)
		{
			if (const FSimParcel* P = FindParcel(World, H.Home))
			{
				H.Parcel = (int32)(P - World.Parcels.GetData());
				ParcelWorked[H.Parcel] = 1;
			}
		}
	}

	// Ce qu'un foyer apporte a sa decision : caractere du chef, recolte sur pied, annees passees sur sa terre, faim.
	void TenureMakeContext(const FSimWorld& World, const FTenureHome& H, FTenureContext& Ctx)
	{
		const FTenureRules& T = World.Tenure;
		Ctx = FTenureContext();
		Ctx.Home = H.Home;
		Ctx.Belief = BeliefOf(World, H.Home);              // une copie : le tableau des croyances peut grandir pendant la decision
		Ctx.Block = TenureBlockSize(World.LandRules);
		Ctx.OwnParcel = H.Parcel;
		Ctx.bLandless = H.Parcel == INDEX_NONE;
		const FSimLocation* Home = FindLocation(World, H.Home);
		Ctx.HomeMeters = Home ? Home->PositionMeters : FIntVector::ZeroValue;
		const FNpcRecord* Head = World.FindNpc(H.Head);
		const int32 Courage = Head ? PersonalityAt(World, *Head, EPersonalityAxis::Courage) : 0;
		const int32 Discipline = Head ? PersonalityAt(World, *Head, EPersonalityAxis::Discipline) : 0;
		Ctx.Head = H.Head;
		Ctx.EmoRisk = MakeEmotionRiskView(World, H.Head);
		if (const FNpcRecord* Pious = World.Faiths.Num() > 0 ? World.FindNpc(H.Head) : nullptr) { Ctx.ClearTaboo = TabooCost(World, *Pious, ETaboo::ClearLand); }
		Ctx.Prudence = (100 - Courage) * T.PrudenceMaxPerMille / 200;
		Ctx.BadYearPerMille = BeliefBadYearPerMille(World, Ctx.Belief);
		Ctx.FloodYearPerMille = BeliefFloodYearPerMille(World, Ctx.Belief, Courage);
		Ctx.FloodYearNoFear = World.Emotion.bEnabled ? BeliefFloodYearPerMille(World, Ctx.Belief, 100) : Ctx.FloodYearPerMille;
		Ctx.HabitPerMille = T.HabitPerMille + FMath::Max(0, Discipline) * T.HabitPerMille / 100;

		// La faim pousse plus loin : un foyer qui se rationne cherche jusqu'a FamineSearchM.
		bool bHungry = false;
		if (Home && World.Eco.IsReady()) { bHungry = IsRationing(World, CountHomeFood(World, *Home)); }
		Ctx.SearchM = bHungry ? T.FamineSearchM : T.SearchM;

		if (H.Parcel != INDEX_NONE)
		{
			const FSimParcel& P = World.Parcels[H.Parcel];
			if (P.WinterCrop != ECrop::None) { Ctx.WinterCrop = P.WinterCrop; }
			if (P.SpringCrop != ECrop::None) { Ctx.SpringCrop = P.SpringCrop; }
			// Partir coute la recolte sur pied (les gerbes, elles, se battent avant de partir) et l'attachement des annees.
			int64 StandingKg = 0;
			for (int32 s = 0; s < FFarmRules::NumSoles; ++s) { StandingKg += SoleYieldKg(World.Farm, P, s); }
			const int32 Years = FMath::Clamp((TenureToday(World) - P.HeldSinceDay) / SimCalendar::DaysPerYear, 0, T.AttachMaxYears);
			Ctx.ChangeMeals = (int32)FMath::Min<int64>(StandingKg * FMath::Max(1, World.Economy.PortionsPerKg) + (int64)Years * T.AttachMealsPerYear, MAX_int32);
		}
	}

	void TenureChronicle(FSimWorld& World, EChronicleType Type, FNpcId A, FNpcId B = FNpcId())
	{
		FChronicleEntry Entry;
		Entry.Time = World.Now;
		Entry.Type = Type;
		Entry.A = A;
		Entry.B = B;
		World.Chronicle.Add(Entry);
		EmotionOnLandChronicle(World, Type, A, B);            // phase 7 : espoir, colere, fierte
	}

	// Un foyer en train de decider.
	struct FTenureDecider
	{
		int32 Slot = INDEX_NONE;                 // dans Homes
		TArray<FLandOption> Options;             // notees, triees
		TArray<int32> Claims;                    // positions dans Options, dans l'ordre ou il les reclame
		int32 Next = 0;                          // la reclamation en cours
		int32 OwnValue = 0;
		bool  bHasOwn = false;
		bool  bYielded = false, bLost = false, bRefused = false;
		int32 Granted = INDEX_NONE;              // position dans Options de la terre obtenue
		ELandOutcome Outcome = ELandOutcome::None;
	};

	uint64 TenureKey(const FIntPoint& Cell) { return (uint64)(uint32)Cell.Y << 32 | (uint32)Cell.X; }   // trie par Y puis X

	// Ce que le foyer gagne a obtenir cette terre plutot que ce qui l'attend sinon.
	int32 TenureStake(const FTenureDecider& D)
	{
		const int32 Here = D.Options[D.Claims[D.Next]].Value;
		const int32 Else = D.Next + 1 < D.Claims.Num() ? D.Options[D.Claims[D.Next + 1]].Value : (D.bHasOwn ? D.OwnValue : 0);
		return FMath::Max(0, Here - Else);
	}

	// Deux foyers veulent la meme terre. Renvoie la position du gagnant ; le perdant passe a sa reclamation suivante.
	int32 TenureDuel(FSimWorld& World, const TArray<FTenureHome>& Homes, TArray<FTenureDecider>& Deciders, int32 A, int32 B)
	{
		const FTenureRules& T = World.Tenure;
		FTenureDecider& DA = Deciders[A];
		FTenureDecider& DB = Deciders[B];
		const int32 StakeA = TenureStake(DA);
		const int32 StakeB = TenureStake(DB);
		const FTenureHome& HA = Homes[DA.Slot];
		const FTenureHome& HB = Homes[DB.Slot];
		int32 Winner, Loser;
		if (!World.bDailyLifeEnabled)
		{
			// « L'histoire » : le partage des terres est ancien, personne ne s'en souvient. Celui qui y tient le plus l'a eue ; a egalite, l'ordre fixe.
			Winner = StakeA != StakeB ? (StakeA > StakeB ? A : B) : (HA.Home.Value < HB.Home.Value ? A : B);
			Loser = Winner == A ? B : A;
		}
		else if (FMath::Abs(StakeA - StakeB) > T.NegotiateMarginMeals)
		{
			// Negociation : celui qui y tient le plus dedommage l'autre de ce qu'il perd, autant que sa bourse le permet.
			Winner = StakeA > StakeB ? A : B;
			Loser = Winner == A ? B : A;
			const int32 LoserStake = Winner == A ? StakeB : StakeA;
			FSimLocation* WinnerHome = SimStock::Find(World, Homes[Deciders[Winner].Slot].Home);
			FSimLocation* LoserHome = SimStock::Find(World, Homes[Deciders[Loser].Slot].Home);
			if (WinnerHome && LoserHome && World.Eco.IsReady())
			{
				const int64 MealPrice = HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]) / FMath::Max(1, World.Economy.PortionsPerKg);
				PayMoney(*WinnerHome, *LoserHome, FMath::Clamp<int64>((int64)LoserStake * MealPrice, 0, FMath::Max<int64>(0, WinnerHome->Money)));
			}
			Deciders[Loser].bYielded = true;
			TenureChronicle(World, EChronicleType::LandDeal, Homes[Deciders[Winner].Slot].Head, Homes[Deciders[Loser].Slot].Head);
		}
		else
		{
			// Arbitrage du village : l'ancien tenant d'abord, puis le plus grand besoin (bouches par hectare tenu), puis l'ordre fixe.
			const FLandOption& O = DA.Options[DA.Claims[DA.Next]];
			const FLocationId Former = O.WildIndex != INDEX_NONE ? World.WildPlots[O.WildIndex].FormerHome : FLocationId();
			auto Need = [&World](const FTenureHome& H) -> int64
			{
				const FSimLocation* L = FindLocation(World, H.Home);
				const int64 Area = H.Parcel != INDEX_NONE ? World.Parcels[H.Parcel].AreaM2() : 0;
				return (int64)(L ? L->Mouths : 0) * 1000000 / (Area + 10000);
			};
			const int64 NeedA = Need(HA), NeedB = Need(HB);
			if (Former.IsValid() && (HA.Home == Former) != (HB.Home == Former)) { Winner = HA.Home == Former ? A : B; }
			else if (NeedA != NeedB) { Winner = NeedA > NeedB ? A : B; }
			else { Winner = HA.Home.Value < HB.Home.Value ? A : B; }
			Loser = Winner == A ? B : A;
			Deciders[Loser].bLost = true;
			const FNpcId WinnerHead = Homes[Deciders[Winner].Slot].Head;
			const FNpcId LoserHead = Homes[Deciders[Loser].Slot].Head;
			TenureChronicle(World, EChronicleType::LandArbitration, WinnerHead, LoserHead);
			if (WinnerHead.IsValid() && LoserHead.IsValid())
			{
				AddOpinion(World, LoserHead, WinnerHead, EOpinionReason::LandDispute, T.GrudgeValue, (FSimTime)T.GrudgeYears * SimTime::Year);
			}
		}
		++Deciders[Loser].Next;
		return Winner;
	}

	// Le village accorde la terre : la parcelle bouge (ou nait), l'ancienne devient friche, le lieu « champ » suit avec ses outils.
	void TenureGrant(FSimWorld& World, const FSimJobDef& LandJob, FTenureHome& H, const FLandOption& O)
	{
		const bool bPresent = World.bDailyLifeEnabled;
		const int32 Today = TenureToday(World);
		if (O.Origin == ELandOrigin::Vacant)
		{
			// Le champ d'un foyer qui n'a plus de paysan va a qui le travaillera, avec ses outils, son grain et ses cultures.
			FSimParcel& P = World.Parcels[O.ParcelIndex];
			World.ParcelByLocation[(int32)P.Home.Value - 1] = INDEX_NONE;
			P.Home = H.Home;
			P.HeldSinceDay = Today;
			LinkParcel(World, O.ParcelIndex);
			H.Parcel = O.ParcelIndex;
			TenureChronicle(World, EChronicleType::LandTaken, H.Head);
			return;
		}

		int32 Index = H.Parcel;
		if (Index != INDEX_NONE)
		{
			// Il quitte sa terre : elle devient friche. Les gerbes se battent avant de partir ; ce qui est sur pied est perdu.
			FSimParcel& Old = World.Parcels[Index];
			FSimWildPlot& W = World.WildPlots.AddDefaulted_GetRef();
			W.CellX = Old.CellX;
			W.CellY = Old.CellY;
			W.SizeX = Old.SizeX;
			W.SizeY = Old.SizeY;
			W.FormerHome = H.Home;
			W.SinceDay = Today;
			MarkLandCells(World, Old.CellX, Old.CellY, Old.SizeX, Old.SizeY, ELandUse::Fallow);
			if (FSimLocation* Place = SimStock::Find(World, Old.Place))
			{
				for (FSimSole& S : Old.Soles)
				{
					if (S.SheafKg > 0 && S.SheafCrop != ECrop::None && World.Eco.Crop[(int32)S.SheafCrop].IsValid())
					{
						SimStock::Produce(World, *Place, World.Eco.Crop[(int32)S.SheafCrop], S.SheafKg);
					}
					S.SheafKg = 0;
				}
			}
		}
		else
		{
			Index = World.Parcels.AddDefaulted();
			World.Parcels[Index].Home = H.Home;
		}

		FSimParcel& P = World.Parcels[Index];                     // relu apres l'ajout : le tableau a pu bouger
		P.CellX = O.Cell.X;
		P.CellY = O.Cell.Y;
		P.SizeX = (uint8)O.Size.X;
		P.SizeY = (uint8)O.Size.Y;
		P.HeldSinceDay = Today;
		P.Flags = O.Flags;
		// Pendant « l'histoire », la terre est supposee travaillee depuis longtemps : ni defrichement ni terrasses a batir.
		P.PrepMinutesLeft = bPresent ? O.PrepMinutes : 0;
		if (P.PrepMinutesLeft <= 0) { P.Flags &= (uint8)~ParcelFlag::Clearing; }
		MarkLandCells(World, P.CellX, P.CellY, P.SizeX, P.SizeY, ELandUse::Field);
		if (O.WildIndex != INDEX_NONE)
		{
			World.WildPlots[O.WildIndex].SizeX = 0;                // reprise : retiree a la fin de la decision
			World.WildPlots[O.WildIndex].SizeY = 0;
		}
		RefreshParcelQuality(World, P);
		InitParcelSoles(World, P, !bPresent);

		FTenureSurvey S;
		TenureSurvey(World, O.Cell, O.Size, true, ELandUse::Field, 0, S);   // seulement l'altitude du milieu
		const FIntPoint Center = P.CenterMeters();
		const FIntVector Position(Center.X, Center.Y, S.AltitudeM);
		if (P.Place.IsValid())
		{
			if (FSimLocation* Place = SimStock::Find(World, P.Place)) { Place->PositionMeters = Position; }
		}
		else
		{
			const FLocationId Place = MakeParcelPlace(World, LandJob, Position);
			World.Parcels[Index].Place = Place;                    // MakeParcelPlace n'ajoute qu'un lieu : la parcelle n'a pas bouge
		}
		LinkParcel(World, Index);
		H.Parcel = Index;
		TenureChronicle(World, EChronicleType::LandTaken, H.Head);
	}

	// Les deux couts les plus lourds d'une option, pour les raisons.
	void TenureHeaviest(const FLandOption& O, FSimLandChoice& C)
	{
		for (int32 t = (int32)ELandTerm::Risk; t < (int32)ELandTerm::Count; ++t)
		{
			const int32 V = O.Terms[t];
			if (V <= 0) { continue; }
			if (C.Term[0] == ELandTerm::None || V > C.TermValue[0])
			{
				C.Term[1] = C.Term[0];
				C.TermValue[1] = C.TermValue[0];
				C.Term[0] = (ELandTerm)t;
				C.TermValue[0] = V;
			}
			else if (C.Term[1] == ELandTerm::None || V > C.TermValue[1])
			{
				C.Term[1] = (ELandTerm)t;
				C.TermValue[1] = V;
			}
		}
	}

	void TenureRecordChoice(FSimWorld& World, const FSimLandChoice& Choice)
	{
		const int32 At = Algo::LowerBound(World.LandChoices, Choice, [](const FSimLandChoice& A, const FSimLandChoice& B) { return A.Home.Value < B.Home.Value; });
		if (World.LandChoices.IsValidIndex(At) && World.LandChoices[At].Home == Choice.Home)
		{
			// « Je garde ma terre » ne fait pas oublier pourquoi on l'a prise : le grand choix garde ses raisons.
			const bool bKeepBigChoice = Choice.Outcome == ELandOutcome::Stay && World.LandChoices[At].Outcome != ELandOutcome::Stay;
			if (!bKeepBigChoice) { World.LandChoices[At] = Choice; }
		}
		else { World.LandChoices.Insert(Choice, At); }
	}
}

// =====================================================================
//  Decider
// =====================================================================
void AssignParcels(FSimWorld& World)
{
	ReconsiderLand(World, ELandTrigger::Landless);
}

void ReconsiderLand(FSimWorld& World, ELandTrigger Trigger, int32 SeasonSlot)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_ReconsiderLand);
	const double StartSeconds = FPlatformTime::Seconds();          // mesure seulement : n'entre dans aucune decision
	const FSimJobDef* LandJob = TenureLandJob(World);
	if (!LandJob) { return; }
	const FTenureRules& T = World.Tenure;

	// 1) Les foyers paysans, et ceux qui se posent la question.
	TArray<FTenureHome> Homes;
	TArray<uint8> ParcelWorked;
	TenureFindHomes(World, *LandJob, Homes, ParcelWorked);
	TArray<int32> Asking;
	for (int32 h = 0; h < Homes.Num(); ++h)
	{
		const int32 P = Homes[h].Parcel;
		// En debut de saison, chaque foyer y repense a son jour : (maison % SeasonSpreadDays). Le travail du village est etale sur ces jours.
		const bool bMyDay = Trigger == ELandTrigger::Season
			&& (SeasonSlot == INDEX_NONE || (int32)(Homes[h].Home.Value % (uint32)FMath::Max(1, T.SeasonSpreadDays)) == SeasonSlot);
		// Un foyer sans terre cherche a son jour lui aussi : la terre ne change pas d'un jour a l'autre. Seul l'appel « sans terre »
		// (creation du village, nouveau foyer) le fait chercher tout de suite.
		const bool bAsk = bMyDay || (P == INDEX_NONE && Trigger == ELandTrigger::Landless) || (P != INDEX_NONE && World.Parcels[P].HasFlag(ParcelFlag::Shaken));
		if (bAsk) { Asking.Add(h); }
	}
	for (FSimParcel& P : World.Parcels) { P.Flags &= (uint8)~ParcelFlag::Shaken; }   // le choc est pris en compte, meme par un champ sans paysan
	if (Asking.Num() == 0) { return; }

	// Plusieurs passes : celui qui a perdu toutes ses reclamations regarde de nouveau, sur une carte ou les terres accordees sont prises.
	int32 Landless = 0;
	for (int32 Pass = 0; Pass < FMath::Max(1, T.MaxPasses) && Asking.Num() > 0; ++Pass)
	{
		if (Pass > 0)
		{
			ParcelWorked.Init(0, World.Parcels.Num());
			for (const FTenureHome& H : Homes) { if (H.Parcel != INDEX_NONE) { ParcelWorked[H.Parcel] = 1; } }
		}
		// 2) Chacun regarde ses options, les note, et dresse la liste de ce qu'il reclamera.
		FTenureMap Map;
		TenureBuildMap(World, ParcelWorked, Map);
		TArray<FTenureDecider> Deciders;
		Deciders.SetNum(Asking.Num());
		for (int32 d = 0; d < Asking.Num(); ++d)
		{
			FTenureDecider& D = Deciders[d];
			D.Slot = Asking[d];
			FTenureContext Ctx;
			TenureMakeContext(World, Homes[D.Slot], Ctx);
			TenureGatherOptions(World, Map, Ctx, D.Options);
			D.bHasOwn = Ctx.OwnParcel != INDEX_NONE;
			for (const FLandOption& O : D.Options) { if (O.Origin == ELandOrigin::Own) { D.OwnValue = O.Value; } }
			// L'habitude : pour quitter sa terre, il faut nettement mieux. Sans terre, toute terre qui nourrit vaut d'etre prise.
			const int64 Bar = D.bHasOwn ? (int64)D.OwnValue + (int64)FMath::Abs(D.OwnValue) * Ctx.HabitPerMille / TenureOne : 0;
			for (int32 o = 0; o < D.Options.Num(); ++o)
			{
				if (D.Options[o].Origin != ELandOrigin::Own && D.Options[o].Value > Bar) { D.Claims.Add(o); }
			}
			if (D.Claims.Num() == 0) { D.Outcome = D.bHasOwn ? ELandOutcome::Stay : ELandOutcome::NoLand; }
		}

		// 3) Les reclamations, par tours. Une terre reclamee par un seul foyer lui est accordee ; a plusieurs, on negocie ou le village tranche.
		int32 Clearings = 0;
		for (const FSimParcel& P : World.Parcels) { Clearings += P.HasFlag(ParcelFlag::Clearing) && P.PrepMinutesLeft > 0 ? 1 : 0; }
		TSet<uint64> GrantedKeys;                                  // recherche seulement
		for (int32 Round = 0; Round < T.MaxRounds; ++Round)
		{
			struct FClaim { uint64 Key; uint32 Home; int32 Decider; };
			TArray<FClaim> Claims;
			for (int32 d = 0; d < Deciders.Num(); ++d)
			{
				FTenureDecider& D = Deciders[d];
				if (D.Outcome != ELandOutcome::None) { continue; }
				// Passe les terres deja accordees, et les defrichements que le seigneur ne permettra pas.
				while (D.Next < D.Claims.Num())
				{
					const FLandOption& O = D.Options[D.Claims[D.Next]];
					const bool bLordSaysNo = World.bDailyLifeEnabled && O.HasClearing() && Clearings >= T.MaxClearings;
					if (!GrantedKeys.Contains(TenureKey(O.Cell)) && !bLordSaysNo) { break; }
					D.bRefused |= bLordSaysNo;
					++D.Next;
				}
				if (D.Next >= D.Claims.Num()) { continue; }
				Claims.Add({ TenureKey(D.Options[D.Claims[D.Next]].Cell), Homes[D.Slot].Home.Value, d });
			}
			if (Claims.Num() == 0) { break; }
			Claims.Sort([](const FClaim& A, const FClaim& B) { return A.Key != B.Key ? A.Key < B.Key : A.Home < B.Home; });

			for (int32 i = 0; i < Claims.Num(); )
			{
				int32 j = i + 1;
				while (j < Claims.Num() && Claims[j].Key == Claims[i].Key) { ++j; }
				int32 Winner = Claims[i].Decider;
				for (int32 k = i + 1; k < j; ++k) { Winner = TenureDuel(World, Homes, Deciders, Winner, Claims[k].Decider); }
				FTenureDecider& D = Deciders[Winner];
				const FLandOption& O = D.Options[D.Claims[D.Next]];
				if (World.bDailyLifeEnabled && O.HasClearing() && Clearings >= T.MaxClearings)
				{
					D.bRefused = true;                                 // un autre defrichement vient d'etre permis dans ce tour
					++D.Next;
				}
				else
				{
					TenureGrant(World, *LandJob, Homes[D.Slot], O);
					if (O.HasClearing()) { TabooBroken(World, Homes[D.Slot].Head, ETaboo::ClearLand); }
					GrantedKeys.Add(Claims[i].Key);
					Clearings += World.bDailyLifeEnabled && O.HasClearing() ? 1 : 0;
					D.Granted = D.Claims[D.Next];
					D.Outcome = D.bHasOwn ? ELandOutcome::Move : ELandOutcome::Take;
				}
				i = j;
			}
		}

		// 4) Les raisons de chacun, gardees. Celui qui n'a rien obtenu dit pourquoi.
		Landless = 0;
		for (FTenureDecider& D : Deciders)
		{
			if (D.Outcome == ELandOutcome::None)
			{
				D.Outcome = D.bHasOwn ? ELandOutcome::Stay
					: (D.bLost ? ELandOutcome::Lost : (D.bYielded ? ELandOutcome::Yield : (D.bRefused ? ELandOutcome::Refused : ELandOutcome::NoLand)));
			}
			Landless += Homes[D.Slot].Parcel == INDEX_NONE ? 1 : 0;
			// Revenu sans rien trouver a reclamer : la vraie raison est celle de la passe d'avant (il a cede, perdu, ou ete refuse).
			if (Pass > 0 && D.Claims.Num() == 0) { continue; }
			FSimLandChoice C;
			C.Home = Homes[D.Slot].Home;
			C.Day = TenureToday(World);
			C.Trigger = Trigger;
			C.Outcome = D.Outcome;
			C.Options = (uint8)FMath::Min(D.Options.Num(), 255);
			int32 Chosen = D.Granted;
			if (Chosen == INDEX_NONE)
			{
				for (int32 o = 0; o < D.Options.Num() && Chosen == INDEX_NONE; ++o) { if (D.Options[o].Origin == ELandOrigin::Own) { Chosen = o; } }
			}
			if (Chosen == INDEX_NONE && D.Options.Num() > 0) { Chosen = 0; }   // sans terre : ce qu'il aurait voulu
			if (Chosen != INDEX_NONE)
			{
				const FLandOption& O = D.Options[Chosen];
				C.Chosen = O.Cell;
				C.ChosenValue = O.Value;
				C.Origin = O.Origin;
				TenureHeaviest(O, C);
				for (int32 o = 0; o < D.Options.Num(); ++o)
				{
					if (o != Chosen) { C.Second = D.Options[o].Cell; C.SecondValue = D.Options[o].Value; break; }   // triees : la premiere autre
				}
			}
			// Sa propre terre, telle qu'il la voyait : c'est elle qu'il quitte, et la raison est la.
			for (const FLandOption& O : D.Options)
			{
				if (O.Origin != ELandOrigin::Own) { continue; }
				FSimLandChoice Own;
				TenureHeaviest(O, Own);
				C.OwnValue = O.Value;
				C.OwnTerm = Own.Term[0];
				C.OwnTermValue = Own.TermValue[0];
			}
			TenureRecordChoice(World, C);
		}

		// Ceux qui n'ont toujours rien, et qui avaient quelque chose a reclamer, recommencent.
		TArray<int32> Again;
		for (const FTenureDecider& D : Deciders)
		{
			if (Homes[D.Slot].Parcel == INDEX_NONE && D.Claims.Num() > 0) { Again.Add(D.Slot); }
		}
		Asking = MoveTemp(Again);
	}

	// 5) Les friches reprises sortent de la liste ; qui vit de sa terre, qui vit de la halle : cela a pu changer.
	World.WildPlots.RemoveAll([](const FSimWildPlot& W) { return W.SizeX == 0; });
	SumMouths(World);
	if (Landless > 0)
	{
		UE_LOG(LogSimTenure, Log, TEXT("%d foyer(s) paysan(s) sans terre : rien d'acceptable a moins de %d m de leur maison"), Landless, T.SearchM);
	}
	UE_LOG(LogSimTenure, Verbose, TEXT("Choix des terres (%s) : %d foyers en %.2f ms"),
		LandTriggerName(Trigger), Homes.Num(), (FPlatformTime::Seconds() - StartSeconds) * 1000.0);
}

void EvaluateLandOptions(const FSimWorld& World, FLocationId Home, TArray<FLandOption>& Out)
{
	Out.Reset();
	const FSimJobDef* LandJob = TenureLandJob(World);
	if (!LandJob) { return; }
	TArray<FTenureHome> Homes;
	TArray<uint8> ParcelWorked;
	TenureFindHomes(World, *LandJob, Homes, ParcelWorked);
	FTenureHome H;
	H.Home = Home;
	H.Head = HouseholdHead(World, Home);
	for (const FTenureHome& Found : Homes) { if (Found.Home == Home) { H = Found; } }
	if (H.Parcel == INDEX_NONE)
	{
		if (const FSimParcel* P = FindParcel(World, Home)) { H.Parcel = (int32)(P - World.Parcels.GetData()); }
	}
	FTenureMap Map;
	TenureBuildMap(World, ParcelWorked, Map);
	FTenureContext Ctx;
	TenureMakeContext(World, H, Ctx);
	TenureGatherOptions(World, Map, Ctx, Out);
}

int32 HouseholdPrudence(const FSimWorld& World, FLocationId Home)
{
	const FNpcRecord* Head = World.FindNpc(HouseholdHead(World, Home));
	const int32 Courage = Head ? PersonalityAt(World, *Head, EPersonalityAxis::Courage) : 0;
	return (100 - Courage) * World.Tenure.PrudenceMaxPerMille / 200;
}

FNpcId HouseholdHead(const FSimWorld& World, FLocationId Home)
{
	const FSimJobDef* LandJob = TenureLandJob(World);
	FNpcId Best, BestAny;
	FSimTime Birth = MAX_int64, BirthAny = MAX_int64;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.State.Home != Home) { continue; }
		if (R.Identity.BirthTime < BirthAny) { BestAny = R.Identity.Id; BirthAny = R.Identity.BirthTime; }
		if (LandJob && R.State.Job == LandJob->Id && R.Identity.BirthTime < Birth) { Best = R.Identity.Id; Birth = R.Identity.BirthTime; }
	}
	return Best.IsValid() ? Best : BestAny;
}

const FSimLandChoice* FindLandChoice(const FSimWorld& World, FLocationId Home)
{
	FSimLandChoice Key;
	Key.Home = Home;
	const int32 At = Algo::LowerBound(World.LandChoices, Key, [](const FSimLandChoice& A, const FSimLandChoice& B) { return A.Home.Value < B.Home.Value; });
	return World.LandChoices.IsValidIndex(At) && World.LandChoices[At].Home == Home ? &World.LandChoices[At] : nullptr;
}

// =====================================================================
//  La terre qui change
// =====================================================================
void FinishLandPrep(FSimWorld& World, int32 ParcelIndex)
{
	if (!World.Parcels.IsValidIndex(ParcelIndex)) { return; }
	FSimParcel& P = World.Parcels[ParcelIndex];
	P.PrepMinutesLeft = 0;
	P.Flags &= (uint8)~ParcelFlag::Clearing;
	RefreshParcelQuality(World, P);                            // les terrasses comptent maintenant
	TenureChronicle(World, EChronicleType::LandCleared, HouseholdHead(World, P.Home));   // rare : un passage sur la population suffit
}

void RefreshWildPlots(FSimWorld& World)
{
	const int32 Today = TenureToday(World);
	for (const FSimWildPlot& W : World.WildPlots)
	{
		if (W.SizeX == 0) { continue; }
		const bool bForest = (Today - W.SinceDay) / SimCalendar::DaysPerYear >= World.Tenure.FallowToForestYears;
		MarkLandCells(World, W.CellX, W.CellY, W.SizeX, W.SizeY, bForest ? ELandUse::Forest : ELandUse::Fallow);
	}
}

int32 PrepMinutesForCell(const FTenureRules& Rules, uint8 Use)
{
	int32 PerHa = 0;
	switch ((ELandUse)Use)
	{
	case ELandUse::Free:   PerHa = Rules.BreakMinutesPerHa; break;
	case ELandUse::Fallow: PerHa = Rules.FallowMinutesPerHa; break;
	case ELandUse::Forest: PerHa = Rules.ForestMinutesPerHa; break;
	default: break;                                            // deja un champ
	}
	return (int32)((int64)PerHa * SimLand::CellAreaM2 / 10000);
}

// =====================================================================
//  Verification et debug
// =====================================================================
bool ValidateTenure(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 1; i < World.LandChoices.Num(); ++i)
	{
		if (World.LandChoices[i - 1].Home.Value >= World.LandChoices[i].Home.Value)
		{
			OutError = FString::Printf(TEXT("Raisons des choix : maison %u en double ou mal triee"), World.LandChoices[i].Home.Value);
			return false;
		}
	}
	TSet<FIntPoint> Fields;                                   // recherche seulement
	for (const FSimParcel& P : World.Parcels)
	{
		if (P.PrepMinutesLeft < 0)
		{
			OutError = FString::Printf(TEXT("Maison %u : travail de preparation negatif"), P.Home.Value);
			return false;
		}
		for (int32 Y = P.CellY; Y < P.CellY + P.SizeY; ++Y)
		{
			for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
			{
				Fields.Add(FIntPoint(X, Y));
				const FSimLandCell* C = World.Land.IsValid() ? World.Land->Find(FIntPoint(X, Y)) : nullptr;
				if (World.Land.IsValid() && (!C || C->Use != ELandUse::Field))
				{
					OutError = FString::Printf(TEXT("Maison %u : la cellule (%d, %d) de son champ est marquee %s"), P.Home.Value, X, Y, C ? LandUseName(C->Use) : TEXT("hors grille"));
					return false;
				}
			}
		}
	}
	TSet<FIntPoint> Wild;
	for (const FSimWildPlot& W : World.WildPlots)
	{
		for (int32 Y = W.CellY; Y < W.CellY + W.SizeY; ++Y)
		{
			for (int32 X = W.CellX; X < W.CellX + W.SizeX; ++X)
			{
				bool bAlready = false;
				Wild.Add(FIntPoint(X, Y), &bAlready);
				if (bAlready || Fields.Contains(FIntPoint(X, Y)))
				{
					OutError = FString::Printf(TEXT("Friche en (%d, %d) : la cellule (%d, %d) est aussi un champ ou une autre friche"), W.CellX, W.CellY, X, Y);
					return false;
				}
				const FSimLandCell* C = World.Land.IsValid() ? World.Land->Find(FIntPoint(X, Y)) : nullptr;
				if (C && C->Use != ELandUse::Fallow && C->Use != ELandUse::Forest)
				{
					OutError = FString::Printf(TEXT("Friche en (%d, %d) : la cellule (%d, %d) est marquee %s"), W.CellX, W.CellY, X, Y, LandUseName(C->Use));
					return false;
				}
			}
		}
	}
	return true;
}

FString FormatLandOption(const FLandOption& O)
{
	FString Text = FString::Printf(TEXT("%s en (%d, %d), a %d m : qualite %d, crue %d pour mille, travail %d h%s%s -> %d repas/an ="),
		LandOriginName(O.Origin), O.Cell.X, O.Cell.Y, O.DistanceM, O.QualityPerMille, O.ExposedPerMille, O.PrepMinutes / 60,
		(O.Flags & ParcelFlag::Terraces) ? TEXT(", terrasses") : TEXT(""), (O.Flags & ParcelFlag::Clearing) ? TEXT(", bois a defricher") : TEXT(""), O.Value);
	Text += FString::Printf(TEXT(" recolte %d"), O.Terms[(int32)ELandTerm::Harvest]);
	for (int32 t = (int32)ELandTerm::Risk; t < (int32)ELandTerm::Count; ++t)
	{
		if (O.Terms[t] != 0) { Text += FString::Printf(TEXT(" - %s %d"), LandTermName((ELandTerm)t), O.Terms[t]); }
	}
	return Text;
}

FString FormatLandChoice(const FSimWorld& World, const FSimLandChoice& C)
{
	const FSimDate Date = SimCalendar::ToDate((FSimTime)C.Day * SimTime::Day);
	FString Text = FString::Printf(TEXT("decision du %d %s an %d (%s, %d options) : %s, %s en (%d, %d), %d repas/an"),
		Date.DayOfMonth, SimCalendar::MonthName(Date.Month), Date.Year,
		LandTriggerName(C.Trigger),
		(int32)C.Options, LandOutcomeName(C.Outcome), LandOriginName(C.Origin), C.Chosen.X, C.Chosen.Y, C.ChosenValue);
	if (C.Options > 1)
	{
		Text += FString::Printf(TEXT(" ; seconde option (%d, %d) : %d%s"), C.Second.X, C.Second.Y, C.SecondValue,
			C.SecondValue > C.ChosenValue ? TEXT(" (mieux, mais accordee a un autre)") : TEXT(""));
	}
	if (C.Outcome == ELandOutcome::Move && C.OwnTerm != ELandTerm::None)
	{
		Text += FString::Printf(TEXT(" ; sa terre ne valait plus que %d repas/an a ses yeux (surtout : %s %d)"), C.OwnValue, LandTermName(C.OwnTerm), C.OwnTermValue);
	}
	for (int32 t = 0; t < 2; ++t)
	{
		if (C.Term[t] != ELandTerm::None) { Text += FString::Printf(TEXT("%s%s %d"), t == 0 ? TEXT(" ; plus lourds : ") : TEXT(", "), LandTermName(C.Term[t]), C.TermValue[t]); }
	}
	return Text;
}

FString DescribeLandChoices(const FSimWorld& World)
{
	int32 Outcomes[(int32)ELandOutcome::Count] = {}, Origins[(int32)ELandOrigin::Count] = {}, Heaviest[(int32)ELandTerm::Count] = {};
	for (const FSimLandChoice& C : World.LandChoices)
	{
		++Outcomes[(int32)C.Outcome];
		++Origins[(int32)C.Origin];
		++Heaviest[(int32)C.Term[0]];
	}
	FString Text = FString::Printf(TEXT("Choix des terres : %d foyers ; issues :"), World.LandChoices.Num());
	for (int32 o = 1; o < (int32)ELandOutcome::Count; ++o) { Text += FString::Printf(TEXT(" %s %d"), LandOutcomeName((ELandOutcome)o), Outcomes[o]); }
	Text += TEXT(" ; terre choisie :");
	for (int32 o = 0; o < (int32)ELandOrigin::Count; ++o) { Text += FString::Printf(TEXT(" %s %d"), LandOriginName((ELandOrigin)o), Origins[o]); }
	Text += TEXT(" ; cout le plus lourd :");
	for (int32 t = 1; t < (int32)ELandTerm::Count; ++t) { if (Heaviest[t] > 0) { Text += FString::Printf(TEXT(" %s %d"), LandTermName((ELandTerm)t), Heaviest[t]); } }

	// Distances maison-champ, et ce que font les hardis et les prudents. Un passage sur la population pour les chefs de foyer.
	const FSimJobDef* LandJob = TenureLandJob(World);
	TArray<FTenureHome> Homes;
	TArray<uint8> ParcelWorked;
	if (LandJob) { TenureFindHomes(World, *LandJob, Homes, ParcelWorked); }
	int32 Bands[5] = {};
	int64 Count[2] = {}, Distance[2] = {}, Quality[2] = {}, Exposed[2] = {}, Moves[2] = {};
	int32 Terraced = 0, Clearing = 0;
	for (const FTenureHome& H : Homes)
	{
		if (H.Parcel == INDEX_NONE) { continue; }
		const FSimParcel& P = World.Parcels[H.Parcel];
		FTenureContext Ctx;
		Ctx.HomeMeters = FindLocation(World, H.Home)->PositionMeters;
		const int32 D = TenureDistanceM(Ctx, FIntPoint(P.CellX, P.CellY), FIntPoint(P.SizeX, P.SizeY));
		++Bands[D < 250 ? 0 : D < 500 ? 1 : D < 1000 ? 2 : D < 2000 ? 3 : 4];
		FTenureSurvey S;
		TenureSurvey(World, FIntPoint(P.CellX, P.CellY), FIntPoint(P.SizeX, P.SizeY), true, ELandUse::Field, World.Tenure.FloodExposedDm, S);   // la vraie exposition
		const FNpcRecord* Head = World.FindNpc(H.Head);
		const int32 g = Head && PersonalityAt(World, *Head, EPersonalityAxis::Courage) >= 0 ? 0 : 1;
		++Count[g];
		Distance[g] += D;
		Quality[g] += P.QualityPerMille;
		Exposed[g] += S.Exposed;
		const FSimLandChoice* C = FindLandChoice(World, H.Home);
		Moves[g] += C && (C->Outcome == ELandOutcome::Move) ? 1 : 0;
		Terraced += P.HasFlag(ParcelFlag::Terraces) ? 1 : 0;
		Clearing += P.PrepMinutesLeft > 0 ? 1 : 0;
	}
	Text += FString::Printf(TEXT("\nChamp a moins de 250 m de la maison : %d, 250-500 : %d, 500-1000 : %d, 1000-2000 : %d, plus loin : %d ; terrasses %d ; terres en preparation %d"),
		Bands[0], Bands[1], Bands[2], Bands[3], Bands[4], Terraced, Clearing);
	for (int32 g = 0; g < 2; ++g)
	{
		const int64 N = FMath::Max<int64>(1, Count[g]);
		Text += FString::Printf(TEXT("\n%s : %lld foyers, champ a %lld m, qualite %lld, expose a la crue %lld pour mille, viennent de changer %lld"),
			g == 0 ? TEXT("Hardis (courage >= 0)") : TEXT("Prudents (courage < 0)"), Count[g], Distance[g] / N, Quality[g] / N, Exposed[g] / N, Moves[g]);
	}
	int32 Fallow = 0, Forest = 0;
	const int32 Today = TenureToday(World);
	for (const FSimWildPlot& W : World.WildPlots) { ((Today - W.SinceDay) / SimCalendar::DaysPerYear >= World.Tenure.FallowToForestYears ? Forest : Fallow) += 1; }
	Text += FString::Printf(TEXT("\nChamps abandonnes : %d friches, %d devenus bois"), Fallow, Forest);
	return Text;
}

const TCHAR* LandTriggerName(ELandTrigger Trigger)
{
	switch (Trigger)
	{
	case ELandTrigger::Season: return TEXT("debut de saison");
	case ELandTrigger::Shock:  return TEXT("apres un choc");
	default:                   return TEXT("sans terre");
	}
}

const TCHAR* LandTermName(ELandTerm Term)
{
	switch (Term)
	{
	case ELandTerm::Harvest:  return TEXT("recolte");
	case ELandTerm::Risk:     return TEXT("risque");
	case ELandTerm::Prudence: return TEXT("prudence");
	case ELandTerm::Travel:   return TEXT("trajet");
	case ELandTerm::Work:     return TEXT("travail");
	case ELandTerm::Rent:     return TEXT("champart");
	case ELandTerm::Change:   return TEXT("changement");
	default:                  return TEXT("rien");
	}
}

const TCHAR* LandOutcomeName(ELandOutcome Outcome)
{
	switch (Outcome)
	{
	case ELandOutcome::Stay:    return TEXT("garde sa terre");
	case ELandOutcome::Take:    return TEXT("prend une terre");
	case ELandOutcome::Move:    return TEXT("change de terre");
	case ELandOutcome::Yield:   return TEXT("a cede sa place");
	case ELandOutcome::Lost:    return TEXT("deboute par le village");
	case ELandOutcome::Refused: return TEXT("defrichement refuse");
	case ELandOutcome::NoLand:  return TEXT("rien d'acceptable");
	default:                    return TEXT("?");
	}
}

const TCHAR* LandOriginName(ELandOrigin Origin)
{
	switch (Origin)
	{
	case ELandOrigin::Own:    return TEXT("sa terre");
	case ELandOrigin::Vacant: return TEXT("champ sans paysan");
	case ELandOrigin::Free:   return TEXT("prairie");
	case ELandOrigin::Fallow: return TEXT("friche");
	case ELandOrigin::Forest: return TEXT("bois");
	default:                  return TEXT("?");
	}
}

// =====================================================================
//  Sauvegarde
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimWildPlot& W)
{
	Ar << W.CellX << W.CellY << W.SizeX << W.SizeY << W.FormerHome << W.SinceDay;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimLandChoice& C)
{
	Ar << C.Home << C.Day << C.Chosen << C.Second << C.ChosenValue << C.SecondValue;
	for (int32 t = 0; t < 2; ++t)
	{
		SimArchive::SerializeEnum(Ar, C.Term[t]);
		Ar << C.TermValue[t];
	}
	SimArchive::SerializeEnum(Ar, C.Trigger);
	SimArchive::SerializeEnum(Ar, C.Outcome);
	SimArchive::SerializeEnum(Ar, C.Origin);
	Ar << C.Options;
	return Ar;
}

void SerializeLandChoiceOwn(FArchive& Ar, FSimLandChoice& C)
{
	Ar << C.OwnValue << C.OwnTermValue;
	SimArchive::SerializeEnum(Ar, C.OwnTerm);
}

// =====================================================================
//  Phase 8 : heriter d'un champ
// =====================================================================
void TransferParcel(FSimWorld& World, int32 ParcelIndex, FLocationId NewHome, FNpcId Head)
{
	if (!World.Parcels.IsValidIndex(ParcelIndex) || !FindLocation(World, NewHome) || FindParcel(World, NewHome)) { return; }
	FSimParcel& P = World.Parcels[ParcelIndex];
	World.ParcelByLocation[(int32)P.Home.Value - 1] = INDEX_NONE;
	P.Home = NewHome;
	P.HeldSinceDay = TenureToday(World);
	LinkParcel(World, ParcelIndex);
	TenureChronicle(World, EChronicleType::LandTaken, Head);
}

bool ArbitrateHeirs(FSimWorld& World, int32 ParcelIndex, FLocationId HomeA, FNpcId A, FLocationId HomeB, FNpcId B)
{
	if (!World.Parcels.IsValidIndex(ParcelIndex)) { return false; }
	const int64 Harvest = (int64)World.Parcels[ParcelIndex].LastHarvest * FMath::Max(1, World.Economy.PortionsPerKg);
	TArray<FTenureHome> Homes;
	TArray<FTenureDecider> Deciders;
	const FLocationId Where[2] = { HomeA, HomeB };
	const FNpcId Heads[2] = { A, B };
	for (int32 k = 0; k < 2; ++k)
	{
		const FSimLocation* L = FindLocation(World, Where[k]);
		FTenureHome& H = Homes.AddDefaulted_GetRef();
		H.Home = Where[k];
		H.Head = Heads[k];
		FTenureDecider& D = Deciders.AddDefaulted_GetRef();
		D.Slot = k;
		// L'enjeu : ce que sa maison mangerait vraiment de cette recolte, deux repas par bouche et par jour.
		FLandOption& O = D.Options.AddDefaulted_GetRef();
		O.ParcelIndex = ParcelIndex;
		O.Value = (int32)FMath::Min<int64>(Harvest, (int64)(L ? L->Mouths : 1) * 2 * SimCalendar::DaysPerYear);
		D.Claims.Add(0);
	}
	return TenureDuel(World, Homes, Deciders, 0, 1) == 1;
}
