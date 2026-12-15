#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Radar/FPSRadarSubsystem.h"
#include "FPSGuardBrainComponent.generated.h"

class AFPSCharacter;
class AFPSMissionGuardSpawn;

UENUM(BlueprintType)
enum class EFPSGuardState : uint8
{
	Patrol,  // unaware: walks its points or stands guard
	Search,  // heard or half-saw something: walks to the spot and looks around
	Combat   // knows about the player
};

/**
 * Brain of a mission guard (server only). Sees in a cone with line of sight, hears gunfire and footsteps through
 * UFPSRadarSubsystem, warns nearby guards, and fights from around its post. Steers with short traces instead of a
 * navmesh, so it works on any level without baked data; patrol points must be walkable in a straight line.
 */
UCLASS()
class NOBLEFERMI_API UFPSGuardBrainComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSGuardBrainComponent();

	void Setup(const AFPSMissionGuardSpawn* Spawn);

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	EFPSGuardState GetState() const { return State; }

	/** 0..1: how close this guard is to recognising the player. */
	float GetDetection() const { return State == EFPSGuardState::Combat ? 1.0f : FMath::Min(Detection, 1.0f); }

	/** Another guard or an event reports the player at this position. */
	void Alert(const FVector& Where, bool bFight);

	/** Back to the post and calm (the player died and restarts at the checkpoint). */
	void ResetToPost();

	/** Set by the game mode: the player's light is on, which carries further at night. */
	static bool bPlayerLightOn;

private:
	UFUNCTION()
	void HandlePing(const FFPSRadarPing& Ping);

	UFUNCTION()
	void HandleDamage(float Damage, AActor* Attacker, const FHitResult& HitResult, bool bIsHeadshot, bool bShieldBroken);

	AFPSCharacter* GetGuard() const;
	AFPSCharacter* FindPlayer() const;
	void UpdateSenses(AFPSCharacter* Guard, AFPSCharacter* Player, float DeltaTime);
	bool CanSee(const AFPSCharacter* Guard, const AFPSCharacter* Player) const;
	void EnterCombat(bool bWarnOthers);
	void WarnOthers();
	void MoveTowards(AFPSCharacter* Guard, const FVector& Goal, float Speed, float DeltaTime);
	bool IsPathClear(const AFPSCharacter* Guard, const FVector& Direction, float Distance) const;
	void FaceTowards(AFPSCharacter* Guard, const FVector& Point, float Speed, float DeltaTime);
	void TickPatrol(AFPSCharacter* Guard, float DeltaTime);
	void TickSearch(AFPSCharacter* Guard, float DeltaTime);
	void TickCombat(AFPSCharacter* Guard, AFPSCharacter* Player, float DeltaTime);
	void StopShooting(AFPSCharacter* Guard);

	EFPSGuardState State = EFPSGuardState::Patrol;
	TArray<FVector> PatrolPoints;
	FVector Post = FVector::ZeroVector;
	FRotator PostFacing = FRotator::ZeroRotator;
	float SightRange = 2600.0f;
	float LeashRadius = 900.0f;
	bool bAssault = false;

	int32 PatrolIndex = 0;
	float WaitTimer = 0.0f;
	float StuckTimer = 0.0f;
	float SteerSign = 1.0f;
	float SteerTimer = 0.0f;

	float SenseTimer = 0.0f;
	float Detection = 0.0f;
	bool bSeesPlayer = false;
	float TimeSeen = 0.0f;
	float TimeUnseen = 100.0f;
	FVector LastKnown = FVector::ZeroVector;

	/** Seconds until this guard shouts to the others; a guard taken out before that stays silent. */
	float WarnTimer = -1.0f;

	bool bShooting = false;
	float ShootTimer = 0.0f;
	float ReactionTimer = 0.0f;
	float StrafeTimer = 0.0f;
	float StrafeSign = 1.0f;
	FVector AimError = FVector::ZeroVector;
	float AimErrorTimer = 0.0f;

	/** Guards shooting right now, shared so a whole squad doesn't hit at once. */
	static int32 NumShooting;
};
