#include "Combat/FPSMeleeComponent.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Inventory/FPSLoadout.h"
#include "Mission/FPSGuardBrainComponent.h"
#include "Multiplayer/FPSPlayerState.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/FPSWeaponBase.h"
#include "Weapons/FPSWeaponDataAsset.h"

namespace
{
	constexpr float HitMoment = 0.38f;   // of the swing
	constexpr float FrontAngle = 0.5f;   // cosine: 60 degrees to each side
	constexpr float BehindAngle = 0.35f; // the victim looks away from you
	constexpr float TakedownReach = 90.0f;   // on top of the reach of the blade
	constexpr float TakedownSeconds = 1.0f;  // slower than a swing: there is a step in it
	constexpr float StepInSeconds = 0.3f;
	constexpr float StandBehind = 72.0f;     // cm between the two, middle to middle

	/** The blade, or the butt of the gun in the hands. */
	const FFPSBlade* GetMeans(const AFPSCharacter* Character)
	{
		static const FFPSBlade Butt = { 55.0f, 160.0f, 0.75f };
		const AFPSWeaponBase* Weapon = Character && Character->InventoryComponent ? Character->InventoryComponent->GetBlade() : nullptr;
		const FFPSLoadoutItem* Item = Weapon && Weapon->WeaponDataAsset ? FFPSLoadout::Find(FName(*Weapon->WeaponDataAsset->GetName().RightChop(3))) : nullptr;
		return Item ? &Item->Blade : Character && Character->GetCurrentWeapon() ? &Butt : nullptr;
	}

	EFPSPlayerTeam GetTeam(const AFPSCharacter* Character)
	{
		const AFPSPlayerState* State = Character->GetPlayerState<AFPSPlayerState>();
		return State ? State->GetPlayerTeam() : Character->GetBotTeam();
	}
}

UFPSMeleeComponent::UFPSMeleeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);

	static ConstructorHelpers::FObjectFinder<USoundBase> SwingFinder(TEXT("/Game/NobleFermi/FX/S_Blade_Swing.S_Blade_Swing"));
	static ConstructorHelpers::FObjectFinder<USoundBase> HitFinder(TEXT("/Game/NobleFermi/FX/S_Blade_Hit.S_Blade_Hit"));
	SwingSound = SwingFinder.Object;
	HitSound = HitFinder.Object;
}

AFPSCharacter* UFPSMeleeComponent::GetOperator() const
{
	return Cast<AFPSCharacter>(GetOwner());
}

void UFPSMeleeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Character = GetOperator();
	if (Character && StepInLeft > 0.0f)
	{
		StepIn(*Character, DeltaTime);  // on the player's own PC and on the server, so they agree
	}
	APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::X))
	{
		Swing();
	}
	if (!IsSwinging())
	{
		return;
	}
	Elapsed += DeltaTime;
	if (Character->IsDead())
	{
		Elapsed = -1.0f;
		return;
	}
	if (!bStruck && Elapsed >= Duration * HitMoment)
	{
		bStruck = true;
		ServerStrike(PC->GetControlRotation().Vector());
	}
	if (Elapsed >= Duration)
	{
		Elapsed = -1.0f;
		// Back to the gun, unless you picked another one in the meantime.
		if (ReturnSlot != INDEX_NONE && Character->InventoryComponent->GetActiveSlotIndex() == UFPSInventoryComponent::BladeSlot)
		{
			Character->InventoryComponent->EquipSlot(ReturnSlot);
		}
	}
}

void UFPSMeleeComponent::Swing()
{
	AFPSCharacter* Character = GetOperator();
	const FFPSBlade* Blade = GetMeans(Character);
	const UFPSEquipmentComponent* Equipment = Character ? Character->GetEquipmentComponent() : nullptr;
	if (!Blade || IsSwinging() || Character->IsDead() || (Equipment && (Equipment->IsThrowInProgress() || Equipment->IsCookingFrag())))
	{
		return;
	}
	UFPSInventoryComponent* Inventory = Character->InventoryComponent;
	const bool bHasBlade = Inventory->GetBlade() != nullptr;
	ReturnSlot = !bHasBlade || Inventory->GetActiveSlotIndex() == UFPSInventoryComponent::BladeSlot ? INDEX_NONE : Inventory->GetActiveSlotIndex();
	Character->StopADS();
	Character->StopFire();
	if (bHasBlade)
	{
		Inventory->EquipSlot(UFPSInventoryComponent::BladeSlot);
	}
	else
	{
		Character->GetCurrentWeapon()->AbortReload();
	}
	Elapsed = 0.0f;
	Duration = Blade->Seconds;
	bStruck = false;
	if (AFPSCharacter* Unaware = FindUnaware(Character->GetControlRotation().Vector(), Blade->Reach + TakedownReach))
	{
		Duration = FMath::Max(Duration, TakedownSeconds);
		Held = Unaware;
		StepInLeft = StepInSeconds;
		ServerTakedown(Unaware);
	}
	PlaySwing();
}

bool UFPSMeleeComponent::IsBehind(const AFPSCharacter& Attacker, const AFPSCharacter& Other)
{
	const FVector Forward = (Other.GetActorLocation() - Attacker.GetActorLocation()).GetSafeNormal2D();
	return FVector::DotProduct(Other.GetActorForwardVector(), Forward) > BehindAngle;
}

AFPSCharacter* UFPSMeleeComponent::FindUnaware(const FVector& Direction, float Reach) const
{
	const AFPSCharacter* Character = GetOperator();
	AFPSCharacter* Other = Character->GetCharacterMovement()->IsMovingOnGround() ? FindTarget(Direction, Reach) : nullptr;
	const UFPSGuardBrainComponent* Brain = Other ? Other->FindComponentByClass<UFPSGuardBrainComponent>() : nullptr;
	// Only guards can be held, and only when they do not know you are there. Anyone else gets a normal hit.
	return Brain && Brain->GetState() != EFPSGuardState::Combat && Other->GetCharacterMovement()->IsMovingOnGround() && IsBehind(*Character, *Other) ? Other : nullptr;
}

void UFPSMeleeComponent::ServerTakedown_Implementation(AFPSCharacter* Victim)
{
	const AFPSCharacter* Character = GetOperator();
	const FFPSBlade* Blade = GetMeans(Character);
	UFPSGuardBrainComponent* Brain = Victim ? Victim->FindComponentByClass<UFPSGuardBrainComponent>() : nullptr;
	if (!Blade || !Brain || Character->IsDead() || Victim->IsDead() || !IsBehind(*Character, *Victim)
		|| FVector::Dist(Character->GetActorLocation(), Victim->GetActorLocation()) > Blade->Reach + TakedownReach + 60.0f)
	{
		return;
	}
	Brain->Stagger(TakedownSeconds, true);
	Victim->GetCharacterMovement()->StopMovementImmediately();
	Held = Victim;
	StepInLeft = StepInSeconds;
}

void UFPSMeleeComponent::StepIn(AFPSCharacter& Character, float DeltaTime)
{
	const AFPSCharacter* Victim = Held.Get();
	if (!Victim || Victim->IsDead() || Character.IsDead())
	{
		StepInLeft = 0.0f;
		return;
	}
	const float Part = FMath::Min(1.0f, DeltaTime / StepInLeft);
	StepInLeft -= DeltaTime;
	const FVector Facing = Victim->GetActorForwardVector().GetSafeNormal2D();
	const FVector Here = Character.GetActorLocation();
	FVector Goal = Victim->GetActorLocation() - Facing * StandBehind;
	Goal.Z = Here.Z;
	Character.GetCharacterMovement()->StopMovementImmediately();
	Character.SetActorLocation(FMath::Lerp(Here, Goal, Part), /*bSweep=*/ true);  // a wall in the way stops it
	if (Character.IsLocallyControlled() && Character.GetController())
	{
		FRotator View = Character.GetControlRotation();
		View.Yaw += FRotator::NormalizeAxis(Facing.Rotation().Yaw - View.Yaw) * Part;
		Character.GetController()->SetControlRotation(View);
	}
}

void UFPSMeleeComponent::PlaySwing() const
{
	const AFPSCharacter* Character = GetOperator();
	const FFPSBlade* Blade = GetMeans(Character);
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Character))
	{
		Anim->PlayWeaponAction(EFPSOperatorAction::Melee, FMath::Max(Duration, Blade ? Blade->Seconds : 0.0f));
	}
	if (SwingSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, SwingSound, Character->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f), 0.6f, 200.0f, 1500.0f,
			FMath::FRandRange(0.93f, 1.07f), EFPSAudioChannel::SFX);
	}
}

void UFPSMeleeComponent::MulticastSwing_Implementation()
{
	const AFPSCharacter* Character = GetOperator();
	if (Character && !Character->IsLocallyControlled() && GetNetMode() != NM_DedicatedServer)
	{
		PlaySwing();
	}
}

void UFPSMeleeComponent::ServerStrike_Implementation(FVector_NetQuantizeNormal Direction)
{
	const AFPSCharacter* Character = GetOperator();
	const FFPSBlade* Blade = GetMeans(Character);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Blade || Character->IsDead() || Now - LastServerStrike < Blade->Seconds * 0.8f)
	{
		return;
	}
	LastServerStrike = Now;
	MulticastSwing();
	Strike(FVector(Direction).GetSafeNormal());
}

AFPSCharacter* UFPSMeleeComponent::FindTarget(const FVector& Direction, float Reach) const
{
	const AFPSCharacter* Character = GetOperator();
	const FVector From = Character->GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
	AFPSCharacter* Best = nullptr;
	float BestDistance = Reach;
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		AFPSCharacter* Other = *It;
		if (Other == Character || Other->IsDead())
		{
			continue;
		}
		const EFPSPlayerTeam Team = GetTeam(Character);
		if (Team != EFPSPlayerTeam::None && Team == GetTeam(Other))
		{
			continue;
		}
		const FVector To = Other->GetActorLocation() - Character->GetActorLocation();
		const float Distance = To.Size2D();
		if (Distance >= BestDistance || FMath::Abs(To.Z) > 130.0f || FVector::DotProduct(To.GetSafeNormal2D(), Direction.GetSafeNormal2D()) < FrontAngle)
		{
			continue;
		}
		FHitResult Wall;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(Blade), false, Character);
		Params.AddIgnoredActor(Other);
		if (!GetWorld()->LineTraceSingleByChannel(Wall, From, Other->GetActorLocation() + FVector(0.0f, 0.0f, 30.0f), ECC_WorldStatic, Params))
		{
			Best = Other;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UFPSMeleeComponent::Strike(const FVector& Direction)
{
	AFPSCharacter* Character = GetOperator();
	const FFPSBlade* Blade = GetMeans(Character);
	AFPSCharacter* Victim = Held.IsValid() && !Held->IsDead() ? Held.Get() : FindTarget(Direction, Blade->Reach);
	Held.Reset();
	UFPSHealthComponent* Health = Victim ? Victim->GetHealthComponent() : nullptr;
	if (!Health)
	{
		return;
	}
	const FVector Forward = (Victim->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
	const bool bBehind = IsBehind(*Character, *Victim);

	FHitResult Hit(Victim, Victim->GetCapsuleComponent(), Victim->GetActorLocation() - Forward * 20.0f + FVector(0.0f, 0.0f, 30.0f), -Forward);
	Hit.TraceStart = Character->GetActorLocation();
	Hit.TraceEnd = Hit.ImpactPoint + Forward * 50.0f;
	if (bBehind)
	{
		Hit.BoneName = TEXT("head");  // past the plates
	}
	const float Shield = Health->GetCurrentShield();
	Health->ApplyDamage(bBehind ? Health->MaxHealth : Blade->Damage, Character, Hit);
	UE_LOG(LogTemp, Log, TEXT("[Melee] %s hits %s from %s: health %.0f, shield %.0f%s"), *Character->GetName(), *Victim->GetName(), bBehind ? TEXT("behind") : TEXT("the front"),
		Health->GetCurrentHealth(), Health->GetCurrentShield(), Health->IsDead() ? TEXT(", dead") : TEXT(""));
	if (Character->IsLocallyControlled())
	{
		Character->NotifyEnemyHit(Victim, Hit, false, Shield > 0.0f && Health->GetCurrentShield() <= 0.0f, Health->IsDead());
	}
	if (HitSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, HitSound, Hit.ImpactPoint, 0.8f, 200.0f, 1200.0f, FMath::FRandRange(0.94f, 1.06f), EFPSAudioChannel::SFX);
	}
}
