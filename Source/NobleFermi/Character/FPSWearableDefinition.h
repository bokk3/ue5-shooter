#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "FPSWearableDefinition.generated.h"

class UStaticMesh;

/** Where a wearable goes on the operator. An operator wears at most one item per slot. */
UENUM(BlueprintType)
enum class EFPSWearableSlot : uint8
{
	Head,      // helmet, cap
	HeadTop,   // night vision on a helmet mount
	Eyes,      // goggles, shooting glasses
	Ears,      // headset
	Face,      // gas mask
	Torso,     // plate carrier, chest rig
	Back,      // backpack
	BackRadio, // radio on the back or the carrier
	KneeL,
	KneeR,
	ElbowL,
	ElbowR
};

/**
 * A piece of gear the operator can wear: a rigid mesh pinned to one bone. Created per item by
 * Scripts/create_wearables.py under /Game/NobleFermi/Wearables/DA_Wear_<Name>.
 *
 * Placement is relative to the bone, in a frame that is upright and faces the character's forward in the reference
 * pose (X forward, Y right, Z up, cm), so the numbers read like "2 cm forward, 9 cm up". Rotation corrects the
 * model's own axes. Tune live with -NFWear=<Name>:Forward,Right,Up,Yaw,Pitch,Roll,Scale and copy the result here.
 */
UCLASS(BlueprintType)
class NOBLEFERMI_API UFPSWearableDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Short name used on the command line (-NFWearSet, -NFWear), e.g. "Helmet_HighCut_Tan". */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable")
	FName WearableName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable")
	EFPSWearableSlot Slot = EFPSWearableSlot::Head;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable")
	TSoftObjectPtr<UStaticMesh> Mesh;

	/** Bone the item follows (SKM_UEFN_Mannequin names: head, spine_05, spine_03, pelvis, calf_l, lowerarm_r, ...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable|Fit")
	FName Bone = TEXT("head");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable|Fit")
	FTransform Placement;

	/** Slots this item can't be worn with (a cap rules out night vision, a gas mask rules out glasses). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable|Rules")
	TArray<EFPSWearableSlot> Excludes;

	/** Slot that must be filled for this item (night vision needs a helmet). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable|Rules")
	bool bRequiresSlot = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wearable|Rules", meta = (EditCondition = "bRequiresSlot"))
	EFPSWearableSlot RequiredSlot = EFPSWearableSlot::Head;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("Wearable"), GetFName());
	}
};
