#include "Character/FPSDiveComponent.h"

#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSCharacterMovementComponent.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Sound/SoundBase.h"

namespace OperatorDive
{
	constexpr float AirTilt = 72.0f;
	constexpr float GroundTilt = 86.0f;
	constexpr double TakeOffSeconds = 0.22;
	constexpr double FallSeconds = 0.6;       // by then the hips are as low as they go; a dive on flat ground takes 0.7
	constexpr double FlatSeconds = 0.45;      // UFPSCharacterMovementComponent::DiveLandingSlideDuration
	constexpr double GetUpSeconds = 0.5;
	constexpr double LongestFlight = 5.0;
	constexpr float HipsAboveFeet = 88.0f;    // when standing
	constexpr float HipsWhenFlat = 20.0f;     // half the depth of a body with its vest
}

UFPSDiveComponent::UFPSDiveComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

AFPSCharacter* UFPSDiveComponent::GetOperator() const
{
	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	return Char && Char->UsesSampleLocomotion() ? Char : nullptr;
}

void UFPSDiveComponent::BeginPlay()
{
	Super::BeginPlay();
	AFPSCharacter* Char = GetOperator();
	if (!Char)
	{
		return;
	}
	// The movement first, then the tilt, then the animation that aims back.
	AddTickPrerequisiteComponent(Char->GetCharacterMovement());
	Char->GetMesh()->AddTickPrerequisiteComponent(this);
	// Sample content: not on every PC, and the dive works without it.
	for (int32 Index = 1; Index <= 4; ++Index)
	{
		const FString Name = FString::Printf(TEXT("Foley_bs_1p_body_concrete_tumble_%02d"), Index);
		const FString Path = FString::Printf(TEXT("/Game/Audio/Foley/SoundWaves/Body/%s.%s"), *Name, *Name);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			LandSounds.Add(Sound);
		}
	}
}

bool UFPSDiveComponent::CanDive(const AFPSCharacter& Char) const
{
	const UFPSCharacterMovementComponent* Movement = Char.FPSMovementComponent;
	return Movement && !Char.IsDead() && !IsDiving() && Movement->IsMovingOnGround() && Movement->CanStartBallisticDive();
}

bool UFPSDiveComponent::TryDive()
{
	AFPSCharacter* Char = GetOperator();
	if (!Char || !CanDive(*Char))
	{
		return false;
	}
	// The keys of the last frame: the sample reads them, so CurrentMoveInput stays empty. Standing still: where you look.
	FVector Direction = Char->GetLastMovementInputVector().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		Direction = Char->GetVelocity().Size2D() > 30.0f ? Char->GetVelocity().GetSafeNormal2D() : FRotator(0.0f, Char->GetControlRotation().Yaw, 0.0f).Vector();
	}
	if (!Char->FPSMovementComponent->TryStartBallisticDive(Direction))
	{
		return false;
	}
	Show(Direction);
	ServerDive(Direction);
	return true;
}

void UFPSDiveComponent::ServerDive_Implementation(FVector_NetQuantizeNormal Direction)
{
	AFPSCharacter* Char = GetOperator();
	if (!Char)
	{
		return;
	}
	if (!Char->IsLocallyControlled())
	{
		// Refused here means that the player's PC is pulled back by the normal movement correction.
		const FVector Flat = FVector(Direction).GetSafeNormal2D();
		if (Flat.IsNearlyZero() || !CanDive(*Char) || !Char->FPSMovementComponent->TryStartBallisticDive(Flat))
		{
			return;
		}
		Show(Flat);
	}
	MulticastDive(Direction);
}

void UFPSDiveComponent::MulticastDive_Implementation(FVector_NetQuantizeNormal Direction)
{
	const AFPSCharacter* Char = GetOperator();
	if (Char && !Char->IsLocallyControlled() && !Char->HasAuthority())
	{
		Show(FVector(Direction).GetSafeNormal2D());
	}
}

void UFPSDiveComponent::Show(const FVector& Direction)
{
	AFPSCharacter* Char = GetOperator();
	DiveDirection = Direction;
	StartedAt = GetWorld()->GetTimeSeconds();
	LandedAt = -1.0;
	Tilt = Down = 0.0f;
	SetComponentTickEnabled(true);
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Char))
	{
		Anim->PlayDive(Direction, float(OperatorDive::FallSeconds));
	}
	Char->TriggerSurfaceFootstep(1.0f);
}

void UFPSDiveComponent::Land(AFPSCharacter& Char)
{
	LandedAt = GetWorld()->GetTimeSeconds();
	Char.TriggerSurfaceFootstep(1.0f);  // the blow, and what guards nearby hear
	if (LandSounds.Num() > 0)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, LandSounds[FMath::RandRange(0, LandSounds.Num() - 1)], Char.GetActorLocation() - FVector(0.0f, 0.0f, 60.0f), 0.9f, 150.0f, 1800.0f,
			FMath::FRandRange(0.85f, 0.95f), EFPSAudioChannel::SFX);
	}
}

void UFPSDiveComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Char = GetOperator();
	if (!Char || !IsDiving())
	{
		SetComponentTickEnabled(false);
		return;
	}
	if (Char->IsDead())
	{
		// The ragdoll goes on from how the body hangs now, see UFPSDeathComponent.
		StartedAt = -1.0;
		SetComponentTickEnabled(false);
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const double Flown = Now - StartedAt;
	if (LandedAt < 0.0 && Flown > 0.15 && Char->GetCharacterMovement()->IsMovingOnGround())
	{
		Land(*Char);
	}
	if (LandedAt < 0.0)
	{
		if (Flown > OperatorDive::LongestFlight)
		{
			Finish(*Char);
			return;
		}
		Tilt = OperatorDive::AirTilt * FMath::SmoothStep(0.0f, 1.0f, float(Flown / OperatorDive::TakeOffSeconds));
		Down = FMath::SmoothStep(0.0f, 1.0f, float(Flown / OperatorDive::FallSeconds));
	}
	else
	{
		const double Lying = Now - LandedAt;
		if (Lying < OperatorDive::FlatSeconds)
		{
			Tilt = FMath::FInterpTo(Tilt, OperatorDive::GroundTilt, DeltaTime, 20.0f);
			Down = FMath::FInterpTo(Down, 1.0f, DeltaTime, 25.0f);
		}
		else
		{
			const float Up = float((Lying - OperatorDive::FlatSeconds) / OperatorDive::GetUpSeconds);
			if (Up >= 1.0f)
			{
				Finish(*Char);
				return;
			}
			if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Char))
			{
				Anim->StopDive(0.35f);  // the legs find their feet while the body comes up
			}
			Tilt = OperatorDive::GroundTilt * (1.0f - FMath::SmoothStep(0.0f, 1.0f, Up));
			Down = 1.0f;
		}
	}
	PoseBody(*Char);
}

void UFPSDiveComponent::PoseBody(AFPSCharacter& Char) const
{
	// Tip the body over around the hips, head towards the dive. The direction stays put in the world when the player looks around.
	const FVector Local = Char.GetActorTransform().InverseTransformVectorNoScale(DiveDirection).GetSafeNormal2D();
	const FQuat Tip(FVector::CrossProduct(FVector::UpVector, Local), FMath::DegreesToRadians(Tilt));

	// The lower the hips, the flatter the body has to lie: the feet stay on the floor while it gets up.
	const float HalfHeight = Char.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Lowest = FMath::Max(OperatorDive::HipsWhenFlat, OperatorDive::HipsAboveFeet * FMath::Cos(FMath::DegreesToRadians(Tilt)));
	const FVector Feet = Char.GetBaseTranslationOffset();
	const FVector Hips = Feet + FVector(0.0f, 0.0f, OperatorDive::HipsAboveFeet);
	const FVector HipsNow(Hips.X, Hips.Y, FMath::Lerp(Hips.Z, double(Lowest - HalfHeight), double(Down)));

	USkeletalMeshComponent* Mesh = Char.GetMesh();
	Mesh->SetRelativeLocationAndRotation(HipsNow + Tip.RotateVector(Feet - Hips), Tip * Char.GetBaseRotationOffset());
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(&Char))
	{
		Anim->BodyTilt = Tip;
	}
}

void UFPSDiveComponent::Finish(AFPSCharacter& Char)
{
	StartedAt = LandedAt = -1.0;
	Tilt = Down = 0.0f;
	Char.GetMesh()->SetRelativeLocationAndRotation(Char.GetBaseTranslationOffset(), Char.GetBaseRotationOffset());
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(&Char))
	{
		Anim->BodyTilt = FQuat::Identity;
		Anim->StopDive(0.2f);
	}
	SetComponentTickEnabled(false);
}
