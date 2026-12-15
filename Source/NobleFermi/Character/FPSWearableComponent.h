#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/TimerHandle.h"
#include "Character/FPSWearableDefinition.h"
#include "FPSWearableComponent.generated.h"

class UStaticMeshComponent;
class USkeletalMeshComponent;

/**
 * The gear an operator wears. The server owns the list (Worn) and replicates it; every machine attaches one static
 * mesh per item to the item's bone on the body mesh.
 *
 * What gets worn, in order of precedence:
 *  - -NFWearSet=Name1,Name2,... on the command line (the owning client sends it to the server), for fitting and tests
 *  - DefaultWearables on the character
 *
 * Fitting: -NFWear=Name:F,R,U,Yaw,Pitch,Roll,Scale[;Name2:...] overrides an item's placement on this machine, and
 * -NFWearShots[=Delay] captures the operator from several angles to Saved/Screenshots/WearFit and exits.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class NOBLEFERMI_API UFPSWearableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSWearableComponent();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Replaces what the operator wears (server only). Invalid combinations are cleaned up; see SanitizeSet. */
	void SetWorn(const TArray<UFPSWearableDefinition*>& Items);

	/** Re-attaches every worn item to the body mesh. Call after the body mesh changes (sample locomotion setup, redeploy). */
	UFUNCTION(BlueprintCallable, Category = "Wearables")
	void RefreshAttachments();

	UFUNCTION(BlueprintPure, Category = "Wearables")
	bool IsSlotWorn(EFPSWearableSlot Slot) const;

	UFUNCTION(BlueprintPure, Category = "Wearables")
	int32 GetNumAttached() const;

	/** Gear worn when nothing else is chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wearables")
	TArray<TSoftObjectPtr<UFPSWearableDefinition>> DefaultWearables;

	/** Finds DA_Wear_<Name> under /Game/NobleFermi/Wearables. */
	static UFPSWearableDefinition* FindDefinition(const FString& Name);

	/**
	 * Turns a placement in the character frame (relative to the bone, upright, facing the character's forward in the
	 * reference pose) into a transform relative to the bone itself.
	 */
	static bool PlacementToBoneSpace(const USkeletalMeshComponent* Body, FName Bone, const FTransform& Placement, FTransform& OutOnBone);

	/** Drops items that break the slot rules: one per slot, exclusions, required slots. Keeps the first of a conflict. */
	static TArray<UFPSWearableDefinition*> SanitizeSet(const TArray<UFPSWearableDefinition*>& Items);

private:
	UFUNCTION(Server, Reliable)
	void ServerSetWorn(const TArray<UFPSWearableDefinition*>& Items);

	UFUNCTION()
	void OnRep_Worn();

	USkeletalMeshComponent* GetBodyMesh() const;
	FTransform GetPlacement(const UFPSWearableDefinition* Item) const;
	void RunFittingShots();

	UPROPERTY(ReplicatedUsing = OnRep_Worn)
	TArray<TObjectPtr<UFPSWearableDefinition>> Worn;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Attached;

	FTimerHandle LocalSetupTimer;
	int32 LocalSetupChecks = 0;
};
