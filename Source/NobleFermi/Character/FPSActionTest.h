#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputActionValue.h"
#include "FPSActionTest.generated.h"

class AFPSCharacter;
class ACameraActor;
class UInputAction;

/**
 * The picture test for the basic actions (-NFActionTest on L_Range).
 *
 * Plays every action of section 4 of the roadmap on the local player, one after the other, from the same start spot. Each
 * action gets five moments; at each one it takes a picture from the player's camera and, one frame later, one from a
 * camera beside the operator. Keys the sample owns (move, sprint, crouch, jump) are pressed through Enhanced Input, the way
 * the player presses them; V goes in as a raw key. So a picture shows what the player would get, not what a function
 * would do if something called it.
 *
 * Pictures: Saved/Screenshots/ActionTest/<label>/<action>_<n>_player.png and _side.png. -NFActionLabel=<label> names the
 * run (default "latest"); -NFActionOnly=<a>+<b> runs only those actions. Scripts/test_actions.ps1 runs it and builds the
 * sheets with Scripts/make_action_sheet.py.
 *
 * A test tool: local only, nothing here is replicated.
 */
UCLASS(NotPlaceable, Transient)
class NOBLEFERMI_API AFPSActionTest : public AActor
{
	GENERATED_BODY()

public:
	AFPSActionTest();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Seconds after BeginPlay before the first action: the operator and its animation blueprint need to settle. */
	float StartDelay = 8.0f;

private:
	struct FTimed
	{
		float Time;
		TFunction<void(AFPSCharacter&)> Do;
	};

	struct FAction
	{
		FString Name;
		/** Where it starts: the range's spawn faces the targets; "open" is free floor; a function can pick its own. */
		TFunction<FTransform(AFPSCharacter&)> Start;
		TArray<FTimed> Events;
		/** Called every tick while the action runs, with its clock (to jump at the right distance). */
		TFunction<void(AFPSCharacter&, float)> Each;
		TArray<float> Frames;
		float Duration = 2.5f;
	};

	void BuildActions();
	AFPSCharacter* Player() const;
	void ResetPlayer(AFPSCharacter& Char, const FTransform& Where);
	void ReleaseEverything(AFPSCharacter& Char);
	void FinishAction(AFPSCharacter& Char);
	void Log(const AFPSCharacter& Char, const TCHAR* What) const;

	/** Enhanced Input, as the player's keys would. */
	void Hold(const UInputAction* Action, FInputActionValue Value);
	void Release(const UInputAction* Action);
	void Press(const UInputAction* Action);
	void PressKey(FKey Key);

	FVector SideCameraLocation(const AFPSCharacter& Char) const;

	/** A narrow passage around that spot, along X: L_Range has no room smaller than seven metres. Gone after the action. */
	void BuildCorridor(const FVector& Stand);

	/** A staircase down along X, from a landing. Returns where to stand on that landing. Gone after the action as well. */
	FVector BuildStairs(const FVector& Foot);

	void AddBlock(const FVector& Centre, const FVector& Size);

	TArray<FAction> Actions;
	int32 Current = -1;
	float Clock = 0.0f;
	float Settle = 0.0f;
	int32 NextEvent = 0;
	int32 NextFrame = 0;
	int32 CaptureStep = 0;  // 0: none; 1: player picture taken, side next; 2: side taken, back next
	FVector SideDirection = FVector::RightVector;
	FTransform SpawnSpot;
	FString ShotDir;
	TSet<FString> Only;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> SideCamera;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AActor>> Corridor;

	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> SprintAction;

	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> JumpAction;

	TArray<const UInputAction*> Held;
	TWeakObjectPtr<AFPSCharacter> LastChar;
};
