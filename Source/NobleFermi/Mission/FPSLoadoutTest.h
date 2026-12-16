#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FPSLoadoutTest.generated.h"

class AFPSCharacter;

/**
 * -NFLoadoutTest, on a mission level: photographs every weapon in the hands, the weapon wheel and the blade, stabs one guard from
 * behind and one from the front, and throws the grenades. Writes [LoadoutTest] lines and pictures, then exits.
 * Run it with Scripts/Menu/test_loadout.ps1.
 */
UCLASS()
class UFPSLoadoutTest : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UFPSLoadoutTest, STATGROUP_Tickables); }

private:
	void Check(const FString& What, bool bPassed);
	void Shot(const FString& Name) const;
	bool FindGuard(AFPSCharacter& Player);
	void StandAt(AFPSCharacter& Player, bool bBehind) const;

	/** A camera with a lamp, to the player's right. */
	void LookFromSide(const AFPSCharacter& Player);

	TWeakObjectPtr<AFPSCharacter> Guard;
	TWeakObjectPtr<class ACameraActor> SideCamera;
	int32 Step = 0;
	int32 Frame = 0;
	float Clock = 0.0f;
	int32 Swings = 0;
	int32 Failed = 0;
	int32 GunSlot = 0;
};
