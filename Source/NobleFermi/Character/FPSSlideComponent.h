#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSSlideComponent.generated.h"

class AFPSCharacter;
class UInputAction;
class UInputComponent;
class USoundBase;

/**
 * Crouch while sprinting, for the current operator (bUseSampleLocomotion). It listens to the sample's own crouch key next to
 * the sample itself, which crouches as always: so a slide ends crouched, or running on when sprint is still held. Crouch
 * again stands up halfway. The gun stays usable all the way.
 *
 * The player's own PC slides at once, the server checks and slides along, the others see it through a multicast. Speed and
 * direction are UFPSCharacterMovementComponent's; this is the key, the animation and the sound.
 */
UCLASS(ClassGroup = (Custom))
class NOBLEFERMI_API UFPSSlideComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSSlideComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void BindInput(UInputComponent* Input);

	/** On the player's own PC. False when not sprinting. */
	bool TrySlide();

private:
	void OnCrouchPressed();

	UFUNCTION(Server, Reliable)
	void ServerSlide();

	/** The slide as the other players see it. bUp: on to its feet, not staying crouched. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastSlide(bool bStart, bool bUp);

	void ShowStart();
	void ShowEnd(bool bUp);
	bool IsSprintHeld() const;
	AFPSCharacter* GetOperator() const;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundBase>> SlideSounds;

	bool bMoving = false;      // this PC moves the slide: the player's own, or the server
	double LastStart = -10.0;
	double LoopAt = 0.0;       // when the first animation is done; 0: nothing to do
	double LetGoAt = 0.0;      // when the sample's locomotion takes over again; 0: nothing to do
};
