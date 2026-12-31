#include "TownLife/TownResidentActor.h"

#include "TownLife/TownAnimInstance.h"
#include "TownLife/TownCharacterSet.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// Cadence de marche gardee dans des bornes credibles (un enfant qui joue tourne tres lentement).
	constexpr float MinWalkRate = 0.35f;
	constexpr float MaxWalkRate = 1.8f;
	constexpr float MovingSpeedCmS = 5.f;
	constexpr float MinRunRate = 0.6f;
	// Il se met a courir a 1,15 fois la vitesse naturelle de sa marche, et n'y revient que sous 1 fois (pas d'hesitation).
	constexpr float StartRunFactor = 1.15f;
	constexpr float StopRunFactor = 1.0f;

	// Gestes : a quelle allure la pose montree rejoint la pose voulue (par seconde).
	constexpr float BodyFollow = 7.f;
	constexpr float HandFollow = 14.f;      // les mains : plus vif, sinon un coup de houe devient mou
	constexpr float AlphaFollow = 8.f;
	constexpr float HeadMaxYaw = 65.f;
	constexpr float HeadGiveUpYaw = 105.f;  // derriere lui : il ne se devisse pas la tete
	constexpr float HeadMaxPitch = 28.f;
}

ATownResidentActor::ATownResidentActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Corps"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	// Economies d'animation : rien hors champ, et moins souvent quand le personnage est petit a l'ecran.
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetAnimInstanceClass(UTownAnimInstance::StaticClass());

	auto MakeProp = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Body);
		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetVisibility(false);
		return C;
	};
	PropShaft = MakeProp(TEXT("OutilManche"));
	PropTip = MakeProp(TEXT("OutilFer"));
}

UTownAnimInstance* ATownResidentActor::GetAnim() const
{
	return Cast<UTownAnimInstance>(Body->GetAnimInstance());
}

void ATownResidentActor::SetLook(const FTownBodyLook& Look, float InMeshYaw, const FTownPropLook& Props)
{
	Body->SetSkeletalMesh(Look.Mesh);
	bHasRun = Look.Run != nullptr;
	WalkAnimSpeed = FMath::Max(Look.WalkAnimSpeed, 1.f);
	RunAnimSpeed = FMath::Max(Look.RunAnimSpeed, 1.f);
	MeshYaw = InMeshYaw;
	PropLook = Props;
	if (UTownAnimInstance* Anim = GetAnim()) Anim->SetClips(Look.Idle, Look.Walk, Look.Run, MeshYaw);
	if (Look.Mesh)
	{
		const FBoxSphereBounds Bounds = Look.Mesh->GetBounds();
		MeshHeight = FMath::Max((float)(Bounds.Origin.Z + Bounds.BoxExtent.Z), 1.f);
	}
}

void ATownResidentActor::Assign(int32 InResident, uint32 InSeed, float HeightCm, UMaterialInstanceDynamic* Cloth, FName ClothSlot)
{
	ResidentIndex = InResident;
	Seed = InSeed;
	Scale = HeightCm / MeshHeight;
	Gait = EGait::Idle;
	bFresh = true;
	// Chacun commence ses animations ailleurs : la foule ne bouge pas a l'unisson.
	if (UTownAnimInstance* Anim = GetAnim()) Anim->Restart((float)(Seed % 1000u) / 1000.f);
	const int32 Slot = Body->GetMaterialIndex(ClothSlot);
	if (Slot != INDEX_NONE) Body->SetMaterial(Slot, Cloth);   // Cloth nul : retour au materiau du maillage
	Body->SetComponentTickEnabled(true);
	SetActorHiddenInGame(false);
}

void ATownResidentActor::Release()
{
	ResidentIndex = INDEX_NONE;
	SetEmblem(FString(), nullptr, nullptr);
	SetActorHiddenInGame(true);
	Body->SetComponentTickEnabled(false);
}

void ATownResidentActor::Place(const FVector& Feet, float Yaw, float SpeedCmS, const FTownAct& Act, double RealSeconds, float Dt)
{
	// Couche : le corps bascule sur le dos, la tete a l'oppose de Yaw.
	const FQuat Turn = Act.bLie ? FRotator(90.f, Yaw, 0.f).Quaternion() * FRotator(0.f, MeshYaw, 0.f).Quaternion() : FRotator(0.f, Yaw + MeshYaw, 0.f).Quaternion();
	SetActorTransform(FTransform(Turn, Feet, FVector(Scale)), false, nullptr, ETeleportType::TeleportPhysics);

	// Un petit personnage fait de plus petits pas : pour lui, la meme vitesse est deja une course.
	const float Size = FMath::Max(Scale, 0.1f);
	const float Natural = WalkAnimSpeed * Size;
	EGait Want = EGait::Idle;
	if (SpeedCmS > MovingSpeedCmS)
	{
		Want = (bHasRun && SpeedCmS > Natural * (Gait == EGait::Run ? StopRunFactor : StartRunFactor)) ? EGait::Run : EGait::Walk;
	}
	Gait = Want;
	float Rate = 1.f;
	if (Gait == EGait::Walk) Rate = FMath::Clamp(SpeedCmS / Natural, MinWalkRate, MaxWalkRate);
	else if (Gait == EGait::Run) Rate = FMath::Clamp(SpeedCmS / (RunAnimSpeed * Size), MinRunRate, MaxWalkRate);

	FTownGesturePose Target = TownGesture::Sample(Act.Gesture, RealSeconds, Seed, Act.bMug);
	if (Act.bSit)
	{
		Target.Sit = 1.f;
		for (int32 s = 0; s < 2; ++s) Target.Hand[s].Z -= 38.0;   // les gestes sont decrits debout
	}
	if (Act.bLook)
	{
		const FVector To = Act.LookAt - (Feet + FVector(0.0, 0.0, 0.9 * MeshHeight * Scale));
		const float Side = FMath::FindDeltaAngleDegrees(Yaw, (float)FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)));
		if (FMath::Abs(Side) < HeadGiveUpYaw)
		{
			const float Rise = (float)FMath::RadiansToDegrees(FMath::Atan2(To.Z, FMath::Max(To.Size2D(), 1.0)));
			Target.HeadYaw = FMath::Clamp(Side - Target.Twist, -HeadMaxYaw, HeadMaxYaw);
			// Penche, il releve la tete pour regarder devant lui ; un hochement de tete reste visible.
			Target.HeadPitch = FMath::Clamp(Rise + Target.HeadPitch * 0.6f, -HeadMaxPitch, HeadMaxPitch) + Target.Bend * 0.6f;
		}
	}
	Follow(Target, Dt);
	if (UTownAnimInstance* Anim = GetAnim()) Anim->SetPose((int32)Gait, Rate, Pose);
	UpdateProp();
}

void ATownResidentActor::Follow(const FTownGesturePose& Want, float Dt)
{
	if (bFresh)
	{
		Pose = Want;
		bFresh = false;
		return;
	}
	auto Share = [Dt](float PerSecond) { return 1.f - FMath::Exp(-PerSecond * Dt); };
	const float KBody = Share(BodyFollow), KHand = Share(HandFollow), KAlpha = Share(AlphaFollow);
	Pose.Bend = FMath::Lerp(Pose.Bend, Want.Bend, KBody);
	Pose.Twist = FMath::Lerp(Pose.Twist, Want.Twist, KBody);
	Pose.Sit = FMath::Lerp(Pose.Sit, Want.Sit, KBody);
	Pose.HeadYaw = FMath::Lerp(Pose.HeadYaw, Want.HeadYaw, KBody);
	Pose.HeadPitch = FMath::Lerp(Pose.HeadPitch, Want.HeadPitch, KBody);
	for (int32 s = 0; s < 2; ++s)
	{
		// Une main qui ne faisait rien part directement vers sa cible (le fondu vient de HandAlpha) ; une main qui se
		// libere garde sa derniere cible le temps de retomber.
		if (Want.HandAlpha[s] > 0.f) Pose.Hand[s] = Pose.HandAlpha[s] < 0.02f ? Want.Hand[s] : FMath::Lerp(Pose.Hand[s], Want.Hand[s], (double)KHand);
		Pose.HandAlpha[s] = FMath::Lerp(Pose.HandAlpha[s], Want.HandAlpha[s], KAlpha);
		Pose.Grip[s] = FMath::Lerp(Pose.Grip[s], Want.Grip[s], KAlpha);
	}
	Pose.PropDir = (Pose.Prop == Want.Prop) ? FMath::Lerp(Pose.PropDir, Want.PropDir, (double)KHand).GetSafeNormal(UE_SMALL_NUMBER, Want.PropDir) : Want.PropDir;
	Pose.Prop = Want.Prop;
}

void ATownResidentActor::SetWounds(uint8 Wounds)
{
	if (Wounds == WoundsShown) return;
	WoundsShown = Wounds;
	// Tete, torse, bras, jambe (EFightPart) : une bande de toile autour de l'os. Une egratignure ne se voit pas.
	static const FName Bones[4] = { "head", "spine_03", "lowerarm_l", "calf_l" };
	static const FVector Sizes[4] = { FVector(19.0, 21.0, 5.0), FVector(34.0, 40.0, 13.0), FVector(11.0, 11.0, 12.0), FVector(14.0, 14.0, 15.0) };
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 Severity = (Wounds >> (2 * k)) & 3;
		if (Severity >= 2 && !Bandages[k] && Body->GetBoneIndex(Bones[k]) != INDEX_NONE)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetStaticMesh(PropLook.Cylinder);
			C->SetMaterial(0, PropLook.Cloth);
			C->SetupAttachment(Body, Bones[k]);
			C->RegisterComponent();
			// Les os d'Unreal ont leur longueur sur X : la bande tourne autour.
			C->SetRelativeTransform(FTransform(FRotator(90.f, 0.f, 0.f), FVector(k == 0 ? 11.0 : 8.0, 0.0, 0.0), Sizes[k] / 100.0));
			Bandages[k] = C;
		}
		if (Bandages[k]) Bandages[k]->SetVisibility(Severity >= 2);
	}
}

void ATownResidentActor::SetEmblem(const FString& Shape, UMaterialInterface* Look, UStaticMesh* Mesh)
{
	// Des formes simples, plates, cousues sur la poitrine. X : l'os (vers le haut), Y : devant, Z : le cote.
	struct FPart { bool bRound; FVector At, Size; float Roll; };
	TArray<FPart, TInlineAllocator<2>> Parts;
	if (Mesh) { Parts.Add({ false, FVector(9.0, 12.0, 0.0), FVector(100.0), 0.f }); }
	else if (Shape == TEXT("Disc")) { Parts.Add({ true, FVector(9.0, 13.0, 0.0), FVector(12.0, 12.0, 2.0), 0.f }); }
	else if (Shape == TEXT("Ring")) { Parts.Add({ true, FVector(9.0, 13.0, 0.0), FVector(14.0, 14.0, 2.0), 0.f }); Parts.Add({ true, FVector(9.0, 14.2, 0.0), FVector(8.0, 8.0, 1.6), 0.f }); }
	else if (Shape == TEXT("Bar")) { Parts.Add({ false, FVector(9.0, 13.0, 0.0), FVector(16.0, 2.0, 4.5), 0.f }); }
	else if (Shape == TEXT("Square")) { Parts.Add({ false, FVector(9.0, 13.0, 0.0), FVector(11.0, 2.0, 11.0), 0.f }); }
	else if (Shape == TEXT("Diamond")) { Parts.Add({ false, FVector(9.0, 13.0, 0.0), FVector(10.0, 2.0, 10.0), 45.f }); }
	else if (Shape == TEXT("Wave")) { Parts.Add({ false, FVector(12.0, 13.0, -1.5), FVector(3.0, 2.0, 13.0), 0.f }); Parts.Add({ false, FVector(6.5, 13.0, 1.5), FVector(3.0, 2.0, 13.0), 0.f }); }
	static const FName Bone(TEXT("spine_03"));
	for (int32 k = 0; k < 2; ++k)
	{
		const bool bOn = Parts.IsValidIndex(k) && Body->GetBoneIndex(Bone) != INDEX_NONE;
		if (bOn && !Emblem[k])
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetupAttachment(Body, Bone);
			C->RegisterComponent();
			Emblem[k] = C;
		}
		if (!Emblem[k]) continue;
		Emblem[k]->SetVisibility(bOn);
		if (!bOn) continue;
		Emblem[k]->SetStaticMesh(Mesh ? Mesh : Parts[k].bRound ? PropLook.Cylinder : PropLook.Cube);
		if (!Mesh) Emblem[k]->SetMaterial(0, k == 1 && Shape == TEXT("Ring") ? PropLook.Cloth : Look);
		const FQuat Turn = Parts[k].bRound ? FRotator(0.f, 0.f, 90.f).Quaternion() : FRotator(Parts[k].Roll, 0.f, 0.f).Quaternion();
		Emblem[k]->SetRelativeTransform(FTransform(Turn, Parts[k].At, Parts[k].Size / 100.0));
	}
}

void ATownResidentActor::UpdateProp()
{
	// L'outil parait quand la main est en place (le temps de lever le bras).
	const ETownProp Show = Pose.HandAlpha[0] > 0.5f ? Pose.Prop : ETownProp::None;
	if (Show != PropShown)
	{
		PropShown = Show;
		const bool bTip = Show == ETownProp::Hoe || Show == ETownProp::Spear || Show == ETownProp::Sickle || Show == ETownProp::Sheaf;
		if (Show != ETownProp::None)
		{
			PropShaft->SetStaticMesh(PropLook.Cylinder);
			PropShaft->SetMaterial(0, Show == ETownProp::SeedBag ? PropLook.Cloth : (Show == ETownProp::Sheaf ? PropLook.Straw : PropLook.Wood));
		}
		if (bTip)
		{
			PropTip->SetStaticMesh(Show == ETownProp::Hoe || Show == ETownProp::Sickle ? PropLook.Cube : PropLook.Cone);
			PropTip->SetMaterial(0, Show == ETownProp::Sheaf ? PropLook.Straw : PropLook.Metal);
		}
		PropShaft->SetVisibility(Show != ETownProp::None);
		PropTip->SetVisibility(bTip);
	}
	if (Show == ETownProp::None) return;

	// Dans le repere du corps (TownGesture.h), puis dans celui du maillage. Les formes de base font 100 cm.
	const FQuat ToMesh = FRotator(0.f, -MeshYaw, 0.f).Quaternion();
	const FVector Hand = Pose.Hand[0];
	const FVector Dir = Pose.PropDir;
	const FQuat Along = FRotationMatrix::MakeFromZX(Dir, FVector(Dir.Z, 0.0, -Dir.X)).ToQuat();
	auto Put = [&](UStaticMeshComponent* C, const FVector& Center, const FVector& SizeCm)
	{
		C->SetRelativeTransform(FTransform(ToMesh * Along, ToMesh.RotateVector(Center), SizeCm / 100.0));
	};
	auto Shaft = [&](float From, float To, float Width) { Put(PropShaft, Hand + Dir * (0.5f * (From + To)), FVector(Width, Width, To - From)); };
	switch (Show)
	{
	case ETownProp::Hoe:
		Shaft(-14.f, 118.f, 3.6f);
		// Le fer, d'equerre avec le manche, tourne vers celui qui beche.
		Put(PropTip, Hand + Dir * 116.f + Along.GetAxisX() * 8.f, FVector(20.f, 14.f, 2.5f));
		break;
	case ETownProp::Spear:
		Shaft(-110.f, 100.f, 3.4f);
		Put(PropTip, Hand + Dir * 111.f, FVector(7.f, 7.f, 24.f));
		break;
	case ETownProp::SeedBag:
		// Le sac pend sur la hanche gauche, quoi que fasse la main droite.
		PropShaft->SetRelativeTransform(FTransform(ToMesh, ToMesh.RotateVector(FVector(15.f, -23.f, 88.f)), FVector(0.22, 0.26, 0.26)));
		break;
	case ETownProp::Sickle:
		Shaft(-5.f, 10.f, 3.2f);
		Put(PropTip, Hand + Dir * 24.f + Along.GetAxisX() * 2.f, FVector(5.f, 1.2f, 30.f));
		break;
	case ETownProp::Sheaf:
		// Couchee sur l'epaule, les epis vers l'arriere.
		Put(PropShaft, Hand + FVector(-16.f, 0.f, 9.f), FVector(21.f, 21.f, 78.f));
		Put(PropTip, Hand + FVector(-66.f, -3.f, 3.f), FVector(33.f, 33.f, -42.f));
		break;
	case ETownProp::Mug:
		Shaft(-6.f, 7.f, 9.5f);
		break;
	default:
		break;
	}
}
