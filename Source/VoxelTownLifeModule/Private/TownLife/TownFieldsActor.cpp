#include "TownLife/TownFieldsActor.h"

#include "ChunckManager.h"
#include "TownFieldMeshes.h"
#include "TownLife/TownPopulation.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

using namespace SettlementHash;

static TAutoConsoleVariable<int32> CVarTownFields(
	TEXT("TownLife.FieldsShow"), 1,
	TEXT("Vie des villes : 1 = montre sillons, cultures et gerbes dans les champs, 0 = la terre seule."));
static TAutoConsoleVariable<float> CVarTownFieldsNear(
	TEXT("TownLife.FieldsNear"), 75.f,
	TEXT("Vie des villes : distance (metres) jusqu'ou les champs sont dessines plante par plante."));
static TAutoConsoleVariable<float> CVarTownFieldsRadius(
	TEXT("TownLife.FieldsRadius"), 450.f,
	TEXT("Vie des villes : distance (metres) jusqu'ou le couvert des champs se voit. Au-dela, la terre seule."));
static TAutoConsoleVariable<float> CVarTownFieldsBudgetMs(
	TEXT("TownLife.FieldsBudgetMs"), 1.2f,
	TEXT("Vie des villes : temps maximal par image (ms) pour refaire les lopins qui ont change."));

namespace
{
	constexpr int32 Segs = 20;               // un rang est coupe tous les ~1,94 m
	constexpr double SegM = TownFields::RowLengthM / Segs;
	constexpr int32 NodeRows = TownFields::Rows + 1;
	constexpr int32 MaxHoles = 4000;

	// Pose le long de Along, a plat sur la pente donnee par Side, le dessus TOUJOURS vers le ciel : selon l'orientation du
	// champ, Side est a droite ou a gauche d'Along.
	FQuat LieAlong(const FVector& Along, const FVector& Side)
	{
		const bool bLeft = Along.X * Side.Y - Along.Y * Side.X < 0.0;
		return FRotationMatrix::MakeFromXY(Along, bLeft ? -Side : Side).ToQuat();
	}

	// Couleur du couvert selon la culture et la pousse (espace lineaire).
	FLinearColor CropColor(ETownCrop Crop, float Growth)
	{
		const FLinearColor Young(0.12f, 0.19f, 0.035f);
		switch (Crop)
		{
		case ETownCrop::Wheat:
		case ETownCrop::Oats:
		{
			const FLinearColor Green(0.085f, 0.14f, 0.028f);
			const FLinearColor Ripe = Crop == ETownCrop::Wheat ? FLinearColor(0.50f, 0.32f, 0.08f) : FLinearColor(0.48f, 0.37f, 0.16f);
			if (Growth < 0.6f) return FMath::Lerp(Young, Green, Growth / 0.6f);
			return FMath::Lerp(Green, Ripe, FMath::SmoothStep(0.f, 1.f, (Growth - 0.6f) / 0.35f));
		}
		case ETownCrop::Beans: return FMath::Lerp(Young, FLinearColor(0.055f, 0.11f, 0.028f), Growth);
		default:               return FMath::Lerp(Young, FLinearColor(0.10f, 0.165f, 0.075f), Growth);   // choux, un peu bleutes
		}
	}
	const FLinearColor StrawColor(0.45f, 0.31f, 0.11f);
	const FLinearColor WeedColor(0.11f, 0.16f, 0.04f);

	// Hauteur d'une plante (1 = un metre), de la levee a la recolte.
	float PlantHeight(ETownCrop Crop, float Growth)
	{
		const float G = FMath::Clamp(Growth, 0.f, 1.f);
		switch (Crop)
		{
		case ETownCrop::Wheat: return 0.07f + 0.98f * FMath::SmoothStep(0.f, 0.75f, G);
		case ETownCrop::Oats:  return 0.07f + 0.90f * FMath::SmoothStep(0.f, 0.75f, G);
		case ETownCrop::Beans: return 0.07f + 0.72f * FMath::SmoothStep(0.f, 0.8f, G);
		default:               return 0.18f + 1.02f * FMath::SmoothStep(0.f, 0.9f, G);   // choux : toute la plante grossit
		}
	}
}

ATownFieldsActor::ATownFieldsActor()
{
	PrimaryActorTick.bCanEverTick = false;   // le sous-systeme appelle UpdateFields
	bReplicates = false;
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
}

bool ATownFieldsActor::EnsureMeshes()
{
	using namespace TownFieldMeshes;
	if (bMeshesTried) return Meshes.Num() == Piece_Count;
	bMeshesTried = true;
	const double T0 = FPlatformTime::Seconds();
	UMaterialInterface* Fallback = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInterface* Crops = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/TownLife/M_TownCrops.M_TownCrops"));
	UMaterialInterface* Soil = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/TownLife/M_TownSoil.M_TownSoil"));
	if (!Crops || !Soil) UE_LOG(LogTemp, Warning, TEXT("VIE DES VILLES | champs : materiaux M_TownCrops / M_TownSoil introuvables (/Game/TownLife), couleurs de secours"));
	Looks.Add(Crops ? Crops : Fallback);
	Looks.Add(Soil ? Soil : Fallback);

	static const TCHAR* Names[Piece_Count] = { TEXT("ChampSillon"), TEXT("ChampBle"), TEXT("ChampAvoine"), TEXT("ChampFeves"), TEXT("ChampChou"),
		TEXT("ChampChaume"), TEXT("ChampGerbe"), TEXT("ChampHerbes"), TEXT("ChampCouvert") };
	for (int32 p = 0; p < Piece_Count; ++p)
	{
		FMeshMaker M;
		switch (p)
		{
		case Piece_Ridge:   MakeRidge(M); break;
		case Piece_Wheat:   MakeGrain(M, false); break;
		case Piece_Oats:    MakeGrain(M, true); break;
		case Piece_Beans:   MakeBeans(M); break;
		case Piece_Cabbage: MakeCabbage(M); break;
		case Piece_Stubble: MakeStubble(M); break;
		case Piece_Sheaf:   MakeSheaf(M); break;
		case Piece_Weeds:   MakeWeeds(M); break;
		default:            MakeCanopy(M); break;
		}
		Meshes.Add(M.Finish(this, Names[p], Looks[p == Piece_Ridge ? 1 : 0]));
	}
	UE_LOG(LogTemp, Log, TEXT("VIE DES VILLES | champs : %d formes construites en %.1f ms"), Meshes.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
	return true;
}

void ATownFieldsActor::SetPiece(FStripView& View, EPiece Piece, const TArray<FTransform>& Xf, const TArray<FLinearColor>& Colors)
{
	int32& Slot = View.Comp[Piece];
	if (Xf.Num() == 0)
	{
		if (Slot != INDEX_NONE)
		{
			Pool[Slot]->ClearInstances();
			Pool[Slot]->SetVisibility(false);
			Free[Piece].Add(Slot);
			Slot = INDEX_NONE;
		}
		return;
	}
	if (Slot == INDEX_NONE && Free[Piece].Num() > 0) Slot = Free[Piece].Pop();
	if (Slot == INDEX_NONE)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(Piece != Piece_Ridge && Piece != Piece_Canopy && Piece != Piece_Stubble);
		C->bAffectDistanceFieldLighting = false;
		C->SetNumCustomDataFloats(3);
		C->SetStaticMesh(Meshes[Piece]);
		C->SetMaterial(0, Looks[Piece == Piece_Ridge ? 1 : 0]);
		C->SetWorldPositionOffsetDisableDistance(6000);   // le vent : de pres seulement
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		Slot = Pool.Add(C);
	}
	UInstancedStaticMeshComponent* C = Pool[Slot];
	C->ClearInstances();
	// Le composant au milieu du lopin : des positions petites dans ses instances.
	const FVector Origin = Xf[Xf.Num() / 2].GetLocation();
	C->SetWorldLocation(Origin);
	TArray<FTransform> Local = Xf;
	for (FTransform& T : Local) T.AddToTranslation(-Origin);
	C->AddInstances(Local, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ false);
	for (int32 k = 0; k < Colors.Num(); ++k)
	{
		const float Data[3] = { Colors[k].R, Colors[k].G, Colors[k].B };
		C->SetCustomData(k, MakeArrayView(Data, 3), false);
	}
	C->MarkRenderStateDirty();
	C->SetVisibility(true);
}

void ATownFieldsActor::ReleaseStrip(FStripView& View)
{
	const TArray<FTransform> NoXf;
	const TArray<FLinearColor> NoColor;
	for (int32 p = 0; p < Piece_Count; ++p) SetPiece(View, (EPiece)p, NoXf, NoColor);
}

void ATownFieldsActor::BuildStrip(const FSettlementField& Field, int32 Strip, const FWant& W, const AChunckManager& Manager, FStripView& View)
{
	using namespace TownFields;
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	const FTownStripState& S = W.State;
	TArray<FTransform> Xf[Piece_Count];
	TArray<FLinearColor> Col[Piece_Count];
	auto Ground = [&](const FVector2D& Cm) { return Manager.TerrainGenerator.ComputeHeight((float)(Cm.X / VoxCm), (float)(Cm.Y / VoxCm)) * VoxCm; };
	// Les trous proches de ce lopin.
	TArray<FHole> Near;
	const FVector2D Mid = RowPoint(Field, Strip, (Rows - 1) * 0.5, RowLengthM * 0.5, VoxCm);
	for (const FHole& H : Holes)
	{
		if (FVector2D::Distance(Mid, FVector2D(H.Cm)) < 2500.0 + H.Radius) Near.Add(H);
	}
	auto InHole = [&Near](const FVector& P)
	{
		for (const FHole& H : Near)
		{
			if (FVector::DistSquared(P, H.Cm) < FMath::Square(H.Radius + 15.f)) return true;
		}
		return false;
	};

	if (!W.bNear)
	{
		// De loin : le couvert seul, en morceaux de 4 m. Les rangs deja moissonnes n'y sont plus.
		const bool bCover = (S.Work == ETownFieldWork::Grow && S.Growth > 0.12f) || S.Work == ETownFieldWork::Reap;
		int32 RowsLeft = 0, FirstLeft = 0;
		for (int32 r = 0; r < Rows && bCover; ++r)
		{
			bool bEnd = false;
			if (S.Work == ETownFieldWork::Reap && RowDoneM(S, r, W.Workers, bEnd) > RowLengthM * 0.5) continue;
			if (RowsLeft++ == 0) FirstLeft = r;
		}
		if (RowsLeft > 0)
		{
			constexpr int32 Parts = 10;
			const float H = PlantHeight(S.Crop, S.Growth) * (S.Crop == ETownCrop::Cabbage ? 0.28f : 0.92f);
			const FLinearColor C = CropColor(S.Crop, S.Growth) * 0.9f;
			const double Across = FirstLeft + (RowsLeft - 1) * 0.5;
			const FVector Side(RowPoint(Field, Strip, Across + 1.0, 0.0, VoxCm) - RowPoint(Field, Strip, Across, 0.0, VoxCm), 0.0);
			FVector2D P0 = RowPoint(Field, Strip, Across, 0.0, VoxCm);
			FVector A(P0.X, P0.Y, Ground(P0));
			for (int32 k = 0; k < Parts; ++k)
			{
				const FVector2D P1 = RowPoint(Field, Strip, Across, RowLengthM * (k + 1) / Parts, VoxCm);
				const FVector B(P1.X, P1.Y, Ground(P1));
				if (!InHole((A + B) * 0.5))
				{
					Xf[Piece_Canopy].Add(FTransform(LieAlong(B - A, Side), (A + B) * 0.5, FVector(FVector::Dist(A, B) / 400.0, (double)RowsLeft / Rows, H)));
					Col[Piece_Canopy].Add(C);
				}
				A = B;
			}
		}
	}
	else
	{
		if (View.Ground.Num() == 0)
		{
			View.Ground.SetNumUninitialized(NodeRows * (Segs + 1));
			for (int32 r = 0; r < NodeRows; ++r)
			{
				for (int32 k = 0; k <= Segs; ++k) View.Ground[r * (Segs + 1) + k] = (float)Ground(RowPoint(Field, Strip, r - 0.5, k * SegM, VoxCm));
			}
		}
		// Un point du lopin (rang, metres), au sol de cette grille.
		auto Point = [&](double Row, double AlongM)
		{
			const double R = FMath::Clamp(Row + 0.5, 0.0, NodeRows - 1.0001), K = FMath::Clamp(AlongM / SegM, 0.0, Segs - 0.0001);
			const int32 r = (int32)R, k = (int32)K;
			auto N = [&View](int32 a, int32 b) { return (double)View.Ground[a * (Segs + 1) + b]; };
			const FVector2D P = RowPoint(Field, Strip, Row, AlongM, VoxCm);
			return FVector(P.X, P.Y, FMath::Lerp(FMath::Lerp(N(r, k), N(r, k + 1), K - k), FMath::Lerp(N(r + 1, k), N(r + 1, k + 1), K - k), R - r));
		};

		const uint32 Seed = Hash3(Field.Seed, (uint32)Strip, 0x9A17u);
		auto Plant = [&](EPiece Piece, int32 Row, double AlongM, uint32 Id, float Height, float Wide, const FLinearColor& Color, double JitterM)
		{
			const uint32 H = Hash3(Seed, Id, (uint32)Piece * 131u + (uint32)Row);
			const double JA = (ToFloat01(Hash3(H, 1u, 0u)) - 0.5) * 2.0 * JitterM, JR = (ToFloat01(Hash3(H, 2u, 0u)) - 0.5) * 2.0 * JitterM / RowM;
			const FVector P = Point(Row + JR, AlongM + JA);
			if (Near.Num() > 0 && InHole(P)) return;
			const float Z = Height * (0.86f + 0.28f * ToFloat01(Hash3(H, 3u, 0u))), XY = Wide * (0.9f + 0.2f * ToFloat01(Hash3(H, 4u, 0u)));
			Xf[Piece].Add(FTransform(FRotator(0.f, 360.f * ToFloat01(Hash3(H, 5u, 0u)), 0.f), P, FVector(XY, XY, Z)));
			const float Tone = 0.85f + 0.3f * ToFloat01(Hash3(H, 6u, 0u)), Warm = 0.94f + 0.12f * ToFloat01(Hash3(H, 7u, 0u));
			Col[Piece].Add(FLinearColor(Color.R * Tone * Warm, Color.G * Tone, Color.B * Tone));
		};

		constexpr EPiece CropPieces[(int32)ETownCrop::Count] = { Piece_Wheat, Piece_Beans, Piece_Oats, Piece_Cabbage };
		const EPiece CropPiece = CropPieces[(int32)S.Crop];
		const bool bGrain = IsGrain(S.Crop);
		const double Space = S.Crop == ETownCrop::Cabbage ? 0.62 : (S.Crop == ETownCrop::Beans ? 0.48 : 0.40);
		const FLinearColor Color = CropColor(S.Crop, S.Growth);
		const float Tall = PlantHeight(S.Crop, S.Growth);
		const float Wide = S.Crop == ETownCrop::Cabbage ? Tall : FMath::Lerp(0.45f, 1.15f, FMath::Clamp(Tall * 1.3f, 0.f, 1.f));
		for (int32 r = 0; r < Rows; ++r)
		{
			bool bFromEnd = false;
			const double Done = S.Work == ETownFieldWork::Plough || S.Work == ETownFieldWork::Reap ? RowDoneM(S, r, W.Workers, bFromEnd) : 0.0;
			auto IsDone = [&](double AlongM) { return bFromEnd ? AlongM > RowLengthM - Done : AlongM < Done; };

			// Les sillons : partout, sauf la ou le laboureur n'est pas encore passe, et en jachere.
			for (int32 k = 0; k < Segs && S.Work != ETownFieldWork::Fallow; ++k)
			{
				const double M0 = k * SegM, M1 = (k + 1) * SegM;
				if (S.Work == ETownFieldWork::Plough && !IsDone((M0 + M1) * 0.5)) continue;
				const FVector A = Point(r, M0), B = Point(r, M1), Side = Point(r + 0.5, M0) - Point(r - 0.5, M0);
				const FVector C = (A + B) * 0.5 + FVector(0.0, 0.0, 3.0);   // le terrain, en voxels, a des marches : le sillon les couvre
				if (Near.Num() > 0 && InHole(C)) continue;
				// Terre fraiche : haute et sombre ; elle seche et se tasse pendant la pousse.
				const float Old = S.Work == ETownFieldWork::Plough ? 0.f : (S.Work == ETownFieldWork::Sow ? 0.25f : FMath::Clamp(0.3f + S.Growth, 0.f, 1.f));
				const uint32 H = Hash3(Seed, (uint32)(r * 64 + k), 0x51u);
				FQuat Q = LieAlong(B - A, Side);
				if (H & 1u) Q = Q * FQuat(FVector::UpVector, UE_DOUBLE_PI);   // pas toujours dans le meme sens : moins de repetition
				Xf[Piece_Ridge].Add(FTransform(Q, C, FVector(FVector::Dist(A, B) / 200.0, 1.0, FMath::Lerp(1.15, 0.7, (double)Old) * (0.9 + 0.2 * ToFloat01(Hash3(H, 1u, 0u))))));
				const float T = FMath::Lerp(0.62f, 0.95f, Old) * (0.93f + 0.14f * ToFloat01(Hash3(H, 2u, 0u)));
				Col[Piece_Ridge].Add(FLinearColor(T, T, T));
			}

			const int32 N = FMath::FloorToInt(RowLengthM / Space);
			for (int32 k = 0; k < N; ++k)
			{
				const double M = (k + 0.5) * Space;
				switch (S.Work)
				{
				case ETownFieldWork::Grow:
					if (S.Growth > 0.06f) Plant(CropPiece, r, M, (uint32)k, Tall, Wide, Color, 0.07);
					break;
				case ETownFieldWork::Reap:
					if (!IsDone(M)) Plant(CropPiece, r, M, (uint32)k, Tall, Wide, Color, 0.07);
					else if (bGrain) Plant(Piece_Stubble, r, M, (uint32)k, 1.f, 1.f, StrawColor, 0.08);
					break;
				case ETownFieldWork::Plough:
					// Ce qui reste de la recolte d'avant, tant que la houe n'est pas passee.
					if (IsDone(M)) break;
					if (IsGrain(S.LastCrop)) Plant(Piece_Stubble, r, M, (uint32)k, 1.f, 1.f, StrawColor * 0.85f, 0.08);
					else if (Hash3(Seed, (uint32)(k * 16 + r), 3u) % 5u == 0u) Plant(Piece_Weeds, r, M, (uint32)k, 0.7f, 0.8f, WeedColor, 0.2);
					break;
				case ETownFieldWork::Fallow:
					if (Hash3(Seed, (uint32)(k * 16 + r), 4u) % 3u == 0u) Plant(Piece_Weeds, r, M, (uint32)k, 1.f, 1.2f, WeedColor, 0.25);
					break;
				default: break;
				}
			}
			// Les gerbes, dressees sur ce qui est coupe : un rang sur trois, tous les 5 m.
			if (S.Work == ETownFieldWork::Reap && bGrain && r % 3 == 1)
			{
				for (double M = 2.5; M < RowLengthM; M += 5.0)
				{
					if (IsDone(M) && IsDone(M + (bFromEnd ? -1.5 : 1.5))) Plant(Piece_Sheaf, r, M, (uint32)(M * 10.0), 1.f, 1.f, StrawColor, 0.3);
				}
			}
		}
	}
	for (int32 p = 0; p < Piece_Count; ++p) SetPiece(View, (EPiece)p, Xf[p], Col[p]);
}

void ATownFieldsActor::UpdateFields(const FTownPopulation& Pop, const AChunckManager& Manager, double GameSeconds, const TArray<FVector>& ViewersCm)
{
	if (CVarTownFields.GetValueOnGameThread() == 0 || ViewersCm.Num() == 0 || Pop.Fields.Num() == 0)
	{
		HideAll();
		return;
	}
	if (!EnsureMeshes()) return;
	const double T0 = FPlatformTime::Seconds();
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	if (T0 >= NextScanReal)
	{
		NextScanReal = T0 + 0.3;
		Todo.Reset();
		const double NearCm = 100.0 * CVarTownFieldsNear.GetValueOnGameThread(), FarCm = 100.0 * CVarTownFieldsRadius.GetValueOnGameThread();
		TSet<int64> Keep;
		for (int32 f = 0; f < Pop.Fields.Num(); ++f)
		{
			const FSettlementField& F = Pop.Fields[f];
			const FBox Box(FVector(F.WorldMin.X, F.WorldMin.Y, F.MinZ) * VoxCm, FVector(F.WorldMax.X, F.WorldMax.Y, F.MaxZ) * VoxCm);
			double FieldDist = TNumericLimits<double>::Max();
			for (const FVector& V : ViewersCm) FieldDist = FMath::Min(FieldDist, FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(V)));
			if (FieldDist > FarCm * 1.05) continue;
			for (int32 s = 0; s < F.NumStrips(); ++s)
			{
				const int64 Id = ((int64)f << 32) | (int64)s;
				const FStripView* Old = Views.Find(Id);
				// Distance au segment qui suit le milieu du lopin.
				const FVector2D A = TownFields::RowPoint(F, s, 4.0, 0.0, VoxCm), B = TownFields::RowPoint(F, s, 4.0, TownFields::RowLengthM, VoxCm);
				double D = TNumericLimits<double>::Max();
				for (const FVector& V : ViewersCm)
				{
					const double Z = FMath::Clamp(V.Z, F.MinZ * VoxCm, F.MaxZ * VoxCm);
					D = FMath::Min(D, FMath::PointDistToSegment(V, FVector(A.X, A.Y, Z), FVector(B.X, B.Y, Z)));
				}
				if (D > FarCm * (Old ? 1.05 : 1.0)) continue;
				FWant W;
				W.Id = Id;
				W.Dist = (float)D;
				W.bNear = D < NearCm * (Old && Old->bNear ? 1.15 : 1.0);
				W.Workers = Pop.WorkersOn(f, s);
				W.State = TownFields::StateOf(F, s, W.Workers, GameSeconds);
				// L'etat a dessiner, en paliers : un metre de sillon de pres ; de loin, un rang.
				const bool bRows = W.State.Work == ETownFieldWork::Plough || W.State.Work == ETownFieldWork::Reap;
				const double TotalM = TownFields::Rows * TownFields::RowLengthM / FMath::Clamp(W.Workers, 1, TownFields::Rows);
				const int32 Step = bRows ? FMath::FloorToInt(W.State.Progress * (W.bNear ? TotalM : TownFields::Rows * 2.0)) : FMath::FloorToInt(W.State.Growth * 24.f);
				W.Key = (Step << 8) | ((int32)W.State.Crop << 5) | ((int32)W.State.Work << 2) | (W.bNear ? 2 : 0);
				Keep.Add(Id);
				if (!Old || Old->Key != W.Key) Todo.Add(W);
			}
		}
		for (auto It = Views.CreateIterator(); It; ++It)
		{
			if (Keep.Contains(It.Key())) continue;
			ReleaseStrip(It.Value());
			It.RemoveCurrent();
		}
		Todo.Sort([](const FWant& A, const FWant& B) { return A.Dist > B.Dist; });   // le plus proche a la fin
	}
	const double Budget = FMath::Max(CVarTownFieldsBudgetMs.GetValueOnGameThread(), 0.f) / 1000.0;
	while (Todo.Num() > 0)
	{
		const FWant W = Todo.Pop();
		const double B0 = FPlatformTime::Seconds();
		FStripView& View = Views.FindOrAdd(W.Id);
		BuildStrip(Pop.Fields[(int32)(W.Id >> 32)], (int32)(W.Id & 0xffffffff), W, Manager, View);
		View.Key = W.Key;
		View.bNear = W.bNear;
		const double Ms = (FPlatformTime::Seconds() - B0) * 1000.0;
		BuildMsMax = FMath::Max(BuildMsMax, Ms);
		BuildMsTotal += Ms;
		++Builds;
		if (FPlatformTime::Seconds() - T0 >= Budget) break;
	}
}

void ATownFieldsActor::NoteDig(const FTownPopulation& Pop, const FVector& Cm, float RadiusCm)
{
	if (Holes.Num() >= MaxHoles) Holes.RemoveAt(0, MaxHoles / 4);
	Holes.Add({ Cm, RadiusCm });
	for (TPair<int64, FStripView>& V : Views)
	{
		const int32 f = (int32)(V.Key >> 32);
		if (!Pop.Fields.IsValidIndex(f)) continue;
		const FSettlementField& F = Pop.Fields[f];
		const double VoxCm = 100.0 / FMath::Max(F.VoxPerM, 1);
		if (Cm.X + RadiusCm < F.WorldMin.X * VoxCm || Cm.X - RadiusCm > F.WorldMax.X * VoxCm
			|| Cm.Y + RadiusCm < F.WorldMin.Y * VoxCm || Cm.Y - RadiusCm > F.WorldMax.Y * VoxCm) continue;
		V.Value.Key = -1;   // a refaire
	}
}

void ATownFieldsActor::ForgetPopulation()
{
	HideAll();
	NextScanReal = 0.0;
}

void ATownFieldsActor::HideAll()
{
	for (TPair<int64, FStripView>& V : Views) ReleaseStrip(V.Value);
	Views.Reset();
	Todo.Reset();
	NextScanReal = 0.0;
}

FString ATownFieldsActor::DescribeStats() const
{
	int32 NearStrips = 0, Instances = 0, Comps = 0;
	for (const TPair<int64, FStripView>& V : Views) NearStrips += V.Value.bNear ? 1 : 0;
	for (const TObjectPtr<UInstancedStaticMeshComponent>& C : Pool)
	{
		if (!C || C->GetInstanceCount() == 0) continue;
		Instances += C->GetInstanceCount();
		++Comps;
	}
	return FString::Printf(TEXT("%d lopins montres dont %d de pres, %d pieces dans %d composants, %d trous | refaits %d, %.2f ms en moyenne, pire %.2f ms, en attente %d"),
		Views.Num(), NearStrips, Instances, Comps, Holes.Num(), Builds, Builds > 0 ? BuildMsTotal / Builds : 0.0, BuildMsMax, Todo.Num());
}
