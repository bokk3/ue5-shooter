#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/Actor.h"
#include "Mission/FPSMissionActors.h"
#include "FPSMissionSetPieces.generated.h"

class AFPSCharacter;
class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Building blocks for mission levels: rooms with their own light and sound, doors, steam, rising water, sounds and a rolling
 * ship. A level script places them and names the mission events they react to ("Zone3", a zone's DoneEvent, or an event that
 * a door raises).
 *
 * In multiplayer every PC runs its own copy: AFPSMissionGameState sends the events with their time, and each piece works out
 * where it is by now. Only doors replicate, because people open and shut them at any moment.
 */
UCLASS(Abstract)
class NOBLEFERMI_API AFPSMissionSetPiece : public AActor
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

	/** What the piece does on an event. */
	virtual void OnMissionEvent(FName Event) {}

	/** Called for every event. The first ones come before the level has started, and are kept until it has. */
	void Hear(FName Event, float Age = 0.0f);

	/** Raises an event for the whole mission: guards, tagged level pieces and every set piece. */
	static void Raise(const UObject* Context, FName Event);

protected:
	/** Seconds since the event that OnMissionEvent is told about: more than 0 for who joined later. */
	float EventAge = 0.0f;

	/** What is left of a change that takes this long and started with the event. Never 0, so it still gets to its end. */
	float LeftOf(float Seconds) const { return FMath::Max(0.001f, Seconds - EventAge); }

private:
	struct FEarly
	{
		FName Event;
		float Age = 0.0f;
	};
	TArray<FEarly> Early;
	bool bStarted = false;
};

// ------------------------------------------------------------------------------------------------------------ rooms

/** The room looks different from this event on: lights out, red alarm light, steam. */
USTRUCT(BlueprintType)
struct FFPSMissionRoomChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName Event;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FFPSMissionMood Mood;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Seconds = 2.0f;
};

/**
 * A box with its own mood. While the camera is in it, AFPSMissionAtmosphere uses this mood instead of the one for the place
 * along X, so decks can lie above each other. Rooms keep the rain out and muffle sounds from other rooms.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionRoom : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionRoom();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	/** Half size (cm), in the actor's own axes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector Extent = FVector(500.0f, 500.0f, 200.0f);

	/** X in the mood is not used. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FFPSMissionMood Mood;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FFPSMissionRoomChange> Changes;

	/** The highest wins where rooms overlap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	int32 Priority = 0;

	/** Windows: the rain outside keeps falling while you are in here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bSeesOutside = false;

	/** Background sound while you are in here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TObjectPtr<USoundBase> Loop;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float LoopVolume = 0.6f;

	/** What is left of a sound that has to come through these walls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float ThroughWalls = 0.35f;

	bool Contains(const FVector& WorldPoint) const;
	const FFPSMissionMood& GetMood() const { return Live; }
	void SetHeard(bool bInHeard) { bHeard = bInHeard; }

	static AFPSMissionRoom* At(const UWorld* World, const FVector& WorldPoint);

private:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Audio;

	FFPSMissionMood Live;
	FFPSMissionMood From;
	FFPSMissionMood To;
	float ChangeSeconds = 0.0f;
	float ChangeLeft = 0.0f;
	float Heard = 0.0f;
	bool bHeard = false;
};

// ------------------------------------------------------------------------------------------------------------ doors

/**
 * A door that swings (or slides) on its hinge, the actor's origin; you go through it along the actor's X. Opened with [E], by
 * a guard, or by an event. Shut, it stops bullets and sight, and keeps the storm out of earshot.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionDoor : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionDoor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Leaf;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FRotator OpenRotation = FRotator(0.0f, 105.0f, 0.0f);

	/** For a sliding door or a hatch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector OpenOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float MoveSeconds = 1.5f;

	/** Shuts by itself after this long; 0 = stays open. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float CloseAfter = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bStartsOpen = false;

	/** Locked: not with [E] and not by guards, until UnlockEvent or OpenEvent. */
	UPROPERTY(Replicated, EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bLocked = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bGuardsOpen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName UnlockEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName OpenEvent;

	/** Shuts and locks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName CloseEvent;

	/** Raised the first time the door opens. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName RaiseWhenOpened;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString DoorName = TEXT("DOOR");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TObjectPtr<USoundBase> OpenSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TObjectPtr<USoundBase> CloseSound;

	/** For level scripts: the mesh, and where it hangs relative to the hinge. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void SetLeaf(UStaticMesh* Mesh, const FTransform& RelativeToHinge, UMaterialInterface* Material);

	void Use();
	void SetOpen(bool bInOpen);
	bool IsOpen() const { return bOpen; }
	const FVector& GetCenter() const { return Center; }

	/** Where someone standing here puts their hand. */
	FVector GetHandPoint(const FVector& From) const;
	FString GetPrompt() const;

	/** The door in front of this person, close enough to use. */
	static AFPSMissionDoor* FindUsable(const UWorld* World, const FVector& From, const FVector& Facing);

	/**
	 * The next point to walk to for someone who wants to get from one room to another, by the fewest doors; opens the door when
	 * they get there. Returns Goal itself in the same room, or when no door leads there.
	 */
	static FVector WayTo(const UWorld* World, const FVector& From, const FVector& Goal);

	/** 0..1: how open the doors around this point are; with bOutside only doors that lead out into the open. */
	static float OpenNear(const UWorld* World, const FVector& Point, bool bOutside);

private:
	void ApplyPose();
	void FindSides();

	UFUNCTION()
	void OnRep_Open();

	/** What lies in front (+X) and behind; null is out in the open. */
	TWeakObjectPtr<AFPSMissionRoom> Front;
	TWeakObjectPtr<AFPSMissionRoom> Back;

	FVector Center = FVector::ZeroVector;
	float Alpha = 0.0f;
	float OpenAge = 0.0f;

	UPROPERTY(ReplicatedUsing = OnRep_Open)
	bool bOpen = false;

	bool bPassable = false;
	bool bRaised = false;
	bool bLeadsOut = false;
	bool bSidesKnown = false;
};

// ------------------------------------------------------------------------------------------------------------ steam

/** A box that fills with steam: you and the guards can no longer see through it. */
UCLASS()
class NOBLEFERMI_API AFPSMissionSteam : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionSteam();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UInstancedStaticMeshComponent> Puffs;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector Extent = FVector(600.0f, 600.0f, 200.0f);

	/** None: steams from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StartEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StopEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float FillSeconds = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float ClearSeconds = 20.0f;

	/** How thick it gets, 0..1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float MaxDensity = 1.0f;

	/** Height fog density while the camera is in full steam. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float FogDensity = 2.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FLinearColor Color = FLinearColor(0.30f, 0.31f, 0.32f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	int32 NumPuffs = 28;

	/** Where it escapes (world); puffs start here. Empty: anywhere in the box. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FVector> Leaks;

	float GetDensity() const { return Density; }

	/** Steam has no light of its own: in a dark room it is dark too. */
	static float GetLight(float SkyLight) { return FMath::Clamp(SkyLight * 2.0f, 0.06f, 1.3f); }

	/** The thickest steam at this point, or null. */
	static const AFPSMissionSteam* At(const UWorld* World, const FVector& Point);

	/** No eye sees through this much steam. */
	static bool BlocksSight(const UWorld* World, const FVector& A, const FVector& B);

private:
	struct FPuff
	{
		FVector Position;
		FVector Velocity;
		float Age = 0.0f;
		float Life = 1.0f;
		float Size = 200.0f;
		float Seed = 0.0f;
	};
	void StartPuff(FPuff& Puff, bool bAnyAge) const;
	float LengthInside(const FVector& A, const FVector& B) const;

	TArray<FPuff> Flying;
	float Density = 0.0f;
	bool bOn = false;
	bool bReported = false;
};

// ------------------------------------------------------------------------------------------------------------ water

USTRUCT(BlueprintType)
struct FFPSMissionWaterLevel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName Event;

	/** Depth above the actor (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Depth = 80.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Seconds = 30.0f;
};

/**
 * Water that rises in a room; the actor stands on the floor. Wading slows everyone down and splashes, and loose things inside
 * it (actors tagged "Floats") come up with it. On a ship that lists, the surface stays level and the ship leans.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionWater : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionWater();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Surface;

	/** Half size of the surface (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector2D Extent = FVector2D(500.0f, 500.0f);

	/** Depth at the start; 0 = dry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Depth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FFPSMissionWaterLevel> Levels;

	/** How much of the ship's lean the surface shows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float LeanShare = 0.35f;

	/** How far waves lift and drop the surface (cm), and how hard they push whoever stands in it: 1 = a brisk walk. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Surge = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FVector2D Push = FVector2D::ZeroVector;

	/** Movement input from the waves at these feet, for the operator that this PC moves. */
	static FVector PushAt(const UWorld* World, const FVector& Feet);

	/** Water above this point (cm); 0 or less = dry. */
	static float DepthAt(const UWorld* World, const FVector& Point);

	/** 1 = dry ground, 0.45 = chest deep. */
	static float WadeSpeed(const UWorld* World, const FVector& Feet);

private:
	float HeightAt(const FVector& Point) const;

	struct FFloater
	{
		TWeakObjectPtr<AActor> Actor;
		FTransform Rest;
		float HalfHeight = 0.0f;
		float Phase = 0.0f;
	};
	TArray<FFloater> Floaters;
	float FromDepth = 0.0f;
	float ToDepth = 0.0f;
	float ChangeSeconds = 0.0f;
	float ChangeLeft = 0.0f;
	FVector2D Slope = FVector2D::ZeroVector;
};

// ------------------------------------------------------------------------------------------------------------ sound

/** A sound at a place: an engine, an alarm, a leak. Starts and stops on events, and is muffled by the walls of rooms. */
UCLASS()
class NOBLEFERMI_API AFPSMissionSound : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionSound();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UAudioComponent> Audio;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Volume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Pitch = 1.0f;

	/** Silent beyond this (cm); 0 = the same everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Radius = 3000.0f;

	/** None: plays from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StartEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StopEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float FadeSeconds = 0.4f;

	/** A tannoy: heard everywhere, walls or not. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bIgnoreWalls = false;

	/** What is being heard of it, before distance: 0 = not playing. */
	float GetLoudness() const;

private:
	float Muffle = 0.0f;
	bool bFirst = true;
};

// ------------------------------------------------------------------------------------------------------- rolling ship

USTRUCT(BlueprintType)
struct FFPSMissionShipChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName Event;

	/** Lasting lean to the right and to the bow (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float ListRoll = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float ListPitch = 0.0f;

	/** Swell on top of that (degrees to each side). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Roll = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Seconds = 10.0f;
};

/**
 * Makes a level feel like a ship in a swell. The floor stays level, so walking, guards and bullets work as anywhere; what moves
 * is the camera (a little), the sea, and everything loose. The actor's X points to the bow, its Z is sea level. Level pieces:
 *   "Sway"    hangs and swings from its highest point
 *   "Slides"  shifts over the table or floor
 *   "Horizon" the sea: tilts as a whole
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionShipMotion : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionShipMotion();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	/** Degrees to each side. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Roll = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Pitch = 1.3f;

	/** Seconds for one roll over and back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Period = 9.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<FFPSMissionShipChange> Changes;

	/** How much of the lean the camera shows; the rest is for the loose things. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float CameraShare = 0.4f;

	/** The hull groans at the end of a roll. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	TArray<TObjectPtr<USoundBase>> Creaks;

	/** True up, seen from the level (which stands still). */
	FVector GetTrueUp() const;
	float GetRoll() const { return Lean.X; }

	static const AFPSMissionShipMotion* Get(const UWorld* World);

private:
	/** What loose things do to stay upright in a ship that leans this much. */
	FQuat Upright(const FVector2D& Degrees) const;

	struct FLoose
	{
		TWeakObjectPtr<AActor> Actor;
		FTransform Rest;
		FVector Pivot = FVector::ZeroVector;
		FVector2D Angle = FVector2D::ZeroVector;  // swaying: degrees; sliding: cm
		FVector2D Speed = FVector2D::ZeroVector;
		float Tempo = 1.0f;
	};
	TArray<FLoose> Swaying;
	TArray<FLoose> Sliding;
	TArray<FLoose> Horizon;

	FVector2D Lean = FVector2D::ZeroVector;  // X: roll to the right, Y: pitch, bow down (degrees)
	FVector2D List = FVector2D::ZeroVector;
	FVector2D ListFrom = FVector2D::ZeroVector;
	FVector2D ListTo = FVector2D::ZeroVector;
	float RollFrom = 0.0f;
	float RollTo = 0.0f;
	float ChangeSeconds = 0.0f;
	float ChangeLeft = 0.0f;
	float Time = 0.0f;
	float LastRoll = 0.0f;
	float LastRollSpeed = 0.0f;
	float CreakCooldown = 4.0f;
	bool bCamera = false;
};

// -------------------------------------------------------------------------------------------------------------- finds

/**
 * Something to find and take with [E]: a part a zone needs (goal Collect), or one of the mission's hidden things. Taking it
 * raises FoundEvent, and that is also how every PC, and a saved checkpoint, knows that it is gone.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionFind : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionFind();
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Model;

	/** What it is, in capitals. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FString Label = TEXT("PART");

	/** The zone that needs it; below zero: an extra, to be found at any time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	int32 Zone = -1;

	/** Its own event, used by nothing else. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName FoundEvent;

	/** Gone once it is taken. Off: only a part of it is taken, and it stays. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	bool bVanishes = true;

	/**
	 * More than 0: not something to take but a target to work on, by holding [E] this long. A zone can have several, to be done in
	 * any order. It has no model of its own then; put the actor at chest height where the hands go.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	float UseSeconds = 0.0f;

	/** "PLACE THE CHARGE" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	FString Prompt;

	/** On the marker: "FUEL". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	FString MarkerText;

	/** More than 0: after that somebody has to stay near for this long, and only then is it done. It waits while nobody is. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	float StaySeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	float StayRadius = 700.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	FString StayPrompt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	FString StayText;

	/** Raised when the staying starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission|Target")
	FName StartEvent;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	bool IsTarget() const { return UseSeconds > 0.0f; }
	bool IsStaying() const { return bStaying && !bFound; }
	bool IsClockRunning() const { return Since >= 0.0; }

	/** Seconds done, of UseSeconds or of StaySeconds. */
	float GetSeconds() const;

	/** For level scripts. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void SetModel(UStaticMesh* Mesh, float Scale);

	bool IsFound() const { return bFound; }
	FVector GetMiddle() const;

	/** The one within reach that this operator looks at. Facing zero: any direction. */
	static AFPSMissionFind* FindUsable(const UWorld* World, const FVector& From, const FVector& Facing);

	/** How many this zone has, and how many of them are found. */
	static int32 Count(const UWorld* World, int32 ForZone, int32& OutFound);

private:
	/** Server: is somebody working on this target, and is it done? */
	void Work(float DeltaSeconds);

	bool bFound = false;

	/** The clock: running since this moment, or (below zero) standing still at Stopped seconds. */
	UPROPERTY(Replicated)
	double Since = -1.0;

	UPROPERTY(Replicated)
	float Stopped = 0.0f;

	UPROPERTY(Replicated)
	bool bStaying = false;

	float Worked = 0.0f;
};

// -------------------------------------------------------------------------------------------------------- searchlight

/**
 * A light on a mast that sweeps to and fro. A player who stays in the beam is called out: the guards around come and look, and
 * a moment later they know. Cover, steam and a shut door stop the beam. It looks along the actor's X, the beam starts at the
 * actor, and "pitch" is how far it looks down.
 */
UCLASS()
class NOBLEFERMI_API AFPSMissionSearchlight : public AFPSMissionSetPiece
{
	GENERATED_BODY()

public:
	AFPSMissionSearchlight();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnMissionEvent(FName Event) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<USceneComponent> Head;

	/** The lamp itself; only for show. Its front is +X. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<UStaticMeshComponent> Housing;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mission")
	TObjectPtr<class USpotLightComponent> Beam;

	/** Degrees to each side. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Sweep = 35.0f;

	/** There and back (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Period = 12.0f;

	/** Half the width of the beam (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Cone = 8.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Range = 4200.0f;

	/** In the beam for this long and they look your way; twice as long and it is a fight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float Patience = 0.7f;

	/** How far around you guards react (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	float CallRadius = 3000.0f;

	/** None: on from the start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StartEvent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
	FName StopEvent;

	/** For level scripts. */
	UFUNCTION(BlueprintCallable, Category = "Mission")
	void SetHousing(UStaticMesh* Mesh, float Scale);

private:
	bool Catches(const AFPSCharacter* Person) const;
	void Call(const FVector& Where, bool bFight) const;

	bool bOn = true;
	float Caught = 0.0f;  // seconds, on the server
	int32 Called = 0;     // 0 nobody, 1 they look, 2 they know
	float LookTimer = 0.0f;
};

/** Rolls the view with the ship. Only around the line of sight, so the crosshair keeps pointing at the same spot. */
UCLASS()
class NOBLEFERMI_API UFPSShipCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	virtual bool ModifyCamera(float DeltaTime, struct FMinimalViewInfo& InOutPOV) override;
};
