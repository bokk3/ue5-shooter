#include "Character/FPSDeathComponent.h"

#include "BodyMechanics/FPSHumanBones.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Weapons/FPSFallingBody.h"
#include "Weapons/FPSWeaponBase.h"

namespace OperatorDeath
{
	// The animation shows which way the shot threw the operator; the ragdoll takes over while the knees give way, so the body
	// ends up lying on whatever is there and never in a wall.
	constexpr float MinFall = 0.35f;
	constexpr float MaxFall = 0.6f;
	constexpr float HeadshotFall = 0.12f;
	constexpr float GunSlipsAt = 0.16f;
	constexpr float GunSeconds = 60.0f;
	constexpr float GunKilos = 3.5f;
}

UFPSDeathComponent::UFPSDeathComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UFPSDeathComponent::Begin(const FVector& Velocity, bool bOnFeet)
{
	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	if (!Char || IsComponentTickEnabled())
	{
		return;
	}
	BodyVelocity = Velocity;
	FName Bone;
	if (const UFPSHealthComponent* Health = Char->GetHealthComponent())
	{
		PushDamage = FVector(Health->GetDeathImpulse()).Size();
		PushDirection = FVector(Health->GetDeathImpulse()).GetSafeNormal();
		Bone = Health->GetDeathBone();
	}

	// Thrown by a blast or shot in mid-air: there is nothing to stand on while an animation plays.
	float FallSeconds = 0.0f;
	if (bOnFeet && !Char->WasHitByBlast() && GetNetMode() != NM_DedicatedServer)
	{
		UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Char);
		if (Anim && Anim->PlayDeath(PushDirection))
		{
			const bool bHead = FFPSHumanSkeleton::GetDamageZoneForBone(Bone) == EFPSBodyDamageZone::Head;
			FallSeconds = bHead ? OperatorDeath::HeadshotFall : FMath::FRandRange(OperatorDeath::MinFall, OperatorDeath::MaxFall);
		}
	}
	LetGoAt = FallSeconds;
	DropGunAt = FMath::Min(FallSeconds, OperatorDeath::GunSlipsAt);
	if (FallSeconds <= 0.0f)
	{
		DropGun(*Char);
		LetGo(*Char);
		return;
	}
	SetComponentTickEnabled(true);
}

void UFPSDeathComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	if (!Char)
	{
		return;
	}
	Elapsed += DeltaTime;
	if (!bGunDropped && Elapsed >= DropGunAt)
	{
		DropGun(*Char);
	}
	if (Elapsed < LetGoAt)
	{
		CarryOn(*Char, DeltaTime);
	}
	if (Elapsed >= LetGoAt)
	{
		LetGo(*Char);
		SetComponentTickEnabled(false);
	}
}

void UFPSDeathComponent::CarryOn(AFPSCharacter& Char, float DeltaTime)
{
	// The movement component is off. Someone who was running stumbles on for a moment instead of freezing on the spot.
	BodyVelocity = FMath::VInterpTo(BodyVelocity, FVector::ZeroVector, DeltaTime, 3.0f);
	const FVector Step(BodyVelocity.X * DeltaTime, BodyVelocity.Y * DeltaTime, 0.0f);
	if (Step.IsNearlyZero(0.05f))
	{
		return;
	}
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(OperatorDeath), false, &Char);
	const FVector From = Char.GetActorLocation();
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, From, From + Step, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.0f), Params))
	{
		BodyVelocity = FVector::ZeroVector;
		return;
	}
	const float HalfHeight = Char.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector To = From + Step;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, To, To - FVector(0.0f, 0.0f, HalfHeight + 45.0f), ECC_Pawn, Params))
	{
		LetGoAt = Elapsed;  // over an edge: fall
		return;
	}
	To.Z = FMath::FInterpTo(From.Z, Hit.ImpactPoint.Z + HalfHeight, DeltaTime, 12.0f);
	Char.SetActorLocation(To);
}

void UFPSDeathComponent::LetGo(AFPSCharacter& Char)
{
	USkeletalMeshComponent* Mesh = Char.GetMesh();
	if (!Mesh)
	{
		return;
	}
	Mesh->SetOwnerNoSee(false);
	Mesh->SetCollisionProfileName(TEXT("Ragdoll"));
	Mesh->SetAllBodiesSimulatePhysics(true);
	Mesh->SetSimulatePhysics(true);
	Mesh->WakeAllRigidBodies();
	Mesh->bBlendPhysics = true;

	// Speeds and not forces, so a light hand and a heavy chest both move by a believable amount.
	if (Char.WasHitByBlast())
	{
		Mesh->SetAllPhysicsLinearVelocity(BodyVelocity + PushDirection * 420.0f + FVector(0.0f, 0.0f, 160.0f));
		return;
	}
	Mesh->SetAllPhysicsLinearVelocity(BodyVelocity + PushDirection * 70.0f);
	if (PushDirection.IsNearlyZero())
	{
		return;
	}
	const UFPSHealthComponent* Health = Char.GetHealthComponent();
	FName Bone = Health ? Health->GetDeathBone() : NAME_None;
	while (!Bone.IsNone() && !Mesh->GetBodyInstance(Bone))
	{
		Bone = Mesh->GetParentBone(Bone);  // a finger has no body of its own
	}
	if (Bone.IsNone())
	{
		Bone = TEXT("spine_03");
	}
	Mesh->AddImpulse(PushDirection * FMath::Clamp(PushDamage * 4.0f, 150.0f, 350.0f), Bone, /*bVelChange=*/ true);
}

void UFPSDeathComponent::DropGun(AFPSCharacter& Char)
{
	bGunDropped = true;
	AFPSWeaponBase* Gun = Char.GetCurrentWeapon();
	USceneComponent* Model = Gun ? Gun->GetRootComponent() : nullptr;
	if (!Model || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// The gun is a bundle of meshes without collision: measure what you see of it.
	const FTransform Where(Model->GetComponentQuat(), Model->GetComponentLocation());
	FBox Shape(ForceInit);
	TInlineComponentArray<UMeshComponent*> Parts(Gun);
	for (const UMeshComponent* Part : Parts)
	{
		if (!Part->IsVisible())
		{
			continue;
		}
		const FBoxSphereBounds Bounds = Part->CalcBounds(Part->GetComponentTransform().GetRelativeTransform(Where));
		if (Bounds.SphereRadius > 0.5f && Bounds.SphereRadius < 100.0f)
		{
			Shape += Bounds.GetBox();
		}
	}
	if (!Shape.IsValid)
	{
		Shape = FBox(FVector(-25.0f, -3.0f, -8.0f), FVector(45.0f, 3.0f, 8.0f));
	}

	FPSFallingBody::Start(*Gun, Shape, OperatorDeath::GunKilos, BodyVelocity * 0.7f + PushDirection * 60.0f + FVector(0.0f, 0.0f, 60.0f), 140.0f);
	Gun->SetActorTickEnabled(false);  // its tick puts the gun in front of a camera when no hand holds it
	Gun->SetActorHiddenInGame(false);
	Gun->SetLifeSpan(OperatorDeath::GunSeconds);
}
