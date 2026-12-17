#include "TownLife/TownFieldsActor.h"

#include "ChunckManager.h"
#include "TownFieldMeshes.h"
#include "Sim/SimLand.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

// =====================================================================
//  PNJ, phase 5 : les champs du VILLAGE SIMULE, dessines a partir de la vue des champs (Sim/SimFieldView.h).
//
//  Chaque sole est coupee en carreaux de 20 sillons sur 20 m. Un carreau n'est refait que quand ce qu'on y voit change :
//  le sillon en cours y avance d'un metre (de pres) ou de dix (de loin), la culture pousse d'un palier, l'etape change.
//  Tout vient de la vue et de l'horloge : deux machines dessinent le meme carreau de la meme facon, et un joueur qui
//  s'eloigne puis revient retrouve le carreau refait a l'identique, a l'etat du moment.
//  Affichage PROVISOIRE : la terre elle-meme ne change pas encore (spec. de la couche voxel : Docs/PNJ_phase5_couche_voxel_champs.md).
// =====================================================================

static TAutoConsoleVariable<float> CVarSimFieldsNear(
	TEXT("TownLife.SimFieldsNear"), 60.f,
	TEXT("Village simule : distance (metres) jusqu'ou ses champs sont dessines sillon par sillon et plante par plante."));
static TAutoConsoleVariable<float> CVarSimFieldsRadius(
	TEXT("TownLife.SimFieldsRadius"), 450.f,
	TEXT("Village simule : distance (metres) jusqu'ou ses champs se voient (terre retournee, couvert, chaume)."));

namespace
{
	// Noms prefixes "SimTile" : uniques dans le build unity.
	constexpr int32 SimTileRows = 20;                 // sillons par carreau
	constexpr double SimTileCm = 2000.0;              // longueur d'un carreau
	constexpr double SimTileSegCm = 200.0;            // un morceau de sillon (forme ChampSillon : 2 m)

	ETownCrop SimTileCrop(ECrop Crop)
	{
		switch (Crop)
		{
		case ECrop::Oats:    return ETownCrop::Oats;
		case ECrop::Legumes: return ETownCrop::Beans;
		default:             return ETownCrop::Wheat;   // ble et seigle : la meme forme
		}
	}

	bool SimTileIsCrop(EFieldLook Look) { return Look == EFieldLook::Crop || Look == EFieldLook::CropWeedy; }
	bool SimTileHasRidges(EFieldLook Look)
	{
		return Look == EFieldLook::Ploughed || Look == EFieldLook::Harrowed || Look == EFieldLook::Sown || SimTileIsCrop(Look);
	}
	bool SimTileIsCut(EFieldLook Look) { return Look == EFieldLook::Stubble || Look == EFieldLook::Reaped || Look == EFieldLook::Sheaves; }

	// Les bornes d'un carreau dans sa sole.
	struct FSimTileSpan
	{
		int32 Row0 = 0, Row1 = 0;     // sillons [Row0, Row1[
		double A0 = 0.0, A1 = 0.0;    // cm le long des sillons
	};
	FSimTileSpan SimTileSpanOf(const FieldView::FRows& R, int32 Along, int32 Across)
	{
		FSimTileSpan S;
		S.Row0 = Across * SimTileRows;
		S.Row1 = FMath::Min(S.Row0 + SimTileRows, R.Rows);
		S.A0 = Along * SimTileCm;
		S.A1 = FMath::Min(S.A0 + SimTileCm, R.LengthCm);
		return S;
	}

	// Les reglages des champs du plan (TownFieldsActor.cpp) valent aussi ici. Le pointeur est garde : le chercher a chaque
	// image coute, et le moteur le signale (« many FindConsoleObject() calls »). Nul tant que la variable n'existe pas.
	float SimTileConsoleFloat(IConsoleVariable*& Cached, const TCHAR* Name, float Default)
	{
		if (!Cached) Cached = IConsoleManager::Get().FindConsoleVariable(Name);
		return Cached ? Cached->GetFloat() : Default;
	}
	IConsoleVariable* GSimTileFieldsShow = nullptr;
	IConsoleVariable* GSimTileFieldsBudget = nullptr;
}

void ATownFieldsActor::UpdateSimFields(const FSimFieldView& View, const AChunckManager& Manager, double GameSeconds, const TArray<FVector>& ViewersCm)
{
	// Memes interrupteur et budget que les champs du plan (TownFieldsActor.cpp).
	if (SimTileConsoleFloat(GSimTileFieldsShow, TEXT("TownLife.FieldsShow"), 1.f) == 0.f || ViewersCm.Num() == 0 || View.Parcels.Num() == 0)
	{
		for (TPair<int64, FStripView>& T : SimTiles) ReleaseStrip(T.Value);
		SimTiles.Reset();
		SimTodo.Reset();
		return;
	}
	if (!EnsureMeshes()) return;
	const double T0 = FPlatformTime::Seconds();
	if (T0 >= NextSimScanReal)
	{
		NextSimScanReal = T0 + 0.3;
		SimTodo.Reset();
		const double NearCm = 100.0 * CVarSimFieldsNear.GetValueOnGameThread(), FarCm = 100.0 * CVarSimFieldsRadius.GetValueOnGameThread();
		const double CellCm = SimLand::CellMeters * 100.0;
		TSet<int64> Keep;
		for (int32 p = 0; p < View.Parcels.Num(); ++p)
		{
			const FSimFieldParcelView& P = View.Parcels[p];
			const FBox2D Box(FVector2D(P.CellX, P.CellY) * CellCm, FVector2D(P.CellX + P.SizeX, P.CellY + P.SizeY) * CellCm);
			double ParcelDist = TNumericLimits<double>::Max();
			for (const FVector& V : ViewersCm) ParcelDist = FMath::Min(ParcelDist, FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(FVector2D(V))));
			if (ParcelDist > FarCm * 1.05) continue;
			for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
			{
				const FSimFieldSoleView& S = P.Soles[s];
				const FieldView::FRows R = FieldView::SoleRows(P, s);
				if (R.Rows <= 0 || R.LengthCm <= 0.0) continue;
				const double Done = FieldView::DoneAt(View, p, s, GameSeconds);
				int32 Front = 0;
				double FrontCm = 0.0;
				FieldView::Frontier(R, Done, Front, FrontCm);
				const int32 NumAlong = FMath::CeilToInt32(R.LengthCm / SimTileCm), NumAcross = (R.Rows + SimTileRows - 1) / SimTileRows;
				for (int32 b = 0; b < NumAcross; ++b)
				{
					for (int32 a = 0; a < NumAlong; ++a)
					{
						const FSimTileSpan Span = SimTileSpanOf(R, a, b);
						const FVector2D Center = FieldView::RowPoint(R, 0.5 * (Span.Row0 + Span.Row1 - 1), 0.5 * (Span.A0 + Span.A1));
						const double Radius = 0.5 * FMath::Sqrt(FMath::Square((Span.Row1 - Span.Row0) * (double)FieldView::RowCm) + FMath::Square(Span.A1 - Span.A0));
						double D = TNumericLimits<double>::Max();
						for (const FVector& V : ViewersCm) D = FMath::Min(D, FMath::Max(0.0, FVector2D::Distance(Center, FVector2D(V)) - Radius));
						const int64 Id = ((int64)P.Place << 24) | ((int64)s << 20) | ((int64)b << 10) | (int64)a;
						const FStripView* Old = SimTiles.Find(Id);
						if (D > FarCm * (Old ? 1.05 : 1.0)) continue;
						FSimWant W;
						W.Id = Id;
						W.Dist = (float)D;
						W.bNear = D < NearCm * (Old && Old->bNear ? 1.15 : 1.0);
						W.Parcel = p;
						W.Sole = s;
						W.Along = a;
						W.Across = b;
						W.Done = Done;
						// Ce que l'etape a fait dans ce carreau : passages finis, et longueur du passage en cours qui y tombe.
						const int32 Pass0 = Span.Row0 / R.Pass, Pass1 = (Span.Row1 - 1) / R.Pass;
						const int32 FullPasses = FMath::Clamp(Front - Pass0, 0, Pass1 - Pass0 + 1);
						double Over = 0.0;
						if (Front >= Pass0 && Front <= Pass1)
						{
							const double Lo = FieldView::IsReturnPass(Front) ? R.LengthCm - FrontCm : 0.0;
							const double Hi = FieldView::IsReturnPass(Front) ? R.LengthCm : FrontCm;
							Over = FMath::Max(0.0, FMath::Min(Hi, Span.A1) - FMath::Max(Lo, Span.A0));
						}
						const int32 Part = FMath::FloorToInt32(Over / (W.bNear ? 100.0 : 1000.0));   // un metre de pres, dix de loin
						const int32 GrowthStep = S.Growth / (W.bNear ? 40 : 100);
						uint32 Key = HashCombineFast((uint32)S.Before | ((uint32)S.After << 4) | ((uint32)S.Crop << 8) | ((uint32)S.Step << 12) | (W.bNear ? 1u << 20 : 0u),
							HashCombineFast(((uint32)FullPasses << 12) | (uint32)Part, (uint32)GrowthStep));
						W.Key = (int32)(Key & 0x7fffffffu);   // jamais -1 : -1 veut dire « a refaire » (NoteDig)
						Keep.Add(Id);
						if (!Old || Old->Key != W.Key) SimTodo.Add(W);
					}
				}
			}
		}
		for (auto It = SimTiles.CreateIterator(); It; ++It)
		{
			if (Keep.Contains(It.Key())) continue;
			ReleaseStrip(It.Value());
			It.RemoveCurrent();
		}
		SimTodo.Sort([](const FSimWant& A, const FSimWant& B) { return A.Dist > B.Dist; });   // le plus proche a la fin
	}

	// Le budget de l'image, moins ce que les champs du plan en ont deja pris ; au moins un carreau par image.
	const double Budget = FMath::Max(SimTileConsoleFloat(GSimTileFieldsBudget, TEXT("TownLife.FieldsBudgetMs"), 1.2f), 0.f) / 1000.0 - FrameBuildSeconds;
	bool bFirst = true;
	while (SimTodo.Num() > 0 && (bFirst || FPlatformTime::Seconds() - T0 < Budget))
	{
		bFirst = false;
		const FSimWant W = SimTodo.Pop();
		const double B0 = FPlatformTime::Seconds();
		FStripView& Tile = SimTiles.FindOrAdd(W.Id);
		BuildSimTile(View, W, Manager, Tile);
		Tile.Key = W.Key;
		Tile.bNear = W.bNear;
		const double Ms = (FPlatformTime::Seconds() - B0) * 1000.0;
		SimBuildMsMax = FMath::Max(SimBuildMsMax, Ms);
		SimBuildMsTotal += Ms;
		++SimBuilds;
	}
}

void ATownFieldsActor::BuildSimTile(const FSimFieldView& View, const FSimWant& W, const AChunckManager& Manager, FStripView& Tile)
{
	using namespace TownFieldMeshes;
	// La vue a pu changer depuis le passage qui a demande ce carreau : on retrouve la parcelle par son champ.
	const uint32 Place = (uint32)(W.Id >> 24);
	const int32 p = FieldView::FindParcel(View, Place);
	if (p == INDEX_NONE)
	{
		ReleaseStrip(Tile);
		return;
	}
	const FSimFieldParcelView& P = View.Parcels[p];
	const FSimFieldSoleView& S = P.Soles[W.Sole];
	const FieldView::FRows R = FieldView::SoleRows(P, W.Sole);
	const FSimTileSpan Span = SimTileSpanOf(R, W.Along, W.Across);
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	auto Ground = [&](const FVector2D& Cm) { return Manager.TerrainGenerator.ComputeHeight((float)(Cm.X / VoxCm), (float)(Cm.Y / VoxCm)) * VoxCm; };
	const double MidAlong = 0.5 * (Span.A0 + Span.A1);
	Tile.CenterCm = FieldView::RowPoint(R, 0.5 * (Span.Row0 + Span.Row1 - 1), MidAlong);
	Tile.RadiusCm = 0.5 * FMath::Sqrt(FMath::Square((Span.Row1 - Span.Row0) * (double)FieldView::RowCm) + FMath::Square(Span.A1 - Span.A0));

	// Les trous proches : ni plante ni sillon dedans (crateres ET constructions des joueurs).
	TArray<FHole> Near;
	for (const FHole& H : Holes)
	{
		if (FVector2D::Distance(Tile.CenterCm, FVector2D(H.Cm)) < Tile.RadiusCm + H.Radius) Near.Add(H);
	}
	auto InHole = [&Near](const FVector& Pt)
	{
		for (const FHole& H : Near)
		{
			if (FVector::DistSquared(Pt, H.Cm) < FMath::Square(H.Radius + 15.f)) return true;
		}
		return false;
	};
	auto LookAt = [&](int32 Row, double AlongCm) { return FieldView::IsDone(R, W.Done, Row, AlongCm) ? S.After : S.Before; };

	const ETownCrop Crop = SimTileCrop(S.Crop);
	const float Growth = S.Growth / 1000.f;
	TArray<FTransform> Xf[Piece_Count];
	TArray<FLinearColor> Col[Piece_Count];

	if (!W.bNear)
	{
		// De loin : par bandes de sillons qui se ressemblent (au milieu du carreau), en morceaux de 4 m.
		int32 r = Span.Row0;
		while (r < Span.Row1)
		{
			const EFieldLook Look = LookAt(r, MidAlong);
			int32 e = r + 1;
			while (e < Span.Row1 && LookAt(e, MidAlong) == Look) ++e;
			float H = 0.f;
			FLinearColor C = FLinearColor::Black;
			if (SimTileIsCrop(Look) && Growth > 0.12f)
			{
				H = PlantHeight(Crop, Growth) * (Crop == ETownCrop::Cabbage ? 0.28f : 0.92f);
				C = CropColor(Crop, Growth) * 0.9f;
			}
			else if (Look == EFieldLook::Ploughed || (SimTileIsCrop(Look) && Growth <= 0.12f)) { H = 0.10f; C = FLinearColor(0.075f, 0.05f, 0.035f); }
			else if (Look == EFieldLook::Harrowed || Look == EFieldLook::Sown) { H = 0.05f; C = FLinearColor(0.10f, 0.07f, 0.045f); }
			else if (Look == EFieldLook::Dunged) { H = 0.06f; C = FLinearColor(0.06f, 0.045f, 0.03f); }
			else if (SimTileIsCut(Look) && TownFields::IsGrain(Crop)) { H = 0.18f; C = StrawColor * 0.8f; }
			if (H > 0.f)
			{
				const double Across = 0.5 * (r + e - 1);
				const double Width = (e - r) * (double)FieldView::RowCm / (TownFields::Rows * TownFields::RowM * 100.0);   // le couvert fait 7,2 m de large
				for (double M0 = Span.A0; M0 < Span.A1 - 1.0; M0 += 400.0)
				{
					const double M1 = FMath::Min(M0 + 400.0, Span.A1);
					const FVector2D P0 = FieldView::RowPoint(R, Across, M0), P1 = FieldView::RowPoint(R, Across, M1);
					const FVector A(P0.X, P0.Y, Ground(P0)), B(P1.X, P1.Y, Ground(P1));
					const FVector Side(FieldView::RowPoint(R, Across + 1.0, M0) - P0, 0.0);
					if (InHole((A + B) * 0.5)) continue;
					Xf[Piece_Canopy].Add(FTransform(LieAlong(B - A, Side), (A + B) * 0.5, FVector(FVector::Dist(A, B) / 400.0, Width, H)));
					Col[Piece_Canopy].Add(C);
				}
			}
			r = e;
		}
	}
	else
	{
		// De pres : le sol a chaque bord de sillon, tous les 2 m, garde avec le carreau (le terrain ne bouge pas sous lui).
		const int32 NodeRows = Span.Row1 - Span.Row0 + 1;
		const int32 Segs = FMath::Max(1, FMath::CeilToInt32((Span.A1 - Span.A0) / SimTileSegCm));
		if (Tile.Ground.Num() != NodeRows * (Segs + 1))
		{
			Tile.Ground.SetNumUninitialized(NodeRows * (Segs + 1));
			for (int32 i = 0; i < NodeRows; ++i)
			{
				for (int32 k = 0; k <= Segs; ++k)
				{
					const double Along = FMath::Min(Span.A0 + k * SimTileSegCm, Span.A1);
					Tile.Ground[i * (Segs + 1) + k] = (float)Ground(FieldView::RowPoint(R, Span.Row0 + i - 0.5, Along));
				}
			}
		}
		auto Point = [&](double Row, double AlongCm)
		{
			const double RI = FMath::Clamp(Row - Span.Row0 + 0.5, 0.0, NodeRows - 1.0001), KI = FMath::Clamp((AlongCm - Span.A0) / SimTileSegCm, 0.0, Segs - 0.0001);
			const int32 i = (int32)RI, k = (int32)KI;
			auto N = [&Tile, Segs](int32 a, int32 b) { return (double)Tile.Ground[a * (Segs + 1) + b]; };
			const FVector2D Pt = FieldView::RowPoint(R, Row, AlongCm);
			return FVector(Pt.X, Pt.Y, FMath::Lerp(FMath::Lerp(N(i, k), N(i, k + 1), KI - k), FMath::Lerp(N(i + 1, k), N(i + 1, k + 1), KI - k), RI - i));
		};

		const uint32 Seed = Hash3(Place, (uint32)(W.Sole * 4096 + W.Across * 64 + W.Along), 0x5EEDu);
		auto Plant = [&](EPiece Piece, int32 Row, double AlongCm, uint32 Id, float Height, float Wide, const FLinearColor& Color, double JitterCm)
		{
			const uint32 H = Hash3(Seed, Id, (uint32)Piece * 131u + (uint32)Row);
			const double JA = (ToFloat01(Hash3(H, 1u, 0u)) - 0.5) * 2.0 * JitterCm, JR = (ToFloat01(Hash3(H, 2u, 0u)) - 0.5) * 2.0 * JitterCm / FieldView::RowCm;
			const FVector Pt = Point(Row + JR, FMath::Clamp(AlongCm + JA, Span.A0, Span.A1));
			if (Near.Num() > 0 && InHole(Pt)) return;
			const float Z = Height * (0.86f + 0.28f * ToFloat01(Hash3(H, 3u, 0u))), XY = Wide * (0.9f + 0.2f * ToFloat01(Hash3(H, 4u, 0u)));
			Xf[Piece].Add(FTransform(FRotator(0.f, 360.f * ToFloat01(Hash3(H, 5u, 0u)), 0.f), Pt, FVector(XY, XY, Z)));
			const float Tone = 0.85f + 0.3f * ToFloat01(Hash3(H, 6u, 0u)), Warm = 0.94f + 0.12f * ToFloat01(Hash3(H, 7u, 0u));
			Col[Piece].Add(FLinearColor(Color.R * Tone * Warm, Color.G * Tone, Color.B * Tone));
		};

		constexpr EPiece CropPieces[(int32)ETownCrop::Count] = { Piece_Wheat, Piece_Beans, Piece_Oats, Piece_Cabbage };
		const EPiece CropPiece = CropPieces[(int32)Crop];
		const bool bGrain = TownFields::IsGrain(Crop);
		const double Space = 100.0 * (Crop == ETownCrop::Cabbage ? 0.62 : (Crop == ETownCrop::Beans ? 0.48 : 0.40));
		const FLinearColor Color = CropColor(Crop, Growth);
		const float Tall = PlantHeight(Crop, Growth);
		const float Wide = Crop == ETownCrop::Cabbage ? Tall : FMath::Lerp(0.45f, 1.15f, FMath::Clamp(Tall * 1.3f, 0.f, 1.f));
		for (int32 r = Span.Row0; r < Span.Row1; ++r)
		{
			// Les sillons, par morceaux de 2 m : frais et sombres apres la charrue, emiettes apres la herse, tasses sous la culture.
			for (int32 k = 0; k < Segs; ++k)
			{
				const double M0 = Span.A0 + k * SimTileSegCm, M1 = FMath::Min(M0 + SimTileSegCm, Span.A1);
				const EFieldLook Look = LookAt(r, 0.5 * (M0 + M1));
				const uint32 H = Hash3(Seed, (uint32)(r * 64 + k), 0x51u);
				if (Look == EFieldLook::Dunged)
				{
					// Le fumier : un tas tous les 4 m, un sillon sur deux, avant d'etre enfoui par la charrue.
					if ((r & 1) == 0 && (k & 1) == 0)
					{
						const FVector C = Point(r, 0.5 * (M0 + M1));
						if (Near.Num() == 0 || !InHole(C))
						{
							Xf[Piece_Ridge].Add(FTransform(FRotator(0.f, 360.f * ToFloat01(H), 0.f), C, FVector(0.35, 0.8, 1.8)));
							Col[Piece_Ridge].Add(FLinearColor(0.42f, 0.38f, 0.33f));
						}
					}
					continue;
				}
				if (!SimTileHasRidges(Look)) continue;
				const FVector A = Point(r, M0), B = Point(r, M1), Side = Point(r + 0.5, M0) - Point(r - 0.5, M0);
				const FVector C = (A + B) * 0.5 + FVector(0.0, 0.0, 3.0);   // le terrain, en voxels, a des marches : le sillon les couvre
				if (Near.Num() > 0 && InHole(C)) continue;
				float Old = 0.f, Flat = 1.15f;
				switch (Look)
				{
				case EFieldLook::Ploughed: Old = 0.f;   Flat = 1.15f; break;
				case EFieldLook::Harrowed: Old = 0.6f;  Flat = 0.55f; break;
				case EFieldLook::Sown:     Old = 0.45f; Flat = 0.6f;  break;
				default:                   Old = FMath::Clamp(0.3f + Growth, 0.f, 1.f); Flat = FMath::Lerp(0.7f, 0.5f, Growth); break;
				}
				FQuat Q = LieAlong(B - A, Side);
				if (H & 1u) Q = Q * FQuat(FVector::UpVector, UE_DOUBLE_PI);   // pas toujours dans le meme sens : moins de repetition
				Xf[Piece_Ridge].Add(FTransform(Q, C, FVector(FVector::Dist(A, B) / 200.0, 1.1, Flat * (0.9 + 0.2 * ToFloat01(Hash3(H, 1u, 0u))))));
				const float T = FMath::Lerp(0.62f, 0.95f, Old) * (0.93f + 0.14f * ToFloat01(Hash3(H, 2u, 0u)));
				Col[Piece_Ridge].Add(FLinearColor(T, T, T));
			}

			// Ce qui pousse, ou ce qui reste : la culture, le chaume, les herbes.
			const int32 N = FMath::FloorToInt32((Span.A1 - Span.A0) / Space);
			for (int32 k = 0; k < N; ++k)
			{
				const double M = Span.A0 + (k + 0.5) * Space;
				const EFieldLook Look = LookAt(r, M);
				const uint32 Id = (uint32)(W.Along * 512 + k);
				const uint32 Roll = Hash3(Seed, (uint32)(k * 32 + r), 3u);
				switch (Look)
				{
				case EFieldLook::Crop:
				case EFieldLook::CropWeedy:
					if (Growth > 0.06f) Plant(CropPiece, r, M, Id, Tall, Wide, Color, 7.0);
					if (Look == EFieldLook::CropWeedy && Roll % 4u == 0u) Plant(Piece_Weeds, r, M + Space * 0.5, Id, 0.6f, 0.8f, WeedColor, 15.0);
					break;
				case EFieldLook::Stubble:
				case EFieldLook::Reaped:
				case EFieldLook::Sheaves:
					// Deux touffes par place : les champs simules sont sur des pres, ou un chaume clairseme se perd dans l'herbe
					// du terrain. La couleur du sol viendra de la couche voxel (Docs/PNJ_phase5_couche_voxel_champs.md).
					if (bGrain)
					{
						const FLinearColor Straw = StrawColor * (Look == EFieldLook::Stubble ? 0.85f : 1.f);
						Plant(Piece_Stubble, r, M, Id, 1.f, 1.f, Straw, 8.0);
						Plant(Piece_Stubble, r, M + Space * 0.5, Id + 0x8000u, 1.f, 1.f, Straw, 8.0);
					}
					else if (Roll % 5u == 0u) Plant(Piece_Weeds, r, M, Id, 0.7f, 0.8f, WeedColor, 20.0);
					break;
				case EFieldLook::Grass:
					if (Roll % 3u == 0u) Plant(Piece_Weeds, r, M, Id, 1.f, 1.2f, WeedColor, 25.0);
					break;
				case EFieldLook::Dunged:
					if (Roll % 4u == 0u) Plant(Piece_Weeds, r, M, Id, 0.8f, 1.f, WeedColor, 25.0);
					break;
				default:
					break;   // terre nue : labour, hersage, semis
				}
			}
			// Les gerbes dressees sur ce qui est coupe : un sillon sur trois, tous les 5 m.
			if (r % 3 == 1 && bGrain)
			{
				for (double M = Span.A0 + 250.0; M < Span.A1; M += 500.0)
				{
					if (LookAt(r, M) == EFieldLook::Sheaves) Plant(Piece_Sheaf, r, M, (uint32)(M / 10.0), 1.f, 1.f, StrawColor, 30.0);
				}
			}
		}
	}
	for (int32 p2 = 0; p2 < Piece_Count; ++p2) SetPiece(Tile, (EPiece)p2, Xf[p2], Col[p2]);
}
