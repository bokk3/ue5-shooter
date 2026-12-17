#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FPSGuardLampComponent.generated.h"

class UMaterialInterface;
class USpotLightComponent;
class UStaticMeshComponent;

/**
 * The light of a guard who is searching: a spot light, and a beam you see hanging in the fog long before you see the man.
 * The server adds it, every PC gets one and makes its own light. It goes out when he goes down. What he sees in it is up to
 * UFPSGuardBrainComponent.
 */
UCLASS()
class NOBLEFERMI_API UFPSGuardLampComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFPSGuardLampComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UStaticMeshComponent* AddShape(const TCHAR* Mesh, float Ball);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> BeamMaterial;

	UPROPERTY(Transient)
	TObjectPtr<USpotLightComponent> Light;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Beam;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Glare;
};
