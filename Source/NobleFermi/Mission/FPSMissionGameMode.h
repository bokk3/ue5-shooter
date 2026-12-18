#pragma once

#include "CoreMinimal.h"
#include "Multiplayer/FPSMultiplayerGameMode.h"
#include "FPSMissionGameMode.generated.h"

class AFPSMissionAtmosphere;
class AFPSMissionCompanion;
class AFPSMissionGuardSpawn;
class AFPSMissionRoute;
class AFPSMissionZone;
class AFPSMissionGameState;

/**
 * The rules of a mission on a hand-built level: zones in order (checkpoints, objectives, goals), guards that spawn on
 * mission events, and winning. One player or more. What everyone has to know goes into AFPSMissionGameState; keys, the light
 * and healing are in UFPSMissionPlayerComponent. The level supplies AFPSMissionZone, AFPSMissionGuardSpawn, AFPSMissionAtmosphere and
 * PlayerStarts tagged Checkpoint<Index>. Operator, weapons and HUD come from the multiplayer game mode.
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

	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation) override;
	virtual void NotifyPlayerKilled(AController* Killer, AController* Victim, const FString& WeaponName, bool bIsHeadshot) override;
	virtual void HandleBotKilled(AFPSCharacter* DeadBot, AActor* KillerActor) override;
	virtual void SpawnInitialTacticalBots() override {}

	/** Wakes guards, level pieces (tags Remove: and Show:) and set pieces that wait for this event. */
	void RaiseEvent(FName Event);

	/** Somebody to bring along, standing at this place and waiting to be spoken to. */
	AFPSCharacter* SpawnCompanion(const AFPSMissionCompanion& Place);

	/** Everybody who lives goes back to the last checkpoint, and the guards calm down. */
	void BackToCheckpoint(const FString& Why);

private:
	void CalmGuards();

	void EnterZone(int32 NewZone);

	/** Goes on from the checkpoint in the save game. False when there is none for this mission. */
	bool ContinueFromSave();
	void SaveCheckpoint(const AFPSMissionZone& Zone) const;
	void SpawnGuard(const AFPSMissionGuardSpawn* Spawn);
	void UpdatePlayers(float DeltaSeconds);
	void UpdateGoal(float DeltaSeconds);
	void UpdateGuards(float DeltaSeconds);
	void Win();
	AFPSMissionZone* FindZone(int32 Index) const;
	AFPSMissionGameState* GetFacts() const;
	TArray<AFPSCharacter*> GetLivingPlayers() const;

	/** The one player of the automatic tests. Rules ask GetLivingPlayers. */
	AFPSCharacter* GetTestPlayer() const;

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
		bool bSniper = false;
	};
	TArray<FCorpse> Corpses;

	int32 CurrentZone = -1;
	bool bGoalDone = false;
	float GoalTimer = 0.0f;
	TSet<TWeakObjectPtr<AActor>> AnnouncedTargets;
	int32 FoundBefore = -1;  // of a zone with targets: each one that is done is a checkpoint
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
