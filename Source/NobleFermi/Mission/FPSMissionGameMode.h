#pragma once

#include "CoreMinimal.h"
#include "Multiplayer/FPSMultiplayerGameMode.h"
#include "FPSMissionGameMode.generated.h"

class AFPSMissionAtmosphere;
class AFPSMissionGuardSpawn;
class AFPSMissionRoute;
class AFPSMissionZone;
class UFPSMissionWidget;
class USpotLightComponent;

/** What the mission HUD shows; rebuilt by the game mode every tick. */
struct FFPSMissionView
{
	FString AreaName;
	FString Objective;
	FString Toast;
	FString GoalPrompt;
	FString UsePrompt;  // a door in reach
	FString StayText;
	FString Title;
	FString Subtitle;
	FVector Marker = FVector::ZeroVector;
	bool bHasMarker = false;
	bool bMarkerIsGoal = false;
	float AreaAge = 100.0f;
	float ObjectiveAge = 100.0f;
	float ToastAge = 100.0f;
	float MissionAge = 0.0f;
	float Detection = 0.0f;
	bool bInFight = false;
	float GoalProgress = -1.0f;   // < 0: no goal in reach
	float HoldRemaining = -1.0f;  // < 0: no countdown
	bool bHoldPaused = false;
	bool bPlayerDead = false;
	bool bWon = false;
	float WonAge = 0.0f;
	int32 Kills = 0;
	int32 Deaths = 0;
	float ElapsedSeconds = 0.0f;
};

/**
 * Single-player mission on a hand-built level: zones in order (checkpoints, objectives, goals), guards that spawn on
 * mission events, and a win screen. The level supplies AFPSMissionZone, AFPSMissionGuardSpawn, AFPSMissionAtmosphere and
 * PlayerStarts tagged Checkpoint<Index>. Operator, weapons and HUD come from the multiplayer game mode.
 *
 * Keys on top of the operator's own: E interact, F flashlight, N night vision.
 *
 * Tests: -NFMissionTour photographs every CameraActor in the level (in label order) and exits; -NFMissionPlay walks the AFPSMissionRoute, fights the
 * guards and finishes the mission by itself, logging [MissionPlay] lines, then exits. -NFMissionZone=N starts at zone N.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionGameMode : public AFPSMultiplayerGameMode
{
	GENERATED_BODY()

public:
	AFPSMissionGameMode();

	virtual void BeginPlay() override;

	/** Integrated graphics only: switches off what costs a laptop its frame rate. The settings menu can put each back. */
	void ApplyLaptopBaseline();

	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	virtual void NotifyPlayerKilled(AController* Killer, AController* Victim, const FString& WeaponName, bool bIsHeadshot) override;
	virtual void HandleBotKilled(AFPSCharacter* DeadBot, AActor* KillerActor) override;
	virtual void SpawnInitialTacticalBots() override {}

	const FFPSMissionView& GetView() const { return View; }

	/** Wakes guards, level pieces (tags Remove: and Show:) and set pieces that wait for this event. */
	void RaiseEvent(FName Event);

private:
	void EnterZone(int32 NewZone);
	void SpawnGuard(const AFPSMissionGuardSpawn* Spawn);
	void UpdatePlayer(float DeltaSeconds);
	void UpdateGoal(float DeltaSeconds);
	void UpdateGuards(float DeltaSeconds);
	void ShowToast(const FString& Text);
	void SetObjective(const FString& Text);
	void Win();
	AFPSMissionZone* FindZone(int32 Index) const;
	AFPSCharacter* GetPlayer() const;

	void TickTour(float DeltaSeconds);
	void TickAutoPlay(float DeltaSeconds);

	UPROPERTY(Transient)
	TArray<TObjectPtr<AFPSMissionZone>> Zones;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AFPSMissionGuardSpawn>> GuardSpawns;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AFPSCharacter>> Guards;

	UPROPERTY(Transient)
	TObjectPtr<AFPSMissionAtmosphere> Atmosphere;

	UPROPERTY(Transient)
	TObjectPtr<AFPSMissionRoute> Route;

	UPROPERTY(Transient)
	TObjectPtr<UFPSMissionWidget> Widget;

	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Flashlight;

	struct FPendingSpawn
	{
		TWeakObjectPtr<const AFPSMissionGuardSpawn> Spawn;
		float Delay = 0.0f;
	};
	TArray<FPendingSpawn> PendingSpawns;

	struct FCorpse
	{
		TWeakObjectPtr<AFPSCharacter> Body;
		float Age = 0.0f;
		bool bLooted = false;
	};
	TArray<FCorpse> Corpses;

	FFPSMissionView View;
	int32 CurrentZone = -1;
	bool bGoalDone = false;
	float GoalTimer = 0.0f;
	float HealDelay = 0.0f;
	float LastHealth = 100.0f;
	bool bFlashlightOn = false;
	float SpawnCooldown = 0.0f;

	// Tour and automatic playthrough
	bool bTour = false;
	bool bAutoPlay = false;
	int32 TestStep = 0;
	int32 TestFrames = 0;
	float TestWait = 0.0f;
	bool bTestShot = false;
	FName TestLate;
	int32 TestDeaths = 0;
	int32 TestBursts = 0;
	float TestNadeTimer = 0.0f;
	float TestNadeYaw = 0.0f;
	int32 TestNadeShots = 0;
	bool bTestFlash = false;
	float TestTimer = 0.0f;
	float StuckTimer = 0.0f;
	float ShotTimer = 0.0f;
	int32 RouteIndex = 0;
	FVector LastPosition = FVector::ZeroVector;
	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> TourCameras;
};
