#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Radar/FPSRadarSubsystem.h"
#include "FPSCompanion.generated.h"

class AFPSCharacter;
class AFPSMissionCompanion;

UENUM()
enum class EFPSCompanionState : uint8
{
	Home,       // sits where he was put; nobody has spoken to him yet
	Following,
	Waiting,    // told to stay
	Down,       // hit too often: get him up before the time runs out
	Safe        // in the van
};

/**
 * Somebody you bring along. He walks where his leader walked, step by step, so he gets everywhere a player gets without a navigation
 * mesh: through doors, up stairs, over planks. He ducks when there is shooting, waits when he is told to ([H]), and comes after you
 * by himself when you are far away. People walk through him, so he never blocks a door.
 *
 * The server does the thinking. How he is doing replicates, and every PC shows it.
 */
UCLASS()
class NOBLEFERMI_API UFPSCompanionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSCompanionComponent();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	static constexpr float HelpRange = 190.0f;

	/** The one in this mission, or null. */
	static UFPSCompanionComponent* Find(const UWorld* World);

	// ---- Server
	void Setup(const AFPSMissionCompanion& Place);
	void Join(AFPSCharacter* NewLeader);
	void SetSafe();

	/** Told to wait, or to come along again with whoever says so. */
	void Call(AFPSCharacter* By);

	/** Everybody starts again from a checkpoint: he stands next to this player, on his feet. */
	void BringTo(AFPSCharacter* Player);

	// ---- Every PC
	EFPSCompanionState GetState() const { return State; }
	const FString& GetCompanionName() const { return CompanionName; }
	bool IsAlong() const { return State == EFPSCompanionState::Following || State == EFPSCompanionState::Waiting || State == EFPSCompanionState::Down; }
	bool IsDown() const { return State == EFPSCompanionState::Down; }
	bool IsNear(const FVector& Point, float Radius) const;

	/** This player is close enough to get him up. */
	bool CanBeHelpedBy(const AFPSCharacter* Player) const;

	/** 0..1 */
	float GetHelpProgress() const { return HelpStep / 100.0f; }

	/** For the marker above his head: his name, and what is the matter. */
	FString GetStatus() const;
	FVector GetMarkerPoint() const;
	AFPSCharacter* GetPerson() const;

private:
	UFUNCTION()
	void HandleDamage(float Damage, AActor* Attacker, const FHitResult& HitResult, bool bIsHeadshot, bool bShieldBroken);

	UFUNCTION()
	void HandlePing(const FFPSRadarPing& Ping);

	UFUNCTION()
	void OnRep_State();

	void SetState(EFPSCompanionState NewState);
	void Follow(AFPSCharacter& Person, float DeltaTime);
	void LieDown(float DeltaTime);
	void DropCrumbs(const AFPSCharacter& Lead);
	void TakeShortcut(const AFPSCharacter& Person, const FVector& LeaderAt);
	bool CanWalkStraight(const AFPSCharacter& Person, const FVector& To) const;
	bool IsSeen(const AFPSCharacter& Person) const;
	AFPSCharacter* FindLeader();

	UPROPERTY(ReplicatedUsing = OnRep_State)
	EFPSCompanionState State = EFPSCompanionState::Home;

	UPROPERTY(Replicated)
	FString CompanionName = TEXT("TOMÉ");

	/** Seconds left while he is down, and how far somebody is with helping him, in hundredths. */
	UPROPERTY(Replicated)
	uint8 SecondsLeft = 0;

	UPROPERTY(Replicated)
	uint8 HelpStep = 0;

	TWeakObjectPtr<AFPSCharacter> Leader;
	TArray<FVector> Crumbs;  // where the leader walked, oldest first
	float MaxStrength = 130.0f;
	float Strength = 130.0f;
	float BleedSeconds = 30.0f;
	float Bleeding = 0.0f;
	float Helped = 0.0f;
	float SinceHit = 100.0f;
	float DuckLeft = 0.0f;
	float ShortcutTimer = 0.0f;
	float StuckTimer = 0.0f;
	bool bResting = false;  // close enough to the leader
	bool bLying = false;    // what this PC shows
};

/** Where the companion is found, and which events bring him into the mission and out of it. */
UCLASS()
class NOBLEFERMI_API AFPSMissionCompanion : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionCompanion();
	virtual void OnMissionEvent(FName Event) override;

	/** He is there from this event on, sitting still. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName AppearEvent;

	/** He comes along. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName JoinEvent;

	/** He is safe, and gone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName SafeEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString CompanionName = TEXT("TOMÉ");

	/** Wearable names (DA_Wear_<Name>). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FString> Outfit;

	/** Damage before he goes down; a guard's bullet does 15. It comes back after a few quiet seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Strength = 130.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float BleedSeconds = 30.0f;

private:
	UFPSCompanionComponent* Bring();
	TWeakObjectPtr<AFPSCharacter> Person;
};
