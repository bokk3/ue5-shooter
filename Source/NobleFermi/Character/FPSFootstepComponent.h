#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSFootstepComponent.generated.h"

class AFPSCharacter;

/**
 * Footsteps of the current operator (bUseSampleLocomotion), heard when a foot lands. A foot on the ground stands still while
 * the body goes on, a foot in the air is faster than the body: that holds at every pace, on slopes and on stairs, and needs no
 * marks in the animations. When nobody sees the body its bones do not move, and the steps go by distance.
 *
 * AFPSCharacter::TriggerSurfaceFootstep does the sound for the surface and tells the guards.
 */
UCLASS(ClassGroup = (Custom))
class NOBLEFERMI_API UFPSFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSFootstepComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FFoot
	{
		FName Bone;
		FVector Last = FVector::ZeroVector;
		bool bSwinging = false;
	};

	/** True in the frame in which this foot comes to a stop on the ground. */
	bool HasLanded(FFoot& Foot, const AFPSCharacter& Char, float Speed, float DeltaTime) const;

	FFoot Feet[2];
	float SinceStep = 0.0f;  // seconds
	float Walked = 0.0f;     // cm since the last step
	float FallSpeed = 0.0f;
	bool bInAir = false;
};
