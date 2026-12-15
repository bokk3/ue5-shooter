#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/FPSProjectileBase.h"
#include "FPSEquipmentComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEquipmentCountChangedSignature, int32, LethalCount, int32, TacticalCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFragCookingTickSignature, float, CookTimeRemaining);

/**
 * AAA Tactical Equipment Component
 * Manages player lethal equipment (frag cooking, Semtex, throwing knife) and tactical gear (flashbangs, smoke),
 * including the 0.30s belt-grab / pin-pull release animation sync.
 */
UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class NOBLEFERMI_API UFPSEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSEquipmentComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(BlueprintAssignable, Category = "FPS Equipment|Events")
	FOnEquipmentCountChangedSignature OnEquipmentCountChanged;

	UPROPERTY(BlueprintAssignable, Category = "FPS Equipment|Events")
	FOnFragCookingTickSignature OnFragCookingTick;

	// Equipment Setup
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Equipment|Loadout")
	EFPSProjectileType EquippedLethal = EFPSProjectileType::FragGrenade;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Equipment|Loadout")
	EFPSProjectileType EquippedTactical = EFPSProjectileType::Flashbang;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Spawning")
	TSubclassOf<AFPSProjectileBase> ProjectileClass;

	// Player Input Actions
	UFUNCTION(BlueprintCallable, Category = "FPS Equipment|Actions")
	void StartCookingLethal();

	UFUNCTION(BlueprintCallable, Category = "FPS Equipment|Actions")
	void ReleaseAndThrowLethal();

	/** Holds the flashbang up (shows where it will land); ReleaseTactical throws it. */
	UFUNCTION(BlueprintCallable, Category = "FPS Equipment|Actions")
	void PrepareTactical();

	UFUNCTION(BlueprintCallable, Category = "FPS Equipment|Actions")
	void ReleaseTactical();

	UFUNCTION(BlueprintCallable, Category = "FPS Equipment|Actions")
	void ThrowTactical();

	/** How many of each fit, and fills up (a mission hands out more than a match). Server only. */
	void SetCapacity(int32 Lethals, int32 Tacticals);

	// Scavenger perk resupply
	UFUNCTION(BlueprintCallable, Category = "FPS Equipment|Actions")
	void ResupplyEquipment(int32 LethalsToAdd = 1, int32 TacticalsToAdd = 1);

	// Getters
	UFUNCTION(BlueprintPure, Category = "FPS Equipment|State")
	int32 GetLethalCount() const { return CurrentLethalCount; }

	UFUNCTION(BlueprintPure, Category = "FPS Equipment|State")
	int32 GetTacticalCount() const { return CurrentTacticalCount; }

	UFUNCTION(BlueprintPure, Category = "FPS Equipment|State")
	bool IsCookingFrag() const { return bIsCookingFrag; }

	UFUNCTION(BlueprintPure, Category = "FPS Equipment|State")
	float GetFragCookElapsed() const { return FragCookElapsed; }

	UFUNCTION(BlueprintPure, Category = "FPS Equipment|State")
	bool IsThrowInProgress() const { return bIsThrowInProgress; }

	/** Seconds of fuse left on the frag in the hand, or -1. */
	float GetCookRemaining() const { return bIsCookingFrag ? FMath::Max(0.0f, MaxFragFuseTime - FragCookElapsed) : -1.0f; }

	// Server RPCs
	UFUNCTION(Server, Reliable, WithValidation)
	void Server_ThrowLethal(FVector SpawnLocation, FVector LaunchVelocity, float CustomFuse);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_ThrowTactical(FVector SpawnLocation, FVector LaunchVelocity);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(ReplicatedUsing = OnRep_EquipmentCounts, VisibleInstanceOnly, Category = "FPS Equipment|State")
	int32 CurrentLethalCount = 2;

	UPROPERTY(ReplicatedUsing = OnRep_EquipmentCounts, VisibleInstanceOnly, Category = "FPS Equipment|State")
	int32 CurrentTacticalCount = 2;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	float MaxFragFuseTime = 4.0f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	float ThrowImpulseSpeed = 1700.0f;

	/** Degrees above the crosshair, less when you look up or down steeply. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	float ThrowLift = 9.0f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	float FlashbangFuse = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	int32 MaxLethals = 2;

	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	int32 MaxTacticals = 2;

	/** Time (seconds) from initiating throw to projectile release (0-25% belt grab, 25-45% pin pull, 55% release). */
	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	float BeltGrabReleaseDelay = 0.32f;

	/** Total duration of the procedural belt-grab throw animation. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS Equipment|Tuning")
	float TotalThrowAnimDuration = 0.80f;

	UFUNCTION()
	void OnRep_EquipmentCounts();

	/** The throw as the other players see it. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastThrow(bool bTactical);

	UPROPERTY()
	TObjectPtr<class USoundBase> PinSound;

	UPROPERTY()
	TObjectPtr<class USoundBase> TickSound;

private:
	bool bIsCookingFrag = false;
	bool bIsHoldingTactical = false;
	float FragCookElapsed = 0.0f;

	bool bIsThrowInProgress = false;
	float PendingLethalFuse = 4.0f;
	FTimerHandle PendingThrowReleaseTimer;
	FTimerHandle PendingThrowFinishTimer;

	/** Where a throw starts and how fast: from the right shoulder to where the crosshair points. */
	bool GetThrow(FVector& OutStart, FVector& OutVelocity) const;
	void StartThrow(bool bTactical);
	void PlayThrow(bool bTactical);
	void PlayHandSound(class USoundBase* Sound) const;
	void UpdateArc();
	void SpawnProjectile(EFPSProjectileType Type, const FVector& Start, const FVector& Velocity, float Fuse);
	void ExecuteDelayedLethalSpawn();
	void ExecuteDelayedTacticalSpawn();
	void ClearThrowInProgressFlag();
	void DetonateFragInHand();
};
