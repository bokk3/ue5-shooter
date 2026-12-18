#pragma once

#include "CoreMinimal.h"
#include "Multiplayer/FPSMultiplayerGameState.h"
#include "FPSMissionGameState.generated.h"

class AFPSCharacter;
class AFPSMissionZone;
struct FFPSLoadout;
class UFPSMissionWidget;

/** What the mission HUD shows to one player. Worked out from AFPSMissionGameState and that player's own operator. */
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
	FString MarkerText;
	TArray<TPair<FVector, FString>> MoreMarkers;  // the other targets of this zone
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
	// Somebody you bring along
	bool bHasCompanion = false;
	bool bCompanionDown = false;
	FVector CompanionPoint = FVector::ZeroVector;
	FString CompanionText;
	// What is being said now
	FString Speaker;
	FString Words;
	float WordsAge = 0.0f;
	float WordsSeconds = 0.0f;
};

/** Where the mission is. The texts and places belong to the zone in the level, which every PC has. */
USTRUCT()
struct FFPSMissionLeg
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Zone = -1;

	UPROPERTY()
	bool bGoalDone = false;

	/** Server time. */
	UPROPERTY()
	double EnteredAt = 0.0;

	UPROPERTY()
	double GoalDoneAt = 0.0;
};

/** Something that happened, and when: who joins later can work out where the water is by now. */
USTRUCT()
struct FFPSMissionEvent
{
	GENERATED_BODY()

	UPROPERTY()
	FName Name;

	UPROPERTY()
	double At = 0.0;
};

/**
 * The facts of a mission, the same on every PC. AFPSMissionGameMode, which exists on the server only, makes the rules and
 * writes them here; the HUD, the atmosphere and the set pieces read them here and nowhere else.
 *
 * It holds causes and not effects: an event with its time instead of a water level, the moment a goal was started instead of a
 * bar that fills. Each PC works out the rest with the server's clock.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionGameState : public AFPSMultiplayerGameState
{
	GENERATED_BODY()

public:
	static constexpr float InteractRange = 260.0f;

	/** Somebody took the first large gun, in a mission that starts with a pistol only. */
	static const FName ArmedEvent;

	/** Somebody took the sniper's rifle: from now on it is the second large gun. */
	static const FName SniperRifleEvent;

	/** You have the decoy from here on ([Q]). */
	static const FName DecoyEvent;
	static constexpr float CompanionRange = 900.0f;  // of the goal, for a goal that needs him

	/** The core learns one thing at a time: the decoy in mission five, trading places with it in mission seven. Who finished a mission has it there too. */
	bool AllowsDecoy() const;
	bool AllowsSwap() const;

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Integrated graphics only: switches off what costs a laptop its frame rate. The settings menu can put each back. */
	void ApplyLaptopBaseline() const;

	static AFPSMissionGameState* Get(const UObject* Context);

	// ---- Server: the rules write here
	void Start(float SecondsBefore = 0.0f, int32 KillsBefore = 0, int32 DeathsBefore = 0);
	void EnterZone(int32 Index);
	void FinishGoal();
	/** Seconds done of the goal of this zone. It only goes out when the clock starts, stops or falls back. */
	void SetGoalClock(float Seconds, bool bRunning);
	/** Age: seconds ago, for what happened before a saved checkpoint. */
	void RaiseEvent(FName Event, float Age = 0.0f);
	void SetAlarm(float Detection, bool bFight);
	void AddKill() { ++Kills; }
	void AddDeath() { ++Deaths; }
	void Win();

	// ---- Every PC
	int32 GetZoneIndex() const { return Leg.Zone; }
	bool IsGoalDone() const { return Leg.bGoalDone; }
	bool HasWon() const { return WonAt > 0.0; }
	int32 GetKills() const { return Kills; }
	int32 GetDeaths() const { return Deaths; }
	float GetElapsed() const;
	TArray<FName> GetEventNames() const;
	bool HasHappened(FName Event) const;

	/** What an operator carries now: the player's own choice from the menu, or what this mission allows. */
	FFPSLoadout GetLoadout() const;
	float GetGoalSeconds() const;

	/** 0 = nobody knows, 1 = open fight. Drives the music. */
	float GetTension() const;

	AFPSMissionZone* FindZone(int32 Index) const;

	/** This operator can work on the goal from here. */
	bool IsGoalInReach(const AFPSCharacter* Operator) const;

	FFPSMissionView GetView(const APlayerController* Viewer) const;

	/** The mission's own screen, once for each player on this PC. */
	void ShowScreen(APlayerController* Player);

	/** This PC's player had the light on when they died. */
	bool bLightWasOn = false;

private:
	UFUNCTION()
	void OnRep_Events();

	UFUNCTION()
	void OnRep_WonAt();

	double Now() const { return GetServerWorldTimeSeconds(); }

	/** Guards aside, everything that reacts to an event does so here, on each PC for itself. Returns how many pieces went away. */
	int32 Apply(FName Event, float Age);

	UPROPERTY(Replicated)
	FFPSMissionLeg Leg;

	UPROPERTY(ReplicatedUsing = OnRep_Events)
	TArray<FFPSMissionEvent> Events;

	UPROPERTY(Replicated)
	double StartedAt = 0.0;

	/** The goal's clock: running since this moment, or (below zero) standing still at GoalStopped seconds. */
	UPROPERTY(Replicated)
	double GoalSince = -1.0;

	UPROPERTY(Replicated)
	float GoalStopped = 0.0f;

	/** 0 to 50. */
	UPROPERTY(Replicated)
	uint8 DetectionStep = 0;

	UPROPERTY(Replicated)
	bool bInFight = false;

	/** 0: not yet. */
	UPROPERTY(ReplicatedUsing = OnRep_WonAt)
	double WonAt = 0.0;

	UPROPERTY(Replicated)
	int32 Kills = 0;

	UPROPERTY(Replicated)
	int32 Deaths = 0;

	int32 NumApplied = 0;  // of Events, on this PC

	/** The targets of a zone: which are left, and how far the one is that you work on. */
	void AddTargets(FFPSMissionView& View, const AFPSCharacter* Operator) const;
	void AddCompanion(FFPSMissionView& View, const AFPSCharacter* Operator) const;
	void AddWords(FFPSMissionView& View) const;

	/** Close to the goal of this zone, whether or not it can be done yet. */
	bool IsAtGoal(const AFPSCharacter* Operator) const;
	bool IsCompanionMissing() const;

	UPROPERTY(Transient)
	TObjectPtr<UFPSMissionWidget> Screen;
};
