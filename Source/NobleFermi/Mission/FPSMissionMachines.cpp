#include "Mission/FPSMissionMachines.h"

#include "Camera/PlayerCameraManager.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSShotEffects.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/DamageType.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace MissionMachines
{
	constexpr float PushDamage = 35.0f;
	constexpr float CrushDamage = 2000.0f;
	constexpr float SwingSeconds = 3.2f;   // of a load that will be dropped
	constexpr float HangSeconds = 0.7f;    // and the moment before it goes
	constexpr float FallPull = 1500.0f;
	constexpr int32 SmokePuffs = 34;

	double Clock(const UWorld* World)
	{
		const AGameStateBase* State = World->GetGameState();
		return State ? State->GetServerWorldTimeSeconds() : World->GetTimeSeconds();
	}

	float Soft(float T)
	{
		return FMath::SmoothStep(0.0f, 1.0f, T);
	}
}

// ------------------------------------------------------------------------------------------------------------ crane

AFPSMissionCrane::AFPSMissionCrane()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;  // whoever stands on the load moves along with it
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	RootComponent->SetMobility(EComponentMobility::Movable);
	auto AddPart = [this](const TCHAR* Name, bool bSolid)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCastShadow(false);
		if (!bSolid)
		{
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		return Part;
	};
	Cargo = AddPart(TEXT("Cargo"), true);
	Hook = AddPart(TEXT("Hook"), false);
	Trolley = AddPart(TEXT("Trolley"), false);
	Cable = AddPart(TEXT("Cable"), false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Trolley->SetStaticMesh(Cube.Object);
	Trolley->SetRelativeScale3D(FVector(2.2f, 2.6f, 0.7f));
	Cable->SetStaticMesh(Cylinder.Object);

	Beacon = CreateDefaultSubobject<UPointLightComponent>(TEXT("Beacon"));
	Beacon->SetupAttachment(Trolley);
	Beacon->SetRelativeLocation(FVector(0.0f, 0.0f, -90.0f));
	Beacon->SetUsingAbsoluteScale(true);
	Beacon->SetMobility(EComponentMobility::Movable);
	Beacon->SetIntensityUnits(ELightUnits::Candelas);
	Beacon->SetIntensity(60.0f);
	Beacon->SetAttenuationRadius(1500.0f);
	Beacon->SetLightColor(FLinearColor(1.0f, 0.55f, 0.10f));
	Beacon->SetCastShadows(false);
	Beacon->SetVisibility(false);
}

void AFPSMissionCrane::SetLook(UStaticMesh* LoadMesh, UStaticMesh* HookMesh, UMaterialInterface* Steel)
{
	Modify();
	for (UStaticMeshComponent* Part : { Cargo.Get(), Hook.Get(), Trolley.Get(), Cable.Get() })
	{
		Part->Modify();
	}
	Cargo->SetStaticMesh(LoadMesh);
	Hook->SetStaticMesh(HookMesh);
	if (Steel)
	{
		Trolley->SetMaterial(0, Steel);
		Cable->SetMaterial(0, Steel);
	}
	SetActorLocation(PlaceA);
	if (LoadMesh)
	{
		Cargo->SetRelativeLocation(FVector(0.0, 0.0, -LoadMesh->GetBoundingBox().Min.Z));
	}
}

void AFPSMissionCrane::BeginPlay()
{
	Super::BeginPlay();
	if (const UStaticMesh* Mesh = Cargo->GetStaticMesh())
	{
		HalfSize = Mesh->GetBoundingBox().GetExtent();
		CargoDown = -Mesh->GetBoundingBox().Min.Z;
	}
	bool bMoving = false, bLowering = false;
	Put(PlaceAt(MissionMachines::Clock(GetWorld()), bMoving, bLowering));
}

FVector AFPSMissionCrane::PlaceAt(double Time, bool& bOutMoving, bool& bOutLowering) const
{
	bOutMoving = bOutLowering = false;
	const FVector UpA(PlaceA.X, PlaceA.Y, TravelZ), UpB(PlaceB.X, PlaceB.Y, TravelZ);
	if (!DropEvent.IsNone())
	{
		if (DroppedAt < 0.0)
		{
			return UpA + FVector(0.0, 0.0, FMath::Sin(Time * 0.7) * 6.0);
		}
		const float Since = float(Time - DroppedAt);
		bOutMoving = true;
		if (Since < MissionMachines::SwingSeconds + MissionMachines::HangSeconds)
		{
			return FMath::Lerp(UpA, UpB, MissionMachines::Soft(Since / MissionMachines::SwingSeconds));
		}
		const float Fall = Since - MissionMachines::SwingSeconds - MissionMachines::HangSeconds;
		const double Z = TravelZ - 0.5 * MissionMachines::FallPull * Fall * Fall;
		bOutMoving = Z > PlaceB.Z;
		return FVector(PlaceB.X, PlaceB.Y, FMath::Max(PlaceB.Z, Z));
	}

	const double Leg = RestSeconds + 2.0 * LiftSeconds + MoveSeconds;
	const double Round = FMath::Fmod((StoppedAt >= 0.0 ? StoppedAt : Time) + Phase, Leg * 2.0);
	const bool bBack = Round >= Leg;
	float T = float(bBack ? Round - Leg : Round);
	const FVector& From = bBack ? PlaceB : PlaceA;
	const FVector& To = bBack ? PlaceA : PlaceB;
	const FVector& UpFrom = bBack ? UpB : UpA;
	const FVector& UpTo = bBack ? UpA : UpB;
	if (T < RestSeconds)
	{
		return From;
	}
	bOutMoving = StoppedAt < 0.0;
	T -= RestSeconds;
	if (T < LiftSeconds)
	{
		return FMath::Lerp(From, UpFrom, MissionMachines::Soft(T / LiftSeconds));
	}
	T -= LiftSeconds;
	if (T < MoveSeconds)
	{
		return FMath::Lerp(UpFrom, UpTo, MissionMachines::Soft(T / MoveSeconds));
	}
	bOutLowering = true;
	return FMath::Lerp(UpTo, To, MissionMachines::Soft((T - MoveSeconds) / LiftSeconds));
}

void AFPSMissionCrane::Put(const FVector& Underside)
{
	const FVector Middle(Underside.X, Underside.Y, 0.0);
	Cargo->SetWorldLocation(Underside + FVector(0.0, 0.0, CargoDown));
	Trolley->SetWorldLocation(FVector(Middle.X, Middle.Y, BeamZ));

	// A load that was let go leaves the hook where it was.
	const double HookZ = (DroppedAt >= 0.0 ? TravelZ : Underside.Z) + HalfSize.Z * 2.0;
	const double HookTall = Hook->GetStaticMesh() ? Hook->GetStaticMesh()->GetBoundingBox().GetSize().Z : 0.0;
	if (Hook->GetStaticMesh())
	{
		Hook->SetWorldLocation(FVector(Middle.X, Middle.Y, HookZ - Hook->GetStaticMesh()->GetBoundingBox().Min.Z));
	}
	const double CableDown = FMath::Min(HookZ + HookTall * 0.9, BeamZ - 10.0);
	Cable->SetWorldLocation(FVector(Middle.X, Middle.Y, (CableDown + BeamZ) * 0.5));
	Cable->SetWorldScale3D(FVector(0.10, 0.10, FMath::Max(0.1, BeamZ - CableDown) * 0.01));
}

void AFPSMissionCrane::PushOut(const FVector& Underside)
{
	// On the server: people's own movement would fight with a wall that comes from above.
	const FTransform Frame(GetActorRotation(), Underside);
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsDead())
		{
			continue;
		}
		const FVector Local = Frame.InverseTransformPosition(It->GetActorLocation());
		const float Radius = It->GetCapsuleComponent()->GetScaledCapsuleRadius(), Tall = It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (FMath::Abs(Local.X) > HalfSize.X + Radius * 0.5f || FMath::Abs(Local.Y) > HalfSize.Y + Radius * 0.5f || Local.Z + Tall < 0.0f || Local.Z > HalfSize.Z)
		{
			continue;
		}
		// The nearest side that is free.
		const float SideX = Local.X < 0.0f ? -1.0f : 1.0f, SideY = Local.Y < 0.0f ? -1.0f : 1.0f;
		const FVector Ways[] = { FVector(Local.X, SideY * (HalfSize.Y + Radius + 12.0f), Local.Z), FVector(Local.X, -SideY * (HalfSize.Y + Radius + 12.0f), Local.Z),
			FVector(SideX * (HalfSize.X + Radius + 12.0f), Local.Y, Local.Z), FVector(-SideX * (HalfSize.X + Radius + 12.0f), Local.Y, Local.Z) };
		for (const FVector& Way : Ways)
		{
			if (It->TeleportTo(Frame.TransformPosition(Way), It->GetActorRotation()))
			{
				break;
			}
		}
		It->GetHealthComponent()->ApplyDamage(MissionMachines::PushDamage, nullptr, FHitResult());
	}
}

void AFPSMissionCrane::Land()
{
	bLanded = true;
	if (UFPSShotEffects* Effects = UFPSShotEffects::Get(this))
	{
		Effects->Crash(PlaceB, FMath::Max(HalfSize.X, HalfSize.Y));
	}
	if (!HasAuthority())
	{
		return;
	}
	const FTransform Frame(GetActorRotation(), PlaceB);
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		const FVector Local = Frame.InverseTransformPosition(It->GetActorLocation());
		if (!It->IsDead() && FMath::Abs(Local.X) < HalfSize.X + 30.0f && FMath::Abs(Local.Y) < HalfSize.Y + 30.0f && Local.Z > -260.0f && Local.Z < HalfSize.Z * 2.0f)
		{
			It->GetHealthComponent()->ApplyDamage(MissionMachines::CrushDamage, nullptr, FHitResult());
		}
	}
	if (!LandedEvent.IsNone())
	{
		Raise(this, LandedEvent);
	}
}

void AFPSMissionCrane::OnMissionEvent(FName Event)
{
	if (Event.IsNone())
	{
		return;
	}
	if (Event == DropEvent && DroppedAt < 0.0)
	{
		DroppedAt = MissionMachines::Clock(GetWorld()) - EventAge;
		bLanded = EventAge > 20.0f;  // long ago: it lies there
	}
	if (Event == StopEvent && StoppedAt < 0.0)
	{
		StoppedAt = MissionMachines::Clock(GetWorld()) - EventAge;
	}
}

void AFPSMissionCrane::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = MissionMachines::Clock(GetWorld());
	bool bMoving = false, bLowering = false;
	const FVector Underside = PlaceAt(Now, bMoving, bLowering);
	Put(Underside);
	Beacon->SetVisibility(bMoving && FMath::Fmod(Now, 0.9) < 0.45);
	if (DroppedAt >= 0.0 && !bMoving && !bLanded)
	{
		Land();
	}
	PushTimer -= DeltaSeconds;
	if (bLowering && HasAuthority() && PushTimer <= 0.0f)
	{
		PushTimer = 0.1f;
		PushOut(Underside);
	}
}

// ------------------------------------------------------------------------------------------------------------ blast

AFPSMissionBlast::AFPSMissionBlast()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Smoke = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Smoke"));
	Smoke->SetupAttachment(RootComponent);
	Smoke->SetMobility(EComponentMobility::Movable);
	Smoke->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Smoke->SetCastShadow(false);
	Smoke->NumCustomDataFloats = 5;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Steam(TEXT("/Game/NobleFermi/FX/M_FX_Steam.M_FX_Steam"));
	Smoke->SetStaticMesh(Plane.Object);
	Smoke->SetMaterial(0, Steam.Object);
}

void AFPSMissionBlast::BeginPlay()
{
	Super::BeginPlay();
	Smoke->SetVisibility(false);
	if (SmokeHeight > 0.0f && GetNetMode() != NM_DedicatedServer)
	{
		for (int32 Index = 0; Index < MissionMachines::SmokePuffs; ++Index)
		{
			Smoke->AddInstance(FTransform(FQuat::Identity, GetActorLocation(), FVector(0.01f)), true);
			const float Shade = 0.020f + 0.022f * FMath::Frac(Index * 0.618f);
			const float Values[] = { 0.0f, FMath::Frac(Index * 0.377f), Shade * 1.15f, Shade, Shade * 0.95f };
			Smoke->SetCustomData(Index, MakeArrayView(Values, 5), false);
		}
	}
}

void AFPSMissionBlast::OnMissionEvent(FName Event)
{
	if (Event == StartEvent && !Event.IsNone() && Elapsed < 0.0f)
	{
		Elapsed = EventAge;
		if (EventAge > 10.0f)
		{
			NextPoint = Points.Num();  // over by now, only the smoke is left
		}
	}
}

void AFPSMissionBlast::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Elapsed < 0.0f)
	{
		return;
	}
	Elapsed += DeltaSeconds;
	while (NextPoint < Points.Num() && Elapsed > Delay + Between * NextPoint)
	{
		const FVector Where = Points[NextPoint++];
		if (UFPSShotEffects* Effects = UFPSShotEffects::Get(this))
		{
			Effects->Explosion(Where);
		}
		if (HasAuthority())
		{
			UGameplayStatics::ApplyRadialDamageWithFalloff(this, Damage, 5.0f, Where, DamageRadius * 0.35f, DamageRadius, 1.0f, UDamageType::StaticClass(), {}, this, nullptr, ECC_Visibility);
		}
	}
	if (SmokeHeight <= 0.0f || Elapsed < Delay || Smoke->GetInstanceCount() == 0)
	{
		return;
	}

	Smoke->SetVisibility(true);
	const APlayerCameraManager* Viewer = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector Eye = Viewer ? Viewer->GetCameraLocation() : GetActorLocation();
	const float Burning = Elapsed - Delay;
	const int32 Last = Smoke->GetInstanceCount() - 1;
	for (int32 Index = 0; Index <= Last; ++Index)
	{
		const float Travel = Burning / 26.0f - FMath::Frac(Index * 0.618f);  // one after the other, so the column grows from the ground up
		const bool bBorn = Travel >= 0.0f;
		const float Age = bBorn ? FMath::Frac(Travel) : 0.0f;
		const float Turn = Index * 2.4f;
		const FVector Where = GetActorLocation() + FVector(FMath::Cos(Turn) * 90.0f + 1500.0f * Age * Age, FMath::Sin(Turn) * 90.0f - 500.0f * Age * Age, 80.0f + SmokeHeight * Age);
		const float Size = FMath::Lerp(2.6f, 15.0f, FMath::Pow(Age, 0.8f));
		const float Strength = bBorn ? FMath::Clamp(Age * 14.0f, 0.0f, 1.0f) * FMath::Square(1.0f - Age) * 0.85f : 0.0f;
		Smoke->SetCustomDataValue(Index, 0, Strength, false);
		const FQuat Facing = FRotationMatrix::MakeFromZX(Eye - Where, FRotator(0.0f, Index * 47.0f, 0.0f).Vector()).ToQuat();
		Smoke->UpdateInstanceTransform(Index, FTransform(Facing, Where, FVector(Size)), true, Index == Last, true);
	}
}
