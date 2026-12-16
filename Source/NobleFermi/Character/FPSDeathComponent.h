#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSDeathComponent.generated.h"

class AFPSCharacter;

/**
 * How the current operator (bUseSampleLocomotion) goes down: the death animation for the side the bullet came from, then a
 * ragdoll that keeps the speed of the run and the push of the bullet. The gun slips out of the hand and stays on the ground.
 *
 * The server decides who dies; the direction and the strength of the last hit replicate with that (UFPSHealthComponent). Every
 * PC works out the fall by itself, so bodies lie a little differently for each player. Nothing here is a game rule.
 */
UCLASS(ClassGroup = (Custom))
class NOBLEFERMI_API UFPSDeathComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSDeathComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Once, from HandleOnDeath: after movement and capsule are switched off. */
	void Begin(const FVector& Velocity, bool bOnFeet);

private:
	void CarryOn(AFPSCharacter& Char, float DeltaTime);
	void LetGo(AFPSCharacter& Char);
	void DropGun(AFPSCharacter& Char);

	float Elapsed = 0.0f;
	float LetGoAt = 0.0f;
	float DropGunAt = 0.0f;
	bool bGunDropped = false;
	FVector BodyVelocity = FVector::ZeroVector;
	FVector PushDirection = FVector::ZeroVector;  // away from the shooter
	float PushDamage = 0.0f;
};
