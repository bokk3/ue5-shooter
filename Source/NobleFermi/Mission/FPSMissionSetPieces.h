#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "GameFramework/Actor.h"
#include "Mission/FPSMissionActors.h"
#include "FPSMissionSetPieces.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Building blocks for mission levels: rooms with their own light and sound, doors, steam, rising water, sounds and a rolling
 * ship. A level script places them and names the mission events they react to ("Zone3", a zone's DoneEvent, or an event that
 * a door raises). Single player: nothing here is replicated.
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
	void Hear(FName Event);

	/** Raises an event for the whole mission: guards, tagged level pieces and every set piece. */
	static void Raise(const UObject* Context, FName Event);

private:
	TArray<FName> Early;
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
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mission")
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

	/** What lies in front (+X) and behind; null is out in the open. */
	TWeakObjectPtr<AFPSMissionRoom> Front;
	TWeakObjectPtr<AFPSMissionRoom> Back;

	FVector Center = FVector::ZeroVector;
	float Alpha = 0.0f;
	float OpenAge = 0.0f;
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

/** Rolls the view with the ship. Only around the line of sight, so the crosshair keeps pointing at the same spot. */
UCLASS()
class NOBLEFERMI_API UFPSShipCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	virtual bool ModifyCamera(float DeltaTime, struct FMinimalViewInfo& InOutPOV) override;
};
