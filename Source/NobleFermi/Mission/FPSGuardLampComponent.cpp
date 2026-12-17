#include "Mission/FPSGuardLampComponent.h"

#include "Character/FPSCharacter.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace GuardLamp
{
	constexpr float Range = 1900.0f;
	constexpr float BeamLength = 900.0f;
	constexpr float HalfAngle = 15.0f;
	constexpr float LookDown = -7.0f;
}

UFPSGuardLampComponent::UFPSGuardLampComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Found(TEXT("/Game/NobleFermi/FX/M_FX_Beam.M_FX_Beam"));
	BeamMaterial = Found.Object;
}

UStaticMeshComponent* UFPSGuardLampComponent::AddShape(const TCHAR* Mesh, float Ball)
{
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(GetOwner());
	Shape->SetupAttachment(Light);
	Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetCastShadow(false);
	Shape->RegisterComponent();
	if (BeamMaterial)
	{
		UMaterialInstanceDynamic* Look = Shape->CreateDynamicMaterialInstance(0, BeamMaterial);
		Look->SetScalarParameterValue(TEXT("Ball"), Ball);
	}
	return Shape;
}

void UFPSGuardLampComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Light = NewObject<USpotLightComponent>(GetOwner(), TEXT("GuardLamp"));
	Light->SetupAttachment(GetOwner()->GetRootComponent());
	Light->SetRelativeLocationAndRotation(FVector(45.0f, 18.0f, 30.0f), FRotator(GuardLamp::LookDown, 0.0f, 0.0f));
	Light->RegisterComponent();
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(260.0f);
	Light->SetAttenuationRadius(GuardLamp::Range);
	Light->SetInnerConeAngle(GuardLamp::HalfAngle * 0.4f);
	Light->SetOuterConeAngle(GuardLamp::HalfAngle);
	Light->SetLightColor(FLinearColor(1.0f, 0.93f, 0.80f));
	Light->SetCastShadows(false);
	Light->SetVolumetricScatteringIntensity(3.0f);

	if (BeamMaterial)
	{
		// The engine's cone is 100 cm high with its point up; that point goes to the lamp, the wide end away from it.
		Beam = AddShape(TEXT("/Engine/BasicShapes/Cone.Cone"), 0.0f);
		const float Wide = 2.0f * GuardLamp::BeamLength * FMath::Tan(FMath::DegreesToRadians(GuardLamp::HalfAngle * 0.8f));
		Beam->SetRelativeScale3D(FVector(Wide, Wide, GuardLamp::BeamLength) * 0.01f);
		Beam->SetRelativeLocationAndRotation(FVector(GuardLamp::BeamLength * 0.5f, 0.0f, 0.0f), FRotator(90.0f, 0.0f, 0.0f));
		Glare = AddShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"), 1.0f);
		Glare->SetRelativeScale3D(FVector(0.45f));
	}
}

void UFPSGuardLampComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFPSCharacter* Guard = Cast<AFPSCharacter>(GetOwner());
	if (Guard && Guard->IsDead())
	{
		for (USceneComponent* Part : { (USceneComponent*)Light, (USceneComponent*)Beam, (USceneComponent*)Glare })
		{
			if (Part)
			{
				Part->SetVisibility(false);
			}
		}
		SetComponentTickEnabled(false);
	}
}
