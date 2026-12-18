#include "Inventory/FPSInventoryComponent.h"
#include "Weapons/FPSWeaponDataAsset.h"
#include "Weapons/FPSWeaponBase.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSMeleeComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

UFPSInventoryComponent::UFPSInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
	WeaponSlots.SetNum(BladeSlot + 1);
	Loadout.Items.Reset();
}

void UFPSInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSInventoryComponent, Loadout);
}

AFPSWeaponBase* UFPSInventoryComponent::SpawnWeapon(UClass* WeaponClass, FName Id)
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SpawnParams.Instigator = Cast<APawn>(GetOwner());
	AFPSWeaponBase* Weapon = GetWorld()->SpawnActor<AFPSWeaponBase>(WeaponClass ? WeaponClass : AFPSWeaponBase::StaticClass(), SpawnParams);
	if (Weapon)
	{
		Weapon->ApplyWeaponDataAsset(FFPSLoadout::LoadData(Id));
		Weapon->SetActorHiddenInGame(true);
	}
	return Weapon;
}

void UFPSInventoryComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!GetWorld() || !GetOwner()) return;

	if (HasLoadout())
	{
		OnRep_Loadout();  // it arrived before we began to play
		return;
	}
	WeaponSlots[0] = SpawnWeapon(DefaultPrimaryClass, TEXT("W01_NF98"));
	WeaponSlots[1] = SpawnWeapon(DefaultSecondaryClass, TEXT("W05_Apex9"));
	WeaponSlots[2] = SpawnWeapon(DefaultSidearmClass, TEXT("W06_Spectre45"));
	EquipSlot(0);
}

void UFPSInventoryComponent::UseLoadout(const FFPSLoadout& NewLoadout)
{
	if (!GetOwner()->HasAuthority())
	{
		ServerUseLoadout(NewLoadout);
		return;
	}
	Loadout = NewLoadout;
	Loadout.Clean();
	OnRep_Loadout();
	if (UFPSEquipmentComponent* Equipment = GetOwner()->FindComponentByClass<UFPSEquipmentComponent>())
	{
		// There is always room for one of each; an empty slot starts without.
		Equipment->SetCapacity(FFPSLoadout::MaxThrowables, FFPSLoadout::MaxThrowables);
		Equipment->ResupplyEquipment(Loadout.Get(EFPSLoadoutSlot::Frag).IsNone() ? -FFPSLoadout::MaxThrowables : 0,
			Loadout.Get(EFPSLoadoutSlot::Flash).IsNone() ? -FFPSLoadout::MaxThrowables : 0);
	}
}

void UFPSInventoryComponent::Disarm()
{
	ActiveWeapon = nullptr;
	for (TObjectPtr<AFPSWeaponBase>& Weapon : WeaponSlots)
	{
		if (IsValid(Weapon))
		{
			Weapon->Destroy();
		}
		Weapon = nullptr;
	}
}

void UFPSInventoryComponent::ServerUseLoadout_Implementation(const FFPSLoadout& NewLoadout)
{
	UseLoadout(NewLoadout);
}

void UFPSInventoryComponent::OnRep_Loadout()
{
	if (!HasLoadout() || !HasBegunPlay())
	{
		return;
	}
	ActiveWeapon = nullptr;
	for (TObjectPtr<AFPSWeaponBase>& Weapon : WeaponSlots)
	{
		if (IsValid(Weapon))
		{
			Weapon->Destroy();
		}
		Weapon = nullptr;
	}
	UClass* Classes[] = { DefaultPrimaryClass, DefaultSecondaryClass, DefaultSidearmClass, nullptr };
	FString Names;
	for (int32 Slot = 0; Slot < WeaponSlots.Num(); ++Slot)
	{
		// The first four loadout slots are the weapon slots.
		const FName Id = Loadout.Get((EFPSLoadoutSlot)Slot);
		WeaponSlots[Slot] = Id.IsNone() ? nullptr : SpawnWeapon(Classes[Slot], Id);
		Names += TEXT(" ") + Id.ToString();
	}
	UE_LOG(LogTemp, Log, TEXT("[Loadout] %s carries%s"), *GetOwner()->GetName(), *Names);

	// Also without a blade: then X hits with the gun.
	if (!GetOwner()->FindComponentByClass<UFPSMeleeComponent>())
	{
		// Made on every PC under the same name, so that its calls find each other.
		UFPSMeleeComponent* Melee = NewObject<UFPSMeleeComponent>(GetOwner(), TEXT("Melee"));
		Melee->SetNetAddressable();
		Melee->RegisterComponent();
	}
	for (int32 Slot = 0; Slot < WeaponSlots.Num() && !ActiveWeapon; ++Slot)
	{
		EquipSlot(Slot);
	}
}

void UFPSInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (TObjectPtr<AFPSWeaponBase>& Weapon : WeaponSlots)
	{
		if (Weapon && IsValid(Weapon))
		{
			Weapon->Destroy();
			Weapon = nullptr;
		}
	}
	ActiveWeapon = nullptr;

	Super::EndPlay(EndPlayReason);
}

void UFPSInventoryComponent::EquipSlot(int32 SlotIndex)
{
	if (!WeaponSlots.IsValidIndex(SlotIndex)) return;

	AFPSWeaponBase* TargetWeapon = WeaponSlots[SlotIndex];
	if (!TargetWeapon || TargetWeapon == ActiveWeapon) return;

	// Holster active weapon cleanly aborting any in-progress reload
	if (ActiveWeapon)
	{
		ActiveWeapon->StopFire();
		ActiveWeapon->AbortReload();
		ActiveWeapon->SetActorHiddenInGame(true);
	}

	// Unholster new weapon
	CurrentSlotIndex = SlotIndex;
	ActiveWeapon = TargetWeapon;
	ActiveWeapon->SetActorHiddenInGame(false);

	// Primary 3rd-person tactical weapon attachment: attach authoritatively to Character Root (Capsule)
	// so the weapon NEVER inherits 100x FBX bone scales or bone coordinate twists.
	// AFPSCharacter::Tick() pins the weapon position and aim orientation relative to hand_r every frame.
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (Char && Char->GetRootComponent())
	{
		ActiveWeapon->AttachToComponent(Char->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
		ActiveWeapon->SetActorHiddenInGame(false);
	}
	else
	{
		AFPSCharacter* FPSChar = Cast<AFPSCharacter>(GetOwner());
		if (FPSChar && FPSChar->FirstPersonCamera)
		{
			ActiveWeapon->AttachToComponent(FPSChar->FirstPersonCamera, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
			ActiveWeapon->SetActorRelativeLocation(ActiveWeapon->GetHipfireLocation());
			ActiveWeapon->SetActorRelativeRotation(ActiveWeapon->GetHipfireRotation());
		}
	}

	OnActiveWeaponChanged.Broadcast(ActiveWeapon);
}

void UFPSInventoryComponent::CycleNextWeapon()
{
	for (int32 i = 1; i <= WeaponSlots.Num(); ++i)
	{
		int32 NextSlot = (CurrentSlotIndex + i) % WeaponSlots.Num();
		if (WeaponSlots[NextSlot] && WeaponSlots[NextSlot] != ActiveWeapon)
		{
			EquipSlot(NextSlot);
			return;
		}
	}
}

void UFPSInventoryComponent::CyclePreviousWeapon()
{
	for (int32 i = 1; i <= WeaponSlots.Num(); ++i)
	{
		int32 PrevSlot = (CurrentSlotIndex - i + WeaponSlots.Num()) % WeaponSlots.Num();
		if (WeaponSlots[PrevSlot] && WeaponSlots[PrevSlot] != ActiveWeapon)
		{
			EquipSlot(PrevSlot);
			return;
		}
	}
}
