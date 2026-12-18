#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/FPSLoadout.h"
#include "FPSInventoryComponent.generated.h"

class AFPSWeaponBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnActiveWeaponChangedSignature, AFPSWeaponBase*, NewWeapon);

/**
 * AAA FPS Loadout & Inventory Component
 * Manages active weapon slots, holster/draw transitions, and reserve ammo pools.
 * Slots: two large guns, a pistol and a blade. Bots and test levels get three fixed guns; UseLoadout gives a player what the
 * loadout screen chose. The server owns the loadout, every PC spawns its own copies of the weapons from it.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class NOBLEFERMI_API UFPSInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSInventoryComponent();

	static constexpr int32 BladeSlot = 3;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Replaces everything you carry, with full ammo. Call it for your own character, or on the server. */
	void UseLoadout(const FFPSLoadout& NewLoadout);

	/** Server: nothing in the hands at all. A loadout always has at least a pistol. */
	void Disarm();

	bool HasLoadout() const { return Loadout.Items.Num() > 0; }

	AFPSWeaponBase* GetWeapon(int32 SlotIndex) const { return WeaponSlots.IsValidIndex(SlotIndex) ? WeaponSlots[SlotIndex].Get() : nullptr; }
	AFPSWeaponBase* GetBlade() const { return GetWeapon(BladeSlot); }
	int32 GetNumSlots() const { return WeaponSlots.Num(); }

	/** What the loadout put in a weapon slot. */
	FName GetItem(int32 SlotIndex) const { return Loadout.Get((EFPSLoadoutSlot)SlotIndex); }

	UPROPERTY(BlueprintAssignable, Category = "FPS Inventory|Events")
	FOnActiveWeaponChangedSignature OnActiveWeaponChanged;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Inventory|Loadout")
	TSubclassOf<AFPSWeaponBase> DefaultPrimaryClass;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Inventory|Loadout")
	TSubclassOf<AFPSWeaponBase> DefaultSecondaryClass;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Inventory|Loadout")
	TSubclassOf<AFPSWeaponBase> DefaultSidearmClass;

	UFUNCTION(BlueprintCallable, Category = "FPS Inventory")
	void EquipSlot(int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "FPS Inventory")
	void CycleNextWeapon();

	UFUNCTION(BlueprintCallable, Category = "FPS Inventory")
	void CyclePreviousWeapon();

	UFUNCTION(BlueprintPure, Category = "FPS Inventory")
	AFPSWeaponBase* GetActiveWeapon() const { return ActiveWeapon; }

	UFUNCTION(BlueprintPure, Category = "FPS Inventory")
	AFPSWeaponBase* GetPrimaryWeapon() const { return WeaponSlots.IsValidIndex(0) ? WeaponSlots[0].Get() : nullptr; }

	UFUNCTION(BlueprintPure, Category = "FPS Inventory")
	AFPSWeaponBase* GetSecondaryWeapon() const { return WeaponSlots.IsValidIndex(1) ? WeaponSlots[1].Get() : nullptr; }

	UFUNCTION(BlueprintPure, Category = "FPS Inventory")
	AFPSWeaponBase* GetSidearmWeapon() const { return WeaponSlots.IsValidIndex(2) ? WeaponSlots[2].Get() : nullptr; }

	UFUNCTION(BlueprintPure, Category = "FPS Inventory")
	int32 GetActiveSlotIndex() const { return CurrentSlotIndex; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION(Server, Reliable)
	void ServerUseLoadout(const FFPSLoadout& NewLoadout);

	UFUNCTION()
	void OnRep_Loadout();

	AFPSWeaponBase* SpawnWeapon(UClass* WeaponClass, FName Id);

	/** Empty until UseLoadout. */
	UPROPERTY(ReplicatedUsing = OnRep_Loadout)
	FFPSLoadout Loadout;

	UPROPERTY()
	TArray<TObjectPtr<AFPSWeaponBase>> WeaponSlots;

	UPROPERTY()
	TObjectPtr<AFPSWeaponBase> ActiveWeapon;

	int32 CurrentSlotIndex = 0;
};
