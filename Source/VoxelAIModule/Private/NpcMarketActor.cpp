#include "NpcMarketActor.h"
#include "ChunckManager.h"
#include "NpcFieldViewActor.h"
#include "NpcInside.h"
#include "NpcLandSubsystem.h"
#include "VoxelAIModule.h"
#include "Clock/WorldClockSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "Settlement/FSettlementPlan.h"
#include "Sim/SimJourney.h"
#include "Sim/SimPlayerShop.h"
#include "Sim/SimWorld.h"

namespace
{
	// Noms prefixes "Nmk" : uniques dans le build unity.
	constexpr int32 NmkForms = 4;
	constexpr double NmkFarCm = 15000.0;                     // au-dela, on ne dessine plus
	// La table a remplacer par de vrais modeles : une couleur par usage.
	const FLinearColor NmkColors[] = {
		FLinearColor(0.055f, 0.026f, 0.010f),   // 0 bois
		FLinearColor(0.42f, 0.33f, 0.18f),      // 1 sac
		FLinearColor(0.07f, 0.075f, 0.085f),    // 2 fer
		FLinearColor(0.30f, 0.06f, 0.05f),      // 3 toile rouge
		FLinearColor(0.35f, 0.12f, 0.05f),      // 4 terre cuite
		FLinearColor(0.50f, 0.30f, 0.10f),      // 5 pain
		FLinearColor(0.80f, 0.60f, 0.45f),      // 6 peau
		FLinearColor(0.10f, 0.14f, 0.22f),      // 7 habit
		FLinearColor(0.12f, 0.06f, 0.03f),      // 8 cheval
		FLinearColor(0.55f, 0.42f, 0.05f) };    // 9 enseigne
	constexpr int32 NmkNumColors = UE_ARRAY_COUNT(NmkColors);

	double NmkGround(const AChunckManager& M, double X, double Y)
	{
		const double Vox = FMath::Max((double)M.VoxelSize, 1.0);
		const double Z = M.TerrainGenerator.ComputeHeight((float)(X / Vox), (float)(Y / Vox)) * Vox;
		float Real = 0.f;                                        // un trou creuse la : la table descend dedans
		return M.FindVoxelGroundZ(FVector(X, Y, Z + 50.0), 0, 60, Real) ? (double)Real : Z;
	}
}

ANpcMarketActor::ANpcMarketActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = false;
	SetNetCullDistanceSquared(FMath::Square(60000.f));       // six cents metres
	SetNetUpdateFrequency(1.f);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void ANpcMarketActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANpcMarketActor, Stalls);
	DOREPLIFETIME(ANpcMarketActor, Signs);
	DOREPLIFETIME(ANpcMarketActor, Carts);
}

uint32 ANpcMarketActor::StallNear(const FVector& Cm, double MaxCm) const
{
	uint32 Best = 0;
	double Nearest = MaxCm;
	for (const FNpcStallRep& S : Stalls)
	{
		const double D = FVector2D::Distance(FVector2D(S.Cm.X, S.Cm.Y), FVector2D(Cm));
		if (D <= Nearest && FMath::Abs(S.Cm.Z - Cm.Z) < 400.0) { Nearest = D; Best = S.Place; }
	}
	return Best;
}

// =====================================================================
//  Serveur
// =====================================================================
void ANpcMarketActor::Refresh(UNpcLandSubsystem& Land)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_MarketRefresh);
	const FSimWorld& V = *Land.GetVillage();
	const AChunckManager* M = Land.GetManager();
	const FSimLocation* Hall = FindLocation(V, V.Eco.Hall);
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
	if (!M || !Hall || !M->SettlementPlan.IsValid() || !Inside || !Fields) { return; }
	const FSettlementPlan& Plan = *M->SettlementPlan;
	const double Vox = FMath::Max((double)M->VoxelSize, 1.0);
	const FVector2D Center(Hall->PositionMeters.X * 100.0 + 50.0, Hall->PositionMeters.Y * 100.0 + 50.0);
	SetActorLocation(FVector(Center, NmkGround(*M, Center.X, Center.Y)));

	const int32 Today = (int32)(V.Now / SimTime::Day);
	if (Today != SlotDay) { SlotDay = Today; SlotOf.Reset(); }
	TArray<const FBuildingDesc*> Around;                     // seize mille batiments dans une capitale : on ne relit que les voisins
	auto OnBuilding = [&](const FVector2D& P)
	{
		if (Around.Num() == 0) { for (const FBuildingDesc& B : Plan.Buildings) { if (B.SettlementId == Fields->GetSiteId() && FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, Center) < 8000.0) { Around.Add(&B); } } }
		for (const FBuildingDesc* Near : Around)
		{
			const FBuildingDesc& B = *Near;
			if (FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, P) < 0.5 * FMath::Max(B.SizeXY.X, B.SizeXY.Y) * Vox + 170.0) { return true; }
		}
		return false;
	};

	TArray<FSimStallView> Views;
	TradeView::CollectStalls(V, Views);
	TArray<FNpcStallRep> Now;
	for (const FSimStallView& S : Views)
	{
		FNpcStallRep R;
		R.Place = S.Place;
		for (const FSimPile& P : S.Piles) { FNpcPileRep& X = R.Piles.AddDefaulted_GetRef(); X.Shape = P.Shape; X.Good = P.Good; X.Objects = P.Objects; X.Each = P.Each; }
		// Dehors, en rangs autour de la halle. Une place deja prise, ou sur une maison : la suivante.
		const FIntVector* Slot = SlotOf.Find(S.Place);
		for (int32 Ring = 0; !Slot && Ring < 6; ++Ring)
		{
			const double Radius = 1100.0 + 420.0 * Ring;
			const int32 Turns = FMath::FloorToInt32(2.0 * UE_DOUBLE_PI * Radius / 380.0);
			for (int32 k = 0; k < Turns && !Slot; ++k)
			{
				const double Turn = 2.0 * UE_DOUBLE_PI * k / Turns;
				const FVector2D P = Center + FVector2D(FMath::Cos(Turn), FMath::Sin(Turn)) * Radius;
				const FIntVector At(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), 0);
				bool bTaken = OnBuilding(P);
				for (const TPair<uint32, FIntVector>& T : SlotOf) { bTaken = bTaken || (T.Value.X == At.X && T.Value.Y == At.Y); }
				if (!bTaken) { Slot = &SlotOf.Add(S.Place, FIntVector(At.X, At.Y, FMath::RoundToInt(NmkGround(*M, P.X, P.Y)))); }
			}
		}
		if (!Slot) { continue; }                                 // plus de place : il vend dans la halle, sans etal
		R.Cm = *Slot;
		R.Yaw = (int16)FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Slot->Y - Center.Y, Slot->X - Center.X)));   // la table regarde dehors
		R.Seller = S.Sex == (uint8)ENpcSex::Female ? 1 : 2;
		Now.Add(MoveTemp(R));
	}

	TArray<FNpcSignRep> NewSigns;
	auto Sign = [&](FLocationId Place, uint8 Kind)
	{
		const int32 At = Plan.FindBuildingIndex(Inside->BuildingOf(Place));
		if (At == INDEX_NONE) { return; }
		const FBuildingDesc& B = Plan.Buildings[At];
		static const FVector2D Ways[4] = { FVector2D(-1, 0), FVector2D(1, 0), FVector2D(0, -1), FVector2D(0, 1) };
		const double Turn = B.Yaw * 360.0 / 4096.0;
		const FVector2D Way = Ways[B.Facing & 3].GetRotated(Turn), Side(-Way.Y, Way.X);
		const double Half = 0.5 * (B.Facing < 2 ? B.SizeXY.X : B.SizeXY.Y) * Vox;
		const FVector2D P = FVector2D(BuildingCenterXY(B)) * Vox + Way * (Half + 60.0) + Side * 160.0;   // a cote de la porte, pas devant
		FNpcSignRep& S = NewSigns.AddDefaulted_GetRef();
		S.Cm = FIntVector(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y), FMath::RoundToInt(NmkGround(*M, P.X, P.Y)));
		S.Yaw = (int16)FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
		S.Kind = Kind;
	};
	TSet<uint32> Open;
	for (const FNpcRecord& R : V.Population)
	{
		if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Work && R.State.Activity.Arrive <= V.Now && R.State.Activity.Location != V.Eco.Hall) { Open.Add(R.State.Activity.Location.Value); }
	}
	TArray<uint32> Sorted = Open.Array();
	Sorted.Sort();
	for (const uint32 P : Sorted) { FLocationId Id; Id.Value = P; Sign(Id, FindPlayerShop(V, Id) ? 1 : 0); }
	if (TradeView::CountWaitingForWork(V) > 0) { Sign(V.Eco.Hall, 2); }

	TArray<FSimCartView> Road;
	TradeView::CollectCarts(V, 1500, Road);
	TArray<FNpcCartRep> NewCarts;
	for (const FSimCartView& C : Road)
	{
		const FSimTown* T = V.Towns.FindByPredicate([&C](const FSimTown& X) { return X.Id == C.Town; });
		if (!T) { continue; }
		FNpcCartRep& R = NewCarts.AddDefaulted_GetRef();
		R.Npc = C.Npc;
		R.Depart = C.Depart;
		R.Arrive = C.Arrive;
		R.RoadM = C.RoadM;
		R.Sacks = C.Sacks;
		R.Guards = C.Guards;
		R.Flags = (uint8)((C.bBack ? 1 : 0) | (C.bHorse ? 2 : 0));
		for (int32 m = 0; m <= FMath::Min(1600, T->RoadM); m += 100) { R.Road.Add(PointOnRoad(T->Road, m)); }
	}

	auto SameStalls = [](const TArray<FNpcStallRep>& A, const TArray<FNpcStallRep>& B)
	{
		if (A.Num() != B.Num()) { return false; }
		for (int32 i = 0; i < A.Num(); ++i) { if (!FNpcStallRep::StaticStruct()->CompareScriptStruct(&A[i], &B[i], 0)) { return false; } }
		return true;
	};
	bool bSame = SameStalls(Stalls, Now) && Signs.Num() == NewSigns.Num();
	for (int32 i = 0; bSame && i < Signs.Num(); ++i) { bSame = Signs[i].Cm == NewSigns[i].Cm && Signs[i].Kind == NewSigns[i].Kind; }
	Carts = MoveTemp(NewCarts);
	if (bSame) { return; }
	Stalls = MoveTemp(Now);
	Signs = MoveTemp(NewSigns);
	bDirty = true;
	ForceNetUpdate();
}

// =====================================================================
//  A l'ecran
// =====================================================================
void ANpcMarketActor::Build()
{
	if (bBuilt) { return; }
	bBuilt = true;
	static const TCHAR* Paths[NmkForms] = { TEXT("/Engine/BasicShapes/Cube.Cube"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), TEXT("/Engine/BasicShapes/Cone.Cone") };
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInterface* Tints[NmkNumColors] = {};
	for (int32 c = 0; Base && c < NmkNumColors; ++c)
	{
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Base, this);
		Mid->SetVectorParameterValue(TEXT("Color"), NmkColors[c]);
		Tints[c] = Mid;
	}
	FixedXf.SetNum(NmkForms * NmkNumColors);
	MovingXf.SetNum(NmkForms * NmkNumColors);
	for (int32 Set = 0; Set < 2; ++Set)
	{
		TArray<TObjectPtr<UInstancedStaticMeshComponent>>& Into = Set == 0 ? Fixed : Moving;
		for (int32 f = 0; f < NmkForms; ++f)
		{
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Paths[f]);
			for (int32 c = 0; c < NmkNumColors; ++c)
			{
				UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
				C->SetMobility(EComponentMobility::Movable);
				C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
				C->SetGenerateOverlapEvents(false);
				C->SetCanEverAffectNavigation(false);
				C->SetStaticMesh(Mesh);
				if (Tints[c]) { C->SetMaterial(0, Tints[c]); }
				C->SetCullDistances((int32)(NmkFarCm * 0.8), (int32)NmkFarCm);
				C->SetUsingAbsoluteLocation(true);
				C->SetupAttachment(RootComponent);
				C->RegisterComponent();
				Into.Add(C);
			}
		}
	}
}

void ANpcMarketActor::Put(TArray<TArray<FTransform>>& Into, EForm Form, int32 Color, const FTransform& Base, const FVector& At, const FVector& SizeCm, const FRotator& Turn)
{
	Into[(int32)Form * NmkNumColors + Color].Add(FTransform(Turn, At, SizeCm / 100.0) * Base);   // les formes du moteur font un metre
}

void ANpcMarketActor::Figure(TArray<TArray<FTransform>>& Into, const FTransform& Base, const FVector& At, bool bWoman)
{
	Put(Into, bWoman ? EForm::Cone : EForm::Tube, 7, Base, At + FVector(0, 0, 70), FVector(bWoman ? 60 : 42, bWoman ? 60 : 42, 140));
	Put(Into, EForm::Ball, 6, Base, At + FVector(0, 0, 152), FVector(26, 26, 28));
}

// Un tas : ses objets cote a cote, puis au-dessus.
void ANpcMarketActor::Pile(const FTransform& Base, const FNpcPileRep& P, int32& Slot)
{
	const double Grow = P.Each >= 100 ? 1.35 : P.Each >= 20 ? 1.2 : P.Each >= 5 ? 1.08 : 1.0;   // un gros sac vaut cent petits
	for (int32 k = 0; k < P.Objects && Slot < TradeView::MaxObjects; ++k, ++Slot)
	{
		const FVector At(-24.0 + 48.0 * (Slot / 6), -100.0 + 40.0 * (Slot % 6), 85.0);
		auto Up = [&](double Height) { return At + FVector(0, 0, Height * 0.5 * Grow); };
		switch ((EPileShape)FMath::Min<uint8>(P.Shape, (uint8)EPileShape::Count - 1))
		{
		case EPileShape::Crate:  Put(FixedXf, EForm::Box, 2, Base, Up(18), FVector(28, 30, 18) * Grow); break;
		case EPileShape::Log:    Put(FixedXf, EForm::Tube, 0, Base, Up(16), FVector(16, 16, 44) * Grow, FRotator(90, 0, 0)); break;
		case EPileShape::Tool:
			Put(FixedXf, EForm::Tube, 0, Base, Up(5), FVector(4, 4, 42) * Grow, FRotator(90, 0, 0));
			Put(FixedXf, EForm::Box, 2, Base, Up(6) + FVector(18, 0, 0), FVector(8, 22, 3) * Grow);
			break;
		case EPileShape::Cloth:  Put(FixedXf, EForm::Box, 3, Base, Up(12), FVector(34, 28, 12) * Grow); break;
		case EPileShape::Pot:    Put(FixedXf, EForm::Ball, 4, Base, Up(24), FVector(24, 24, 24) * Grow); break;
		case EPileShape::Loaf:   Put(FixedXf, EForm::Ball, 5, Base, Up(13), FVector(28, 20, 13) * Grow); break;
		case EPileShape::Barrel: Put(FixedXf, EForm::Tube, 0, Base, Up(34), FVector(26, 26, 34) * Grow); break;
		default:                 Put(FixedXf, EForm::Ball, 1, Base, Up(30), FVector(28, 26, 32) * Grow); break;
		}
	}
}

void ANpcMarketActor::DrawFixed()
{
	for (TArray<FTransform>& X : FixedXf) { X.Reset(); }
	for (const FNpcStallRep& S : Stalls)
	{
		const FTransform Base(FRotator(0.0, S.Yaw, 0.0), FVector(S.Cm));
		Put(FixedXf, EForm::Box, 0, Base, FVector(0, 0, 80), FVector(100, 250, 8));
		for (int32 k = 0; k < 4; ++k) { Put(FixedXf, EForm::Box, 0, Base, FVector(k & 1 ? 42 : -42, k & 2 ? 116 : -116, 38), FVector(8, 8, 76)); }
		for (int32 k = 0; k < 2; ++k) { Put(FixedXf, EForm::Box, 0, Base, FVector(-48, k ? 120 : -120, 115), FVector(6, 6, 230)); }
		Put(FixedXf, EForm::Box, 3, Base, FVector(5, 0, 226), FVector(150, 270, 3), FRotator(-12, 0, 0));   // l'auvent
		int32 Slot = 0;
		for (const FNpcPileRep& P : S.Piles) { Pile(Base, P, Slot); }
		if (S.Seller > 0) { Figure(FixedXf, Base, FVector(-85, 0, 0), S.Seller == 1); }
	}
	for (const FNpcSignRep& S : Signs)
	{
		const FTransform Base(FRotator(0.0, S.Yaw, 0.0), FVector(S.Cm));
		Put(FixedXf, EForm::Tube, 0, Base, FVector(0, 0, 130), FVector(9, 9, 260));
		Put(FixedXf, EForm::Box, 0, Base, FVector(0, 30, 250), FVector(7, 70, 7));
		Put(FixedXf, EForm::Box, S.Kind == 0 ? 9 : S.Kind == 1 ? 3 : 7, Base, FVector(0, 38, 218), FVector(4, 48, 48));
	}
	for (int32 i = 0; i < Fixed.Num(); ++i)
	{
		Fixed[i]->ClearInstances();
		if (FixedXf[i].Num() > 0) { Fixed[i]->AddInstances(FixedXf[i], false, true); }
	}
}

bool ANpcMarketActor::CartAt(const FNpcCartRep& C, double Now, FVector& OutCm, FVector2D& OutWay) const
{
	if (C.Road.Num() < 2 || Now < C.Depart) { return false; }
	FSimCartView V;
	V.Depart = C.Depart; V.Arrive = C.Arrive; V.RoadM = C.RoadM; V.bBack = (C.Flags & 1) != 0;
	// JourneyMeters compte en metres et en secondes entieres : on glisse entre deux minutes.
	const int64 Minute = (int64)Now / 60 * 60;
	const double Meters = FMath::Lerp((double)TradeView::CartMeters(V, Minute), (double)TradeView::CartMeters(V, Minute + 60), (Now - Minute) / 60.0);
	if (Meters < 0.0 || Meters >= (C.Road.Num() - 1) * 100.0) { return false; }
	const int32 k = FMath::Clamp((int32)(Meters / 100.0), 0, C.Road.Num() - 2);
	const FVector2D From(C.Road[k].X * 100.0, C.Road[k].Y * 100.0), To(C.Road[k + 1].X * 100.0, C.Road[k + 1].Y * 100.0);
	const FVector2D At = FMath::Lerp(From, To, Meters / 100.0 - k);
	OutWay = (V.bBack ? From - To : To - From).GetSafeNormal();
	OutCm = FVector(At, 0.0);
	return true;
}

bool ANpcMarketActor::FirstCart(FVector& OutCm, FVector2D& OutWay) const
{
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	const UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const AChunckManager* M = Land ? Land->GetManager() : nullptr;
	if (!Clock || !M) { return false; }
	for (const FNpcCartRep& C : Carts)
	{
		if (CartAt(C, Clock->GetGameSeconds(), OutCm, OutWay)) { OutCm.Z = NmkGround(*M, OutCm.X, OutCm.Y); return true; }
	}
	return false;
}

void ANpcMarketActor::DrawCarts()
{
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	for (TArray<FTransform>& X : MovingXf) { X.Reset(); }
	const AChunckManager* M = nullptr;
	if (const UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld())) { M = Land->GetManager(); }
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	for (const FNpcCartRep& C : Carts)
	{
		FVector At;
		FVector2D Way;
		if (!Clock || !M || !Pawn || !CartAt(C, Clock->GetGameSeconds(), At, Way)) { continue; }
		if (FVector2D::Distance(FVector2D(At), FVector2D(Pawn->GetActorLocation())) > NmkFarCm) { continue; }
		const FTransform Base(FRotator(0.0, FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)), 0.0), FVector(At.X, At.Y, NmkGround(*M, At.X, At.Y)));
		if (C.Flags & 2)
		{
			Put(MovingXf, EForm::Box, 0, Base, FVector(0, 0, 80), FVector(220, 120, 10));
			for (int32 s = -1; s <= 1; s += 2)
			{
				Put(MovingXf, EForm::Box, 0, Base, FVector(0, 58 * s, 105), FVector(220, 5, 40));
				Put(MovingXf, EForm::Box, 0, Base, FVector(170, 35 * s, 85), FVector(170, 6, 6));
				Put(MovingXf, EForm::Tube, 0, Base, FVector(-20, 72 * s, 55), FVector(110, 110, 9), FRotator(0, 0, 90));
			}
			Put(MovingXf, EForm::Ball, 8, Base, FVector(215, 0, 125), FVector(170, 62, 72));      // le cheval
			Put(MovingXf, EForm::Tube, 8, Base, FVector(300, 0, 165), FVector(30, 30, 80), FRotator(-40, 0, 0));
			Put(MovingXf, EForm::Ball, 8, Base, FVector(335, 0, 195), FVector(62, 26, 30), FRotator(-25, 0, 0));
			for (int32 l = 0; l < 4; ++l) { Put(MovingXf, EForm::Tube, 8, Base, FVector(l & 1 ? 270 : 160, l & 2 ? 20 : -20, 48), FVector(13, 13, 96)); }
			for (int32 s = 0; s < FMath::Min<int32>(C.Sacks, 8); ++s) { Put(MovingXf, EForm::Ball, 1, Base, FVector(-75 + 50 * (s / 2), s & 1 ? 26 : -26, 108), FVector(58, 48, 50)); }
			Figure(MovingXf, Base, FVector(120, -95, 0), false);                                  // il marche a cote de sa bete
		}
		else
		{
			Figure(MovingXf, Base, FVector::ZeroVector, false);
			if (C.Sacks > 0) { Put(MovingXf, EForm::Ball, 1, Base, FVector(-30, 0, 118), FVector(42, 50, 56)); }
		}
		for (int32 g = 0; g < FMath::Min<int32>(C.Guards, 2); ++g) { Figure(MovingXf, Base, FVector(-190, g ? 60 : -60, 0), false); }
	}
	for (int32 i = 0; i < Moving.Num(); ++i)
	{
		if (MovingXf[i].Num() == Moving[i]->GetInstanceCount())
		{
			if (MovingXf[i].Num() > 0) { Moving[i]->BatchUpdateInstancesTransforms(0, MovingXf[i], true, true, true); }
			continue;
		}
		Moving[i]->ClearInstances();
		if (MovingXf[i].Num() > 0) { Moving[i]->AddInstances(MovingXf[i], false, true); }
	}
}

void ANpcMarketActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetWorld()->GetNetMode() == NM_DedicatedServer) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_MarketDraw);
	const double T0 = FPlatformTime::Seconds();
	Build();
	if (bDirty) { bDirty = false; DrawFixed(); }
	DrawCarts();
	DrawMs = (FPlatformTime::Seconds() - T0) * 1000.0;
	WorstMs = FMath::Max(WorstMs, DrawMs);
}

FString ANpcMarketActor::Describe() const
{
	int32 Objects = 0, Instances = 0;
	for (const FNpcStallRep& S : Stalls) { for (const FNpcPileRep& P : S.Piles) { Objects += P.Objects; } }
	for (const UInstancedStaticMeshComponent* C : Fixed) { Instances += C->GetInstanceCount(); }
	for (const UInstancedStaticMeshComponent* C : Moving) { Instances += C->GetInstanceCount(); }
	return FString::Printf(TEXT("%d etals, %d objets, %d enseignes, %d charrettes pres du village ; %d instances, %.3f ms cette image, %.2f ms au pire"), Stalls.Num(), Objects, Signs.Num(), Carts.Num(), Instances, DrawMs, WorstMs);
}
