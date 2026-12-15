#include "Combat/FPSEquipmentComponent.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSAnimInstance.h"
#include "Character/FPSBeltGearComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Combat/FPSShotEffects.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "GameFramework/ProjectileMovementComponent.h"

UFPSEquipmentComponent::UFPSEquipmentComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);

	static ConstructorHelpers::FObjectFinder<USoundBase> Pin(TEXT("/Game/NobleFermi/FX/S_Grenade_Pin.S_Grenade_Pin"));
	static ConstructorHelpers::FObjectFinder<USoundBase> TickFinder(TEXT("/Game/NobleFermi/FX/S_Grenade_Tick.S_Grenade_Tick"));
	PinSound = Pin.Object;
	TickSound = TickFinder.Object;
}

void UFPSEquipmentComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UFPSEquipmentComponent, CurrentLethalCount);
	DOREPLIFETIME(UFPSEquipmentComponent, CurrentTacticalCount);
}

void UFPSEquipmentComponent::BeginPlay()
{
	Super::BeginPlay();
}

void UFPSEquipmentComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AFPSCharacter* Character = Cast<AFPSCharacter>(GetOwner());
	if (Character && Character->IsDead())
	{
		bIsCookingFrag = false;
		bIsHoldingTactical = false;
		return;
	}

	if (bIsCookingFrag)
	{
		const int32 SecondBefore = FMath::CeilToInt(MaxFragFuseTime - FragCookElapsed);
		FragCookElapsed += DeltaTime;
		OnFragCookingTick.Broadcast(FMath::Max(0.0f, MaxFragFuseTime - FragCookElapsed));
		if (FMath::CeilToInt(MaxFragFuseTime - FragCookElapsed) != SecondBefore)
		{
			PlayHandSound(TickSound);
		}
		if (FragCookElapsed >= MaxFragFuseTime)
		{
			DetonateFragInHand();
		}
	}
	if (bIsCookingFrag || bIsHoldingTactical)
	{
		UpdateArc();
	}
}

bool UFPSEquipmentComponent::GetThrow(FVector& OutStart, FVector& OutVelocity) const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !GetWorld())
	{
		return false;
	}
	FRotator Look = Character->GetBaseAimRotation();
	FVector Target = Character->GetPawnViewLocation() + Look.Vector() * 5000.0f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GrenadeThrow), false, Character);
	TArray<AActor*> Carried;
	Character->GetAttachedActors(Carried);
	Params.AddIgnoredActors(Carried);

	const APlayerController* PC = Cast<APlayerController>(Character->GetController());
	if (PC && PC->PlayerCameraManager)
	{
		// The camera hangs behind the shoulder: aim the hand at what is under the crosshair, not along the camera.
		Look = PC->GetControlRotation();
		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		Target = Eye + Look.Vector() * 5000.0f;
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_Visibility, Params) && FVector::DotProduct(Hit.ImpactPoint - Character->GetActorLocation(), Look.Vector()) > 250.0f)
		{
			Target = Hit.ImpactPoint;
		}
	}

	const FRotationMatrix Yaw(FRotator(0.0f, Look.Yaw, 0.0f));
	const FVector Shoulder = Character->GetActorLocation() + FVector(0.0f, 0.0f, Character->IsCrouched() ? 30.0f : 58.0f);
	OutStart = Shoulder + Yaw.GetUnitAxis(EAxis::Y) * 24.0f + Yaw.GetUnitAxis(EAxis::X) * 38.0f;
	FHitResult Wall;
	if (GetWorld()->SweepSingleByChannel(Wall, Shoulder, OutStart, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(6.0f), Params))
	{
		OutStart = Wall.bStartPenetrating ? Shoulder : Wall.Location;
	}
	FRotator Direction = (Target - OutStart).Rotation();
	const float Pitch = FRotator::NormalizeAxis(Direction.Pitch);
	Direction.Pitch = Pitch + ThrowLift * FMath::Clamp(1.0f - FMath::Abs(Pitch) / 55.0f, 0.0f, 1.0f);
	OutVelocity = Direction.Vector() * ThrowImpulseSpeed + Character->GetVelocity() * 0.4f;
	return true;
}

void UFPSEquipmentComponent::UpdateArc()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UFPSShotEffects* Effects = UFPSShotEffects::Get(this);
	FVector Start, Velocity;
	if (!Effects || !Character || !Character->IsLocallyControlled() || !Cast<APlayerController>(Character->GetController()) || !GetThrow(Start, Velocity))
	{
		return;
	}
	FPredictProjectilePathParams Params(5.0f, Start, Velocity, 2.4f);
	Params.bTraceWithCollision = true;
	Params.bTraceWithChannel = true;
	Params.TraceChannel = ECC_WorldStatic;
	Params.SimFrequency = 20.0f;
	TArray<AActor*> Ignored;
	Character->GetAttachedActors(Ignored);
	Ignored.Add(GetOwner());
	Params.ActorsToIgnore.Append(Ignored);
	FPredictProjectilePathResult Result;
	const bool bLands = UGameplayStatics::PredictProjectilePath(this, Params, Result);
	TArray<FVector> Points;
	Points.Reserve(Result.PathData.Num());
	for (const FPredictProjectilePathPointData& Point : Result.PathData)
	{
		Points.Add(Point.Location);
	}
	Effects->ShowArc(Points, bLands);
}

void UFPSEquipmentComponent::PlayHandSound(USoundBase* Sound) const
{
	if (Sound && GetOwner())
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, Sound, GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, 50.0f), 0.55f, 300.0f, 1200.0f, 1.0f, EFPSAudioChannel::SFX);
	}
}

void UFPSEquipmentComponent::StartCookingLethal()
{
	if (CurrentLethalCount <= 0 || bIsThrowInProgress || bIsHoldingTactical)
	{
		return;
	}
	if (EquippedLethal == EFPSProjectileType::FragGrenade)
	{
		bIsCookingFrag = true;
		FragCookElapsed = 0.0f;
		PlayHandSound(PinSound);
	}
}

void UFPSEquipmentComponent::ReleaseAndThrowLethal()
{
	if (CurrentLethalCount <= 0 || bIsThrowInProgress)
	{
		return;
	}
	PendingLethalFuse = EquippedLethal == EFPSProjectileType::Semtex ? 3.0f : MaxFragFuseTime;
	if (bIsCookingFrag)
	{
		// The swing costs fuse as well.
		PendingLethalFuse = FMath::Max(0.25f, MaxFragFuseTime - FragCookElapsed - BeltGrabReleaseDelay);
		bIsCookingFrag = false;
		FragCookElapsed = 0.0f;
	}
	StartThrow(false);
}

void UFPSEquipmentComponent::PrepareTactical()
{
	if (CurrentTacticalCount > 0 && !bIsThrowInProgress && !bIsCookingFrag && !bIsHoldingTactical)
	{
		bIsHoldingTactical = true;
		PlayHandSound(PinSound);
	}
}

void UFPSEquipmentComponent::ReleaseTactical()
{
	if (bIsHoldingTactical)
	{
		bIsHoldingTactical = false;
		ThrowTactical();
	}
}

void UFPSEquipmentComponent::ThrowTactical()
{
	if (CurrentTacticalCount > 0 && !bIsThrowInProgress)
	{
		StartThrow(true);
	}
}

void UFPSEquipmentComponent::PlayThrow(bool bTactical)
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Character->GetMesh())
	{
		return;
	}
	if (UFPSOperatorAnimInstance* Operator = UFPSOperatorAnimInstance::Get(Character))
	{
		Operator->PlayWeaponAction(EFPSOperatorAction::GrenadeToss, TotalThrowAnimDuration);
	}
	else if (UFPSAnimInstance* FPSAnim = Cast<UFPSAnimInstance>(Character->GetMesh()->GetAnimInstance()))
	{
		FPSAnim->NotifyGrenadeThrowStarted(bTactical ? EFPSBeltItemType::Flashbang : EFPSBeltItemType::FragGrenade, TotalThrowAnimDuration);
	}
}

void UFPSEquipmentComponent::MulticastThrow_Implementation(bool bTactical)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && !Pawn->IsLocallyControlled())
	{
		PlayThrow(bTactical);
	}
}

void UFPSEquipmentComponent::StartThrow(bool bTactical)
{
	bIsThrowInProgress = true;
	PlayThrow(bTactical);
	FTimerManager& Timers = GetWorld()->GetTimerManager();
	Timers.SetTimer(PendingThrowReleaseTimer, this, bTactical ? &UFPSEquipmentComponent::ExecuteDelayedTacticalSpawn : &UFPSEquipmentComponent::ExecuteDelayedLethalSpawn, BeltGrabReleaseDelay, false);
	Timers.SetTimer(PendingThrowFinishTimer, this, &UFPSEquipmentComponent::ClearThrowInProgressFlag, TotalThrowAnimDuration, false);
}

void UFPSEquipmentComponent::ExecuteDelayedLethalSpawn()
{
	FVector Start, Velocity;
	if (CurrentLethalCount <= 0 || !GetThrow(Start, Velocity))
	{
		return;
	}
	if (GetOwner()->HasAuthority())
	{
		Server_ThrowLethal_Implementation(Start, Velocity, PendingLethalFuse);
	}
	else
	{
		Server_ThrowLethal(Start, Velocity, PendingLethalFuse);
	}
}

void UFPSEquipmentComponent::ExecuteDelayedTacticalSpawn()
{
	FVector Start, Velocity;
	if (CurrentTacticalCount <= 0 || !GetThrow(Start, Velocity))
	{
		return;
	}
	if (GetOwner()->HasAuthority())
	{
		Server_ThrowTactical_Implementation(Start, Velocity);
	}
	else
	{
		Server_ThrowTactical(Start, Velocity);
	}
}

void UFPSEquipmentComponent::ClearThrowInProgressFlag()
{
	bIsThrowInProgress = false;
}

void UFPSEquipmentComponent::SetCapacity(int32 Lethals, int32 Tacticals)
{
	MaxLethals = Lethals;
	MaxTacticals = Tacticals;
	ResupplyEquipment(Lethals, Tacticals);
}

void UFPSEquipmentComponent::ResupplyEquipment(int32 LethalsToAdd, int32 TacticalsToAdd)
{
	CurrentLethalCount = FMath::Clamp(CurrentLethalCount + LethalsToAdd, 0, MaxLethals);
	CurrentTacticalCount = FMath::Clamp(CurrentTacticalCount + TacticalsToAdd, 0, MaxTacticals);
	OnRep_EquipmentCounts();
}

void UFPSEquipmentComponent::DetonateFragInHand()
{
	bIsCookingFrag = false;
	FragCookElapsed = 0.0f;
	const FVector Hand = GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	if (GetOwner()->HasAuthority())
	{
		Server_ThrowLethal_Implementation(Hand, FVector::ZeroVector, 0.01f);
	}
	else
	{
		Server_ThrowLethal(Hand, FVector::ZeroVector, 0.01f);
	}
}

void UFPSEquipmentComponent::OnRep_EquipmentCounts()
{
	OnEquipmentCountChanged.Broadcast(CurrentLethalCount, CurrentTacticalCount);
}

void UFPSEquipmentComponent::SpawnProjectile(EFPSProjectileType Type, const FVector& Start, const FVector& Velocity, float Fuse)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	FActorSpawnParameters Params;
	Params.Owner = Character;
	Params.Instigator = Character;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* Class = ProjectileClass ? *ProjectileClass : AFPSProjectileBase::StaticClass();
	if (AFPSProjectileBase* Projectile = GetWorld()->SpawnActor<AFPSProjectileBase>(Class, Start, Velocity.Rotation(), Params))
	{
		Projectile->SetProjectileType(Type);
		Projectile->ProjectileMovement->Velocity = Velocity;
		Projectile->InitializeFuse(Fuse, Character ? Character->GetController() : nullptr);
	}
}

// The client says where the throw starts and how fast it goes; hold that to what an arm can do.
static bool IsPlausibleThrow(const AActor* Thrower, const FVector& Start, const FVector& Velocity)
{
	return Thrower && !Start.ContainsNaN() && !Velocity.ContainsNaN() && FVector::DistSquared(Thrower->GetActorLocation(), Start) < FMath::Square(400.0f) && Velocity.SizeSquared() < FMath::Square(3000.0f);
}

void UFPSEquipmentComponent::Server_ThrowLethal_Implementation(FVector SpawnLocation, FVector LaunchVelocity, float CustomFuse)
{
	if (CurrentLethalCount <= 0 || !IsPlausibleThrow(GetOwner(), SpawnLocation, LaunchVelocity))
	{
		return;
	}
	SpawnProjectile(EquippedLethal, SpawnLocation, LaunchVelocity, FMath::Clamp(CustomFuse, 0.01f, MaxFragFuseTime));
	--CurrentLethalCount;
	OnRep_EquipmentCounts();
	MulticastThrow(false);
}

bool UFPSEquipmentComponent::Server_ThrowLethal_Validate(FVector SpawnLocation, FVector LaunchVelocity, float CustomFuse)
{
	return true;
}

void UFPSEquipmentComponent::Server_ThrowTactical_Implementation(FVector SpawnLocation, FVector LaunchVelocity)
{
	if (CurrentTacticalCount <= 0 || !IsPlausibleThrow(GetOwner(), SpawnLocation, LaunchVelocity))
	{
		return;
	}
	SpawnProjectile(EquippedTactical, SpawnLocation, LaunchVelocity, FlashbangFuse);
	--CurrentTacticalCount;
	OnRep_EquipmentCounts();
	MulticastThrow(true);
}

bool UFPSEquipmentComponent::Server_ThrowTactical_Validate(FVector SpawnLocation, FVector LaunchVelocity)
{
	return true;
}
