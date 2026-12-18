#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Multiplayer/FPSPlayerState.h"
#include "FPSFermiDecoyActor.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UCapsuleComponent;
class AFPSCharacter;
class AFPSFermiTimeBubble;

/**
 * "Fermi Echo" Acoustic Hologram Decoy & Quantum Phase-Swap Partner Actor
 * Deployed via [Q] key. Spawns an autonomous phosphor-green/cyan holographic clone
 * of its owner, with the same body, gear and gun, that sprints forward at 620 cm/s,
 * fires simulated unsuppressed bursts every 0.45s to bait enemy radar,
 * shatters with a bright cyan flash when hit to triangulate the shooter for 3.0s,
 * and executes mid-air Quantum Momentum Swapping on second [Q] tap.
 */
UCLASS()
class NOBLEFERMI_API AFPSFermiDecoyActor : public AActor
{
	GENERATED_BODY()

public:
	AFPSFermiDecoyActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fermi Echo|Components")
	TObjectPtr<UCapsuleComponent> DecoyCapsule;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fermi Echo|Components")
	TObjectPtr<USceneComponent> DecoyRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fermi Echo|Components")
	TObjectPtr<USkeletalMeshComponent> HologramMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Fermi Echo|Components")
	TObjectPtr<UStaticMeshComponent> BaseEmitterRing;

	/** Sprinting velocity of the autonomous hologram clone (cm/s) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Fermi Echo|Tuning")
	float DecoySprintSpeed = 620.0f;

	/** Active lifetime of the Fermi Echo decoy (seconds) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Fermi Echo|Tuning")
	float DecoyDuration = 4.0f;

	/** Interval between simulated unsuppressed gunfire radar bursts (seconds) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Fermi Echo|Tuning")
	float SimulatedFireInterval = 0.45f;

	void InitializeDecoy(const FVector& MoveDirection, EFPSPlayerTeam InSourceTeam);
	void SpawnSecondaryTimeBubble();

	UFUNCTION(BlueprintCallable, Category = "Fermi Echo|Combat")
	void OnDecoyHit(AActor* AttackerActor, const FVector& HitLocation);

	UFUNCTION(BlueprintPure, Category = "Fermi Echo|State")
	float GetRemainingLifetime() const { return FMath::Max(0.0f, DecoyDuration - ElapsedTime); }

	UFUNCTION(BlueprintPure, Category = "Fermi Echo|State")
	FVector GetSprintDirection() const { return SprintDirection; }

	UFUNCTION(BlueprintCallable, Category = "Fermi Echo|State")
	void SetSprintDirection(const FVector& NewDir);

private:
	FVector SprintDirection = FVector::ForwardVector;
	EFPSPlayerTeam SourceTeam = EFPSPlayerTeam::Bravo; // Broadcasts on opposite team if solo so local player also sees decoy radar test blips, or owner's team in MP
	float ElapsedTime = 0.0f;
	float FireBurstTimer = 0.0f;
	float DecoyFootstepTimer = 0.0f;
	bool bHasShattered = false;

	UPROPERTY()
	TObjectPtr<AFPSFermiTimeBubble> SecondaryBubble;

	void FireAcousticBurst();

	/** Looks like its owner does now, made of light. */
	void CopyLook(AFPSCharacter& Model);
	void RunInPlace();

	/** Loaded with the class, so that its shaders are ready before the first decoy. Made by import_mission_assets.py, step "hologram". */
	UPROPERTY()
	TObjectPtr<class UMaterialInterface> HologramMaterial;
};
