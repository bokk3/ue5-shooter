#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "FPSDiveComponent.generated.h"

class AFPSCharacter;
class USoundBase;

/**
 * The dive of the current operator (bUseSampleLocomotion): through the air the way you press, flat on the ground, and up
 * again. UFPSCharacterMovementComponent throws the body; this is the direction, the pose and the sound.
 *
 * The pose is Lyra's dash for that direction with the whole body tipped over at the hips, head first. The aim is bent back by
 * the same angle (UFPSOperatorAnimInstance::BodyTilt), so the gun stays on the target in every direction.
 *
 * The player's own PC dives at once, the server checks and dives along, the others see it through a multicast. From there each
 * PC sees for itself when the body lands.
 */
UCLASS(ClassGroup = (Custom))
class NOBLEFERMI_API UFPSDiveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSDiveComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** On the player's own PC, in the direction of the movement keys. False when too tired, in the air or still getting up. */
	bool TryDive();

	/** From the jump until back on its feet. */
	bool IsDiving() const { return StartedAt >= 0.0; }

private:
	UFUNCTION(Server, Reliable)
	void ServerDive(FVector_NetQuantizeNormal Direction);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDive(FVector_NetQuantizeNormal Direction);

	bool CanDive(const AFPSCharacter& Char) const;
	void Show(const FVector& Direction);
	void Land(AFPSCharacter& Char);
	void Finish(AFPSCharacter& Char);
	void PoseBody(AFPSCharacter& Char) const;
	AFPSCharacter* GetOperator() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> LandSounds;

	FVector DiveDirection = FVector::ForwardVector;
	double StartedAt = -1.0;  // < 0: not diving
	double LandedAt = -1.0;   // < 0: still in the air
	float Tilt = 0.0f;        // degrees, 90 is flat
	float Down = 0.0f;        // 0: hips where they always are, 1: as low as the tilt allows
};
