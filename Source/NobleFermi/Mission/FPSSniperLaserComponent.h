#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "FPSSniperLaserComponent.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UENUM()
enum class EFPSSniperLaser : uint8
{
	Off,
	Looking,  // thin: nobody in sight
	Aiming,   // on you, and following you
	Locked    // bright, and it stays where it is: the shot comes now
};

/**
 * The red line from a sniper's rifle to what he aims at, so a shot from far away never comes out of nowhere. The server says
 * where it ends (UFPSGuardBrainComponent), every PC draws its own.
 */
UCLASS()
class NOBLEFERMI_API UFPSSniperLaserComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSSniperLaserComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Server. */
	void Set(const FVector& Point, EFPSSniperLaser NewMode);

private:
	UStaticMeshComponent* AddShape(const TCHAR* Mesh, UMaterialInterface* Material);

	UPROPERTY(Replicated)
	FVector_NetQuantize10 AimPoint = FVector_NetQuantize10(0.0, 0.0, 0.0);

	UPROPERTY(Replicated)
	EFPSSniperLaser Mode = EFPSSniperLaser::Off;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LineMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Line;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Dot;

	/** The glint of the scope. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Glint;

	FVector Shown = FVector::ZeroVector;
};
