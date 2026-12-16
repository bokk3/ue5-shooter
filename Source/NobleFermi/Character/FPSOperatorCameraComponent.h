#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSOperatorCameraComponent.generated.h"

class AFPSCharacter;
class UInputAction;
class UInputComponent;
class UInputMappingContext;

/** Where the camera hangs, seen from the operator's feet. */
USTRUCT(BlueprintType)
struct FFPSCameraFraming
{
	GENERATED_BODY()

	/** Distance behind the shoulder, in cm. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float ArmLength = 175.0f;

	/** To the side of the operator: the right, or the left after a shoulder swap. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float Side = 56.0f;

	/** Above the operator's feet, so the same whether the capsule stands or crouches. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float Height = 178.0f;

	FFPSCameraFraming() = default;
	FFPSCameraFraming(float InArmLength, float InSide, float InHeight) : ArmLength(InArmLength), Side(InSide), Height(InHeight) {}
};

/**
 * The over-the-shoulder camera of the current operator (bUseSampleLocomotion). One framing per stance, blended, so the
 * hands and the gun stay in the picture; closer in narrow passages; and kept out of walls. V looks over the other shoulder,
 * and it goes there by itself while a wall blocks the player's own side.
 *
 * It only drives the character's CameraBoom and FollowCamera, on the PC of the player who looks through them. Nothing here
 * is a game rule and nothing replicates: shots and throws start from wherever the camera is.
 *
 * Tuning without a build: -NFCam=Standing:175,56,178;Aiming:118,46,172;Narrow:125,38 (arm, side, height).
 */
UCLASS(ClassGroup = (Custom))
class NOBLEFERMI_API UFPSOperatorCameraComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSOperatorCameraComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** V and the thumb button of the mouse. */
	void BindInput(UInputComponent* Input);

	/** To the other shoulder than the one you see now. */
	void SwapShoulder();

	/** Called by the operator after it moved. Real time: a Fermi bubble does not slow the camera. */
	void UpdateCamera(float DeltaTime, bool bAiming);

	/** The next update jumps to its framing instead of blending (spawn, teleport). */
	void Snap() { bSnap = true; }

	/** After death: above the hips of the falling body. Expects the boom on the pelvis already. */
	void FollowBody();

	/** How far the camera is behind the shoulder right now, walls included. */
	float GetArmLength() const;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FFPSCameraFraming Standing = FFPSCameraFraming(175.0f, 56.0f, 178.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FFPSCameraFraming Sprinting = FFPSCameraFraming(195.0f, 50.0f, 170.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FFPSCameraFraming Crouching = FFPSCameraFraming(165.0f, 54.0f, 130.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FFPSCameraFraming Aiming = FFPSCameraFraming(125.0f, 52.0f, 170.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	FFPSCameraFraming CrouchAiming = FFPSCameraFraming(120.0f, 52.0f, 118.0f);

	/** In a passage the camera never hangs further away than this. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float NarrowArmLength = 125.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float NarrowSide = 38.0f;

	/** How far a shot pushes the camera back, as a multiple of how far it pushes the gun back (one to three cm). */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float ShotPush = 1.5f;

	/** Added to the player's own field of view at full sprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float SprintFOV = 5.0f;

private:
	FFPSCameraFraming WantedFraming(const AFPSCharacter& Char, bool bAiming, float& OutSprint) const;

	/** 0 in the open, 1 between walls about two metres apart. */
	float MeasureNarrow(const AFPSCharacter& Char, const FVector& Chest, const FVector& Right) const;

	/** How good the view is from a point to the side (Side: the full way), and which part of that way is best. At most 1.4, near 0 against a wall. */
	float ScoreSide(const FVector& Chest, const FVector& Above, const FVector& Side, const FVector& Back, const FCollisionQueryParams& Params, float& OutPart) const;

	void RemoveKeys();

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ShoulderAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> ShoulderKeys;

	FFPSCameraFraming Current;
	/** Over the other shoulder than the player chose, because of a wall. */
	bool bAvoidingWall = false;
	float SwapTimer = 0.0f;     // how long the reason to change has lasted; below zero: not yet, the player just chose
	float ShoulderWay = 1.0f;   // 1 right, -1 left, and in between while it moves over
	float Narrow = 0.0f;
	/** How far to the side, as part of the framing's Side: less when a wall leaves no room behind the full shoulder. */
	float SidePart = 1.0f;
	/** How much of the way to the shoulder point, and of the arm behind it, is free. Shrinks at once, grows back slowly. */
	float ShoulderFree = 1.0f;
	float ArmFree = 1.0f;
	/** Smooths stairs and kerbs, which move the capsule in one frame. */
	float StepLag = 0.0f;
	float ClimbSpeed = 0.0f;  // up or down on foot, cm/s, averaged over a few steps
	float LastFeetZ = 0.0f;
	bool bSnap = true;
	TWeakObjectPtr<const AActor> LastBlocker;  // for the log: one line per thing in the way
};
