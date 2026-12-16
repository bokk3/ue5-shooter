#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSOperatorCameraComponent.generated.h"

class AFPSCharacter;

/** Where the camera hangs, seen from the operator's feet. */
USTRUCT(BlueprintType)
struct FFPSCameraFraming
{
	GENERATED_BODY()

	/** Distance behind the shoulder, in cm. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float ArmLength = 175.0f;

	/** To the right of the operator. */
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
 * hands and the gun stay in the picture; closer in narrow passages; and kept out of walls.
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

	/** Added to the player's own field of view at full sprint. */
	UPROPERTY(EditDefaultsOnly, Category = "Camera")
	float SprintFOV = 5.0f;

private:
	FFPSCameraFraming WantedFraming(const AFPSCharacter& Char, bool bAiming, float& OutSprint) const;

	/** 0 in the open, 1 between walls about two metres apart. */
	float MeasureNarrow(const AFPSCharacter& Char, const FVector& Chest, const FVector& Right) const;

	FFPSCameraFraming Current;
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
