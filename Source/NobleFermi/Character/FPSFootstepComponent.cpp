#include "Character/FPSFootstepComponent.h"

#include "Character/FPSCharacter.h"
#include "Character/FPSDiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace OperatorSteps
{
	constexpr float SwingSpeed = 1.15f;    // of the speed of the body
	constexpr float PlantedSpeed = 0.45f;
	constexpr float ShortestStep = 0.16f;  // seconds; a sprint has 0.27 between two feet
	constexpr float HardLanding = 280.0f;  // cm/s: more than stepping off a kerb
}

UFPSFootstepComponent::UFPSFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	Feet[0].Bone = TEXT("ball_l");
	Feet[1].Bone = TEXT("ball_r");
}

void UFPSFootstepComponent::BeginPlay()
{
	Super::BeginPlay();
	const AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	if (!Char || !Char->UsesSampleLocomotion())
	{
		SetComponentTickEnabled(false);
		return;
	}
	AddTickPrerequisiteComponent(Char->GetMesh());
}

bool UFPSFootstepComponent::HasLanded(FFoot& Foot, const AFPSCharacter& Char, float Speed, float DeltaTime) const
{
	const FVector Now = Char.GetMesh()->GetSocketLocation(Foot.Bone);
	const float FootSpeed = FVector::Dist2D(Now, Foot.Last) / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER);
	Foot.Last = Now;
	if (FootSpeed > Speed * OperatorSteps::SwingSpeed)
	{
		Foot.bSwinging = true;
	}
	else if (Foot.bSwinging && FootSpeed < Speed * OperatorSteps::PlantedSpeed)
	{
		Foot.bSwinging = false;
		return true;
	}
	return false;
}

void UFPSFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	const UCharacterMovementComponent* Movement = Char ? Char->GetCharacterMovement() : nullptr;
	if (!Movement || Char->IsDead())
	{
		return;
	}
	SinceStep += DeltaTime;
	const float Speed = Char->GetVelocity().Size2D();
	const bool bLeft = HasLanded(Feet[0], *Char, Speed, DeltaTime);
	const bool bRight = HasLanded(Feet[1], *Char, Speed, DeltaTime);

	if (!Movement->IsMovingOnGround())
	{
		bInAir = Movement->IsFalling();
		FallSpeed = -Char->GetVelocity().Z;
		return;
	}
	const bool bOwnSounds = Char->IsSliding() || Char->DiveComponent->IsDiving();  // those components make their own
	if (bInAir)
	{
		bInAir = false;
		if (!bOwnSounds && FallSpeed > OperatorSteps::HardLanding)
		{
			Char->TriggerSurfaceFootstep(FMath::GetMappedRangeValueClamped(FVector2D(OperatorSteps::HardLanding, 900.0f), FVector2D(0.6f, 1.0f), FallSpeed));
			SinceStep = Walked = 0.0f;
		}
	}
	if (bOwnSounds || Speed < 25.0f)
	{
		Walked = 0.0f;
		return;
	}

	// Loudness is also how far guards hear it. The sample walks at 200, runs at 500 and sprints at 700 cm/s.
	float Volume = 0.42f;
	float Stride = 145.0f;
	if (Char->bIsCrouched || Char->IsAiming())
	{
		Volume = 0.22f;
		Stride = 115.0f;
	}
	else if (Speed > 600.0f)
	{
		Volume = 0.82f;
		Stride = 215.0f;
	}
	else if (Speed > 280.0f)
	{
		Volume = 0.62f;
		Stride = 175.0f;
	}
	Walked += Speed * DeltaTime;
	const bool bUnseen = Walked > Stride * 1.6f;
	if (SinceStep > OperatorSteps::ShortestStep && (bLeft || bRight || bUnseen))
	{
		Char->TriggerSurfaceFootstep(Volume);
		SinceStep = 0.0f;
		Walked = bUnseen ? Stride * 0.6f : 0.0f;  // the next unseen step comes after one stride
	}
}
