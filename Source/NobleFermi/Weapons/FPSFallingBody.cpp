#include "Weapons/FPSFallingBody.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

void FPSFallingBody::Start(AActor& Actor, const FBox& Shape, float Kilos, const FVector& Velocity, float SpinDegrees)
{
	USceneComponent* Model = Actor.GetRootComponent();
	if (!Model)
	{
		return;
	}
	const FTransform Where(Model->GetComponentQuat(), Model->GetComponentLocation());

	UBoxComponent* Box = NewObject<UBoxComponent>(&Actor);
	Box->SetBoxExtent(Shape.GetExtent().ComponentMax(FVector(1.0f)), false);
	Box->SetWorldTransform(FTransform(Where.GetRotation(), Where.TransformPosition(Shape.GetCenter())));
	Box->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Box->SetCollisionObjectType(ECC_PhysicsBody);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Box->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Box->SetCanEverAffectNavigation(false);
	Box->BodyInstance.bUseCCD = true;  // thin things at speed fall through floors otherwise
	Box->RegisterComponent();

	Actor.DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	Actor.SetRootComponent(Box);
	Model->AttachToComponent(Box, FAttachmentTransformRules::KeepWorldTransform);

	Box->SetSimulatePhysics(true);
	Box->SetMassOverrideInKg(NAME_None, Kilos, true);
	Box->SetPhysicsLinearVelocity(Velocity);
	Box->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * SpinDegrees);
}
