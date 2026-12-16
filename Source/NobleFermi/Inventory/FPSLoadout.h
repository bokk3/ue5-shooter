#pragma once

#include "CoreMinimal.h"
#include "FPSLoadout.generated.h"

class UFPSWeaponDataAsset;

/** What an operator can carry, at most: two large guns, a pistol, a blade, one frag and one flashbang. */
UENUM()
enum class EFPSLoadoutSlot : uint8
{
	Large1,
	Large2,
	Sidearm,
	Blade,
	Frag,
	Flash,
	Count UMETA(Hidden)
};

/** A blade's numbers; the weapon data only knows guns. */
struct FFPSBlade
{
	float Damage = 75.0f;   // from the front; from behind it always kills
	float Reach = 170.0f;   // cm
	float Seconds = 0.7f;   // one swing
};

/** Something you can pick in the loadout screen. Id is the weapon data asset without its DA_ prefix. */
struct FFPSLoadoutItem
{
	FName Id;
	EFPSLoadoutSlot Slot;  // Large1 also fits Large2
	const TCHAR* Kind;
	const TCHAR* GoodAt;
	FFPSBlade Blade;
};

/** One item per slot; an empty name is an empty slot. Guns always come with a full magazine and all their spare ammo. */
USTRUCT()
struct NOBLEFERMI_API FFPSLoadout
{
	GENERATED_BODY()

	static constexpr int32 NumSlots = (int32)EFPSLoadoutSlot::Count;
	static constexpr int32 MaxThrowables = 1;  // of each kind

	FFPSLoadout();

	UPROPERTY()
	TArray<FName> Items;

	FName Get(EFPSLoadoutSlot Slot) const;

	/** Puts an item in a slot. The gun from the other large slot changes places instead of being carried twice. */
	void Put(EFPSLoadoutSlot Slot, FName Id);

	/** Throws out what does not exist or does not fit, and makes sure there is at least one gun. */
	void Clean();

	static const TArray<FFPSLoadoutItem>& GetAllItems();
	static const FFPSLoadoutItem* Find(FName Id);
	static bool Fits(EFPSLoadoutSlot Slot, FName Id);
	static UFPSWeaponDataAsset* LoadData(FName Id);
};
