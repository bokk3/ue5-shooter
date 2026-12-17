#include "Mission/FPSSniperLaserComponent.h"

#include "Character/FPSCharacter.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/FPSWeaponBase.h"

UFPSSniperLaserComponent::UFPSSniperLaserComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;  // after the guard has moved
	SetIsReplicatedByDefault(true);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Found(TEXT("/Game/NobleFermi/FX/M_FX_Laser.M_FX_Laser"));
	LineMaterial = Found.Object;
}

void UFPSSniperLaserComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSSniperLaserComponent, AimPoint);
	DOREPLIFETIME(UFPSSniperLaserComponent, Mode);
}

void UFPSSniperLaserComponent::Set(const FVector& Point, EFPSSniperLaser NewMode)
{
	AimPoint = Point;
	Mode = NewMode;
}

UStaticMeshComponent* UFPSSniperLaserComponent::AddShape(const TCHAR* Mesh, UMaterialInterface* Material)
{
	UStaticMeshComponent* Shape = NewObject<UStaticMeshComponent>(GetOwner());
	Shape->SetupAttachment(GetOwner()->GetRootComponent());
	Shape->SetUsingAbsoluteLocation(true);
	Shape->SetUsingAbsoluteRotation(true);
	Shape->SetUsingAbsoluteScale(true);
	Shape->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
	Shape->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shape->SetCastShadow(false);
	Shape->RegisterComponent();
	Shape->CreateDynamicMaterialInstance(0, Material);
	Shape->SetVisibility(false);
	return Shape;
}

void UFPSSniperLaserComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer || !LineMaterial)
	{
		SetComponentTickEnabled(false);
		return;
	}
	Line = AddShape(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), LineMaterial);
	Dot = AddShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"), LineMaterial);
	Glint = AddShape(TEXT("/Engine/BasicShapes/Sphere.Sphere"), LineMaterial);
}

void UFPSSniperLaserComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const AFPSCharacter* Guard = Cast<AFPSCharacter>(GetOwner());
	const bool bOn = Guard && !Guard->IsDead() && Mode != EFPSSniperLaser::Off;
	for (UStaticMeshComponent* Part : { Line.Get(), Dot.Get(), Glint.Get() })
	{
		Part->SetVisibility(bOn);
	}
	if (!bOn)
	{
		return;
	}
	const AFPSWeaponBase* Rifle = Guard->GetCurrentWeapon();
	const FVector From = Rifle ? Rifle->GetMuzzleWorldLocation() : Guard->GetBotEyeLocation();
	Shown = Shown.IsZero() ? FVector(AimPoint) : FMath::VInterpTo(Shown, FVector(AimPoint), DeltaTime, 18.0f);
	const FVector Along = Shown - From;
	const float Length = Along.Size();
	if (Length < 10.0f)
	{
		return;
	}
	const bool bLocked = Mode == EFPSSniperLaser::Locked;
	const float Width = (bLocked ? 2.6f : Mode == EFPSSniperLaser::Aiming ? 1.6f : 1.0f) * 0.01f;
	const float Strength = bLocked ? 14.0f : Mode == EFPSSniperLaser::Aiming ? 5.0f : 2.0f;
	Line->SetWorldLocationAndRotation(From + Along * 0.5f, FRotationMatrix::MakeFromZ(Along).Rotator());
	Line->SetWorldScale3D(FVector(Width, Width, Length * 0.01f));
	Dot->SetWorldLocation(Shown);
	Dot->SetWorldScale3D(FVector(bLocked ? 0.07f : 0.04f));
	Glint->SetWorldLocation(From);
	Glint->SetWorldScale3D(FVector(bLocked ? 0.50f : Mode == EFPSSniperLaser::Aiming ? 0.22f : 0.08f));
	for (UStaticMeshComponent* Part : { Line.Get(), Dot.Get(), Glint.Get() })
	{
		if (UMaterialInstanceDynamic* Look = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0)))
		{
			Look->SetScalarParameterValue(TEXT("Strength"), Strength);
		}
	}
}
