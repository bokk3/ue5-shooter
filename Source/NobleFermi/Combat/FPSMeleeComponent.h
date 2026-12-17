#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "FPSMeleeComponent.generated.h"

class AFPSCharacter;

/**
 * The blade. X swings it from whatever is in your hands and goes back to that; with the blade already drawn, fire swings it.
 * Without a blade X hits with the butt of the gun.
 *
 * From behind it is a takedown: one hit, no shot for guards to hear. The victim is held where it stands and the operator steps
 * in close behind it before the hit lands, so the two bodies always line up.
 *
 * UFPSInventoryComponent adds this to everyone. The player's own PC plays the swing, the server decides what it hits.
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

	UFUNCTION(Server, Reliable)
	void ServerTakedown(AFPSCharacter* Victim);

	/** The swing as the other players see it. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastSwing();

	void PlaySwing() const;
	void Strike(const FVector& Direction);
	AFPSCharacter* FindTarget(const FVector& Direction, float Reach) const;

	/** The victim of a takedown: close, not looking, and on its feet. */
	AFPSCharacter* FindUnaware(const FVector& Direction, float Reach) const;
	static bool IsBehind(const AFPSCharacter& Attacker, const AFPSCharacter& Other);
	void StepIn(AFPSCharacter& Character, float DeltaTime);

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

	TWeakObjectPtr<AFPSCharacter> Held;  // stepping in behind this one
	float StepInLeft = 0.0f;
};
