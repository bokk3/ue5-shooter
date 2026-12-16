#include "Combat/FPSMeleeComponent.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Inventory/FPSLoadout.h"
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

	const FFPSBlade* GetBlade(const AFPSCharacter* Character)
	{
		const AFPSWeaponBase* Weapon = Character && Character->InventoryComponent ? Character->InventoryComponent->GetBlade() : nullptr;
		const FFPSLoadoutItem* Item = Weapon && Weapon->WeaponDataAsset ? FFPSLoadout::Find(FName(*Weapon->WeaponDataAsset->GetName().RightChop(3))) : nullptr;
		return Item ? &Item->Blade : nullptr;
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
	const APlayerController* PC = Character ? Cast<APlayerController>(Character->GetController()) : nullptr;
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
	const FFPSBlade* Blade = GetBlade(Character);
	const UFPSEquipmentComponent* Equipment = Character ? Character->GetEquipmentComponent() : nullptr;
	if (!Blade || IsSwinging() || Character->IsDead() || (Equipment && (Equipment->IsThrowInProgress() || Equipment->IsCookingFrag())))
	{
		return;
	}
	UFPSInventoryComponent* Inventory = Character->InventoryComponent;
	ReturnSlot = Inventory->GetActiveSlotIndex() == UFPSInventoryComponent::BladeSlot ? INDEX_NONE : Inventory->GetActiveSlotIndex();
	Character->StopADS();
	Inventory->EquipSlot(UFPSInventoryComponent::BladeSlot);
	Elapsed = 0.0f;
	Duration = Blade->Seconds;
	bStruck = false;
	PlaySwing();
}

void UFPSMeleeComponent::PlaySwing() const
{
	const AFPSCharacter* Character = GetOperator();
	const FFPSBlade* Blade = GetBlade(Character);
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Character))
	{
		Anim->PlayWeaponAction(EFPSOperatorAction::Melee, Blade ? Blade->Seconds : Duration);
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
	const FFPSBlade* Blade = GetBlade(Character);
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
	const FFPSBlade* Blade = GetBlade(Character);
	AFPSCharacter* Victim = FindTarget(Direction, Blade->Reach);
	UFPSHealthComponent* Health = Victim ? Victim->GetHealthComponent() : nullptr;
	if (!Health)
	{
		return;
	}
	const FVector Forward = (Victim->GetActorLocation() - Character->GetActorLocation()).GetSafeNormal2D();
	const bool bBehind = FVector::DotProduct(Victim->GetActorForwardVector(), Forward) > BehindAngle;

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
