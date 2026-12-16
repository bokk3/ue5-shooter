#include "Character/FPSSlideComponent.h"

#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSCharacterMovementComponent.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "Sound/SoundBase.h"

namespace OperatorSlide
{
	constexpr float FromSpeed = 560.0f;        // the sample runs at 500 and sprints at 700 cm/s
	constexpr float ServerFromSpeed = 450.0f;  // the server is a little behind
	constexpr double Cooldown = 0.7;
	constexpr double OutSeconds = 0.45;        // of the animation back to the feet; after that the sample knows better where they go
}

UFPSSlideComponent::UFPSSlideComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

AFPSCharacter* UFPSSlideComponent::GetOperator() const
{
	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	return Char && Char->UsesSampleLocomotion() ? Char : nullptr;
}

void UFPSSlideComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetOperator())
	{
		SetComponentTickEnabled(false);
		return;
	}
	// Sample content: not on every PC, and the slide works without it.
	for (int32 Index = 1; Index <= 3; ++Index)
	{
		const FString Name = FString::Printf(TEXT("Foley_fs_1p_sneaker_concrete_slideLong_%02d"), Index);
		const FString Path = FString::Printf(TEXT("/Game/Audio/Foley/SoundWaves/Sneaker/Concrete/%s.%s"), *Name, *Name);
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			SlideSounds.Add(Sound);
		}
	}
}

void UFPSSlideComponent::BindInput(UInputComponent* Input)
{
	CrouchAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_Crouch.IA_Crouch"));
	SprintAction = LoadObject<UInputAction>(nullptr, TEXT("/Game/Input/IA_Sprint.IA_Sprint"));
	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(Input);
	if (Enhanced && CrouchAction)
	{
		Enhanced->BindAction(CrouchAction, ETriggerEvent::Started, this, &UFPSSlideComponent::OnCrouchPressed);
	}
}

void UFPSSlideComponent::OnCrouchPressed()
{
	TrySlide();
}

bool UFPSSlideComponent::IsSprintHeld() const
{
	const AFPSCharacter* Char = GetOperator();
	const APlayerController* PC = Char ? Cast<APlayerController>(Char->GetController()) : nullptr;
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	const UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	const UEnhancedPlayerInput* Keys = Subsystem ? Subsystem->GetPlayerInput() : nullptr;
	return Keys && SprintAction && Keys->GetActionValue(SprintAction).Get<bool>();
}

bool UFPSSlideComponent::TrySlide()
{
	AFPSCharacter* Char = GetOperator();
	UFPSCharacterMovementComponent* Movement = Char ? Char->FPSMovementComponent.Get() : nullptr;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Movement || Char->IsDead() || Char->IsCrouched() || !Movement->IsMovingOnGround() || Movement->IsSliding()
		|| Now - LastStart < OperatorSlide::Cooldown || Movement->Velocity.Size2D() < OperatorSlide::FromSpeed
		|| FVector::DotProduct(Movement->Velocity.GetSafeNormal2D(), Char->GetActorForwardVector()) < 0.5f)  // feet first, not sideways
	{
		return false;
	}
	LastStart = Now;
	Movement->StartSlide();
	if (!Movement->IsSliding())
	{
		return false;
	}
	bMoving = true;
	ShowStart();
	ServerSlide();
	return true;
}

void UFPSSlideComponent::ServerSlide_Implementation()
{
	AFPSCharacter* Char = GetOperator();
	UFPSCharacterMovementComponent* Movement = Char ? Char->FPSMovementComponent.Get() : nullptr;
	if (!Movement || Char->IsDead())
	{
		return;
	}
	if (!Char->IsLocallyControlled())
	{
		// Refused here means that the player's PC is pulled back by the normal movement correction.
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now - LastStart < OperatorSlide::Cooldown * 0.8 || Movement->Velocity.Size2D() < OperatorSlide::ServerFromSpeed)
		{
			return;
		}
		LastStart = Now;
		Movement->StartSlide();
		bMoving = Movement->IsSliding();
		if (!bMoving)
		{
			return;
		}
	}
	MulticastSlide(true, false);
}

void UFPSSlideComponent::MulticastSlide_Implementation(bool bStart, bool bUp)
{
	const AFPSCharacter* Char = GetOperator();
	if (!Char || Char->IsLocallyControlled() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (bStart)
	{
		ShowStart();
	}
	else
	{
		ShowEnd(bUp);
	}
}

void UFPSSlideComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Char = GetOperator();
	if (!Char)
	{
		return;
	}
	if (Char->IsDead())
	{
		bMoving = false;
		LoopAt = LetGoAt = 0.0;
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Char);
	if (LoopAt > 0.0 && Now >= LoopAt)
	{
		LoopAt = 0.0;
		if (Anim)
		{
			Anim->PlaySlide(EFPSSlideAnim::Loop);
		}
	}
	if (LetGoAt > 0.0 && Now >= LetGoAt)
	{
		LetGoAt = 0.0;
		if (Anim)
		{
			Anim->StopSlide(0.25f);
		}
	}

	if (bMoving && !Char->IsSliding())
	{
		bMoving = false;
		if (Char->IsLocallyControlled() && IsSprintHeld())
		{
			Char->UnCrouch();
		}
		const bool bUp = !Char->FPSMovementComponent->bWantsToCrouch;
		if (Char->IsLocallyControlled())
		{
			ShowEnd(bUp);
		}
		if (Char->HasAuthority())
		{
			MulticastSlide(false, bUp);
		}
	}
}

void UFPSSlideComponent::ShowStart()
{
	AFPSCharacter* Char = GetOperator();
	LoopAt = LetGoAt = 0.0;
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Char))
	{
		// Start on the foot that is on the ground now.
		const USkeletalMeshComponent* Body = Char->GetMesh();
		const bool bLeftDown = Body->GetSocketLocation(TEXT("foot_l")).Z < Body->GetSocketLocation(TEXT("foot_r")).Z;
		const float Length = Anim->PlaySlide(bLeftDown ? EFPSSlideAnim::IntoLeft : EFPSSlideAnim::IntoRight);
		if (Length > 0.0f)
		{
			LoopAt = GetWorld()->GetTimeSeconds() + FMath::Max(0.05f, Length - 0.25f);  // before it blends out by itself
		}
	}
	Char->TriggerSurfaceFootstep(0.8f);  // the last step, and what guards nearby hear
	if (SlideSounds.Num() > 0)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, SlideSounds[FMath::RandRange(0, SlideSounds.Num() - 1)],
			Char->GetActorLocation() - FVector(0.0f, 0.0f, 60.0f), 0.8f, 150.0f, 1800.0f, FMath::FRandRange(0.95f, 1.05f), EFPSAudioChannel::SFX);
	}
}

void UFPSSlideComponent::ShowEnd(bool bUp)
{
	LoopAt = 0.0;
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(GetOperator()))
	{
		const double Length = Anim->PlaySlide(bUp ? EFPSSlideAnim::OutRunning : EFPSSlideAnim::OutCrouching);
		LetGoAt = GetWorld()->GetTimeSeconds() + FMath::Min(OperatorSlide::OutSeconds, Length);
	}
}
