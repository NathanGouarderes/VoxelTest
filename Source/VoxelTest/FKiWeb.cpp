#include "FKiWeb.h"
#include "ChunckManager.h"
#include "Components/SceneComponent.h"
#include "Components/SkinnedMeshComponent.h"

namespace
{
	// Transform de l'os (ou du socket) si on en a un et qu'il existe, sinon celui du composant.
	FTransform AnchorTransform(const USceneComponent& Comp, FName BoneOrSocket)
	{
		if (BoneOrSocket != NAME_None && Comp.DoesSocketExist(BoneOrSocket))
		{
			return Comp.GetSocketTransform(BoneOrSocket, RTS_World);
		}
		return Comp.GetComponentTransform();
	}
}

bool FKiEndpoint::ResolveWorld(const FKiResolveContext& Ctx, FVector& OutWorld) const
{
	switch (Type)
	{
	case EKiWebBindingType::VoxelField:
		// Le voxel ne bouge pas : la position du point d'impact suffit.
		OutWorld = Location;
		return true;

	case EKiWebBindingType::SceneComponent:
	case EKiWebBindingType::PhysicsBody:
	{
		const USceneComponent* Comp = Component.Get();
		if (!Comp)
		{
			return false;   // acteur detruit : l'ancre est perdue
		}
		OutWorld = AnchorTransform(*Comp, BoneOrSocket).TransformPosition(LocalOffset);
		return true;
	}

	default:
		// HandSocket : c'est le composant de toile qui connait le poignet. None : rien a resoudre.
		return false;
	}
}

void FKiEndpoint::BindToComponent(USceneComponent* InComponent, FName InBone, const FVector& WorldPoint, bool bPhysicsBody)
{
	Type = bPhysicsBody ? EKiWebBindingType::PhysicsBody : EKiWebBindingType::SceneComponent;
	Component = InComponent;
	BoneOrSocket = InBone;
	Location = WorldPoint;
	LocalOffset = InComponent
		? AnchorTransform(*InComponent, InBone).InverseTransformPosition(WorldPoint)
		: FVector::ZeroVector;
}

bool FKiEndpoint::IsStillValid(const FKiResolveContext& Ctx) const
{
	switch (Type)
	{
	case EKiWebBindingType::VoxelField:
	{
		if (!Ctx.ChunckManager)
		{
			return true;   // on ne sait pas : on ne lache pas une toile pour rien
		}
		// La verite du monde (generateur + pinceaux + editions), independante de ce qui est charge :
		// un cratere qui a emporte le voxel d'ancrage libere la toile, meme loin du joueur.
		uint8 MaterialId = 0;
		return Ctx.ChunckManager->IsSolidWorld(GlobalVoxelCoord, MaterialId);
	}

	case EKiWebBindingType::SceneComponent:
	case EKiWebBindingType::PhysicsBody:
		return Component.IsValid();

	case EKiWebBindingType::HandSocket:
		return true;

	default:
		return false;
	}
}
