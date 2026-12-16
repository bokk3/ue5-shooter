#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "FPSMeleeComponent.generated.h"

class AFPSCharacter;

/**
 * The blade. X swings it from whatever is in your hands and goes back to that; with the blade already drawn, fire swings it.
 * From behind it kills in one hit, and it makes no shot for guards to hear. UFPSInventoryComponent adds this to everyone who
 * gets a blade. The player's own PC plays the swing, the server decides what it hits.
 */
UCLASS()
class NOBLEFERMI_API UFPSMeleeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSMeleeComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void Swing();

	bool IsSwinging() const { return Elapsed >= 0.0f; }

private:
	UFUNCTION(Server, Reliable)
	void ServerStrike(FVector_NetQuantizeNormal Direction);

	/** The swing as the other players see it. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSwing();

	void PlaySwing() const;
	void Strike(const FVector& Direction);
	AFPSCharacter* FindTarget(const FVector& Direction, float Reach) const;

	AFPSCharacter* GetOperator() const;

	UPROPERTY()
	TObjectPtr<class USoundBase> SwingSound;

	UPROPERTY()
	TObjectPtr<class USoundBase> HitSound;

	float Elapsed = -1.0f;  // < 0: not swinging
	float Duration = 0.7f;
	bool bStruck = false;
	int32 ReturnSlot = INDEX_NONE;
	double LastServerStrike = -10.0;
};
