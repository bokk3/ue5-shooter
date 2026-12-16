#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSMagazineComponent.generated.h"

class AFPSCharacter;
class AFPSWeaponBase;
class USoundBase;
class UStaticMeshComponent;

/**
 * The magazine during a reload, for the current operator (bUseSampleLocomotion). The left hand takes it out of the gun and
 * lets it fall, fetches a new one from the rig and clicks it in. An empty gun drops its magazine by itself.
 *
 * The hand is animated (Lyra); this only decides where the magazine is. It goes into the gun when the hand brings it there, so
 * it fits every gun and every length of reload. Looks only: ammo and time are AFPSWeaponBase's.
 *
 * Tuning without a build: -NFMag=0.12,0.22,0.32,0.36,0.62 (pull, let go, fetch, earliest in, latest in; parts of the reload).
 */
UCLASS()
class NOBLEFERMI_API UFPSMagazineComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSMagazineComponent();

	virtual void BeginPlay() override;

	/** From AFPSWeaponBase::Reload. False when this gun or its shooter does it the old way. */
	bool Begin(bool bEmpty);

	/** Every frame of the reload. Alpha: 0 at the start, 1 when it is done. */
	void Update(float Alpha);

	/** Done or broken off: the magazine is in the gun. */
	void End();

	bool IsWorking() const { return Stage != EStage::None; }

private:
	enum class EStage : uint8
	{
		None,
		InGun,
		OldInHand,
		HandEmpty,
		NewInHand,
		Inserted
	};

	AFPSWeaponBase* GetWeapon() const;
	AFPSCharacter* GetShooter() const;
	void ShowInGun(bool bShow) const;
	void TakeIntoHand(const AFPSCharacter& Shooter);
	void Drop(const FTransform& Where, const FVector& Velocity) const;
	void PlayAt(USoundBase* Sound, float Volume) const;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> HandMagazine;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> InsertSound;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> BoltSound;

	EStage Stage = EStage::None;
	bool bWasEmpty = false;
	bool bBoltDone = false;
	float InsertedAt = 0.0f;

	float PullAt = 0.12f;
	float LetGoAt = 0.22f;
	float FetchAt = 0.32f;
	float EarliestIn = 0.36f;
	float LatestIn = 0.62f;
};
