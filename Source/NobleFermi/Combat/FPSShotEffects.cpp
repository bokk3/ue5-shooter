#include "Combat/FPSShotEffects.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSRangeTarget.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformFileManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#if WITH_EDITOR
#include "ShaderCompiler.h"
#endif
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "UnrealClient.h"
#include "Weapons/FPSWeaponBase.h"
#include "Weapons/FPSWeaponDataAsset.h"

namespace
{
	constexpr int32 FlashCount = 4;        // muzzles lit at the same time, each two quads and a light
	constexpr int32 BlastCapacity = 2;     // grenades going off at the same time, each a light and two stars in the flash pool
	constexpr int32 FireCount = 18;
	constexpr int32 ScorchCount = 12;
	constexpr int32 ArcCount = 28;
	constexpr int32 SparkCount = 128;
	constexpr int32 DustCount = 72;
	constexpr int32 CaseCount = 96;        // flying and lying around
	constexpr float CaseRange = 3000.0f;   // further away nobody sees a case
	constexpr int32 HoleCount = 128;       // the oldest hole makes room for the newest
	constexpr float FlashSeconds = 0.045f;
	constexpr float FlashLight = 5200.0f;  // unitless
	constexpr float FlashRadius = 480.0f;

	float FireShakeScale = 1.0f;
	FAutoConsoleVariableRef CVarFireShake(TEXT("nf.FireShake"), FireShakeScale, TEXT("Strength of the camera shake when you fire (0 = off)."));

	int32 ShowCases = 1;
	FAutoConsoleVariableRef CVarShellCases(TEXT("nf.ShellCases"), ShowCases, TEXT("Empty cases fly out of the gun (0 = off)."));

	const FTransform Hidden(FQuat::Identity, FVector(0.0, 0.0, -100000.0), FVector(0.001));

	enum class ESurface : uint8 { Hard, Soft, Body };

	/** The maps have no physical materials, so go by what the mesh is called. */
	ESurface SurfaceOf(const FHitResult& Hit)
	{
		if (Cast<APawn>(Hit.GetActor()))
		{
			return ESurface::Body;
		}
		const UStaticMeshComponent* Component = Cast<UStaticMeshComponent>(Hit.GetComponent());
		const UStaticMesh* Mesh = Component ? Component->GetStaticMesh() : nullptr;
		if (!Mesh)
		{
			return ESurface::Hard;
		}
		const FString Name = Mesh->GetName();
		if (Name.Contains(TEXT("Terrain")))
		{
			const UMaterialInterface* Material = Component->GetMaterial(0);
			return Material && Material->GetName().Contains(TEXT("Ground_Town")) ? ESurface::Hard : ESurface::Soft;  // cobbles
		}
		for (const TCHAR* Word : { TEXT("Trunk"), TEXT("Crown"), TEXT("Broadleaf"), TEXT("Fern"), TEXT("Bush"), TEXT("Grass"), TEXT("Palm"), TEXT("Log"),
			TEXT("Vines"), TEXT("Ivy"), TEXT("Banana"), TEXT("Weeds"), TEXT("Pier"), TEXT("Door"), TEXT("Shutter"), TEXT("Tent"), TEXT("Laundry"), TEXT("Awning"),
			TEXT("Sand"), TEXT("Hesco"), TEXT("Tire"), TEXT("Trash"), TEXT("Pallet"), TEXT("Crate"), TEXT("Boat"), TEXT("Target_Paper"), TEXT("Island") })
		{
			if (Name.Contains(Word))
			{
				return ESurface::Soft;
			}
		}
		return ESurface::Hard;
	}

	/** Turns a plane (it faces +Z) towards a direction, spun around it by Roll degrees. */
	FQuat PlaneFacing(const FVector& Normal, float Roll)
	{
		return FQuat(Normal, FMath::DegreesToRadians(Roll)) * FRotationMatrix::MakeFromZ(Normal).ToQuat();
	}
}

// ------------------------------------------------------------------------------------------------------------ setup

UFPSShotEffects::UFPSShotEffects()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	CylinderMesh = Cylinder.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FireFinder(TEXT("/Game/NobleFermi/FX/M_FX_Fire.M_FX_Fire"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Scorch(TEXT("/Game/NobleFermi/FX/M_FX_Scorch.M_FX_Scorch"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Arc(TEXT("/Game/NobleFermi/FX/M_FX_Arc.M_FX_Arc"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Boom(TEXT("/Game/NobleFermi/FX/S_Frag_Explosion.S_Frag_Explosion"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Bang(TEXT("/Game/NobleFermi/FX/S_Flash_Bang.S_Flash_Bang"));
	SphereMesh = Sphere.Object;
	FireMaterial = FireFinder.Object;
	ScorchMaterial = Scorch.Object;
	ArcMaterial = Arc.Object;
	ExplosionSound = Boom.Object;
	FlashBangSound = Bang.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flash(TEXT("/Game/NobleFermi/FX/M_FX_Flash.M_FX_Flash"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Spark(TEXT("/Game/NobleFermi/FX/M_FX_Spark.M_FX_Spark"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DustFinder(TEXT("/Game/NobleFermi/FX/M_FX_Dust.M_FX_Dust"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Hole(TEXT("/Game/NobleFermi/FX/M_FX_BulletHole.M_FX_BulletHole"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Sound(TEXT("/Game/Audio/Combat/A_Bullet_Impact_Concrete_Hard.A_Bullet_Impact_Concrete_Hard"));
	CubeMesh = Cube.Object;
	PlaneMesh = Plane.Object;
	FlashMaterial = Flash.Object;
	SparkMaterial = Spark.Object;
	DustMaterial = DustFinder.Object;
	HoleMaterial = Hole.Object;
	ImpactSound = Sound.Object;
}

UFPSShotEffects* UFPSShotEffects::Get(const UObject* Context)
{
	UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UFPSShotEffects>() : nullptr;
}

bool UFPSShotEffects::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

bool UFPSShotEffects::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFPSShotEffects::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UFPSShotEffects, STATGROUP_Tickables);
}

UInstancedStaticMeshComponent* UFPSShotEffects::MakePool(UStaticMesh* Mesh, UMaterialInterface* Material, int32 Count, int32 CustomFloats, bool bCastShadow)
{
	UInstancedStaticMeshComponent* Pool = NewObject<UInstancedStaticMeshComponent>(Host);
	Pool->SetupAttachment(Host->GetRootComponent());
	Pool->SetMobility(EComponentMobility::Movable);
	Pool->SetStaticMesh(Mesh);
	Pool->SetMaterial(0, Material);
	Pool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pool->SetCanEverAffectNavigation(false);
	Pool->SetCastShadow(bCastShadow);
	Pool->bReceivesDecals = false;
	Pool->NumCustomDataFloats = CustomFloats;
	Pool->RegisterComponent();
	TArray<FTransform> Transforms;
	Transforms.Init(Hidden, Count);
	Pool->AddInstances(Transforms, false, true);
	return Pool;
}

bool UFPSShotEffects::EnsureComponents()
{
	if (Host)
	{
		return true;
	}
	if (!CubeMesh || !PlaneMesh || !FlashMaterial || !SparkMaterial || !DustMaterial || !HoleMaterial || !SphereMesh || !FireMaterial || !ScorchMaterial || !ArcMaterial)
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Host = GetWorld()->SpawnActor<AActor>(Params);
	if (!Host)
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Host, TEXT("Root"));
	Host->SetRootComponent(Root);
	Root->RegisterComponent();

	FlashPool = MakePool(PlaneMesh, FlashMaterial, (FlashCount + BlastCapacity) * 2, 2, false);
	FirePool = MakePool(PlaneMesh, FireMaterial, FireCount, 2, false);
	ScorchPool = MakePool(PlaneMesh, ScorchMaterial, ScorchCount, 1, false);
	ArcPool = MakePool(SphereMesh, ArcMaterial, ArcCount, 1, false);
	SparkPool = MakePool(CubeMesh, SparkMaterial, SparkCount, 1, false);
	DustPool = MakePool(PlaneMesh, DustMaterial, DustCount, 5, false);
	HolePool = MakePool(PlaneMesh, HoleMaterial, HoleCount, 2, false);
	if (CylinderMesh)
	{
		UMaterialInterface* Brass = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/NobleFermi/FX/M_FX_Case.M_FX_Case"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Brass)
		{
			// Until create_shot_effects.py has made the real one.
			if (UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
			{
				UMaterialInstanceDynamic* Tinted = UMaterialInstanceDynamic::Create(Plain, Host);
				Tinted->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.48f, 0.31f, 0.09f));
				Brass = Tinted;
			}
		}
		CasePool = MakePool(CylinderMesh, Brass, CaseCount, 1, false);
		Cases.SetNum(CaseCount);
	}
	for (int32 Index = 0; Index < FlashCount + BlastCapacity; ++Index)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(Host);
		Light->SetupAttachment(Root);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Unitless);
		Light->SetIntensity(0.0f);
		Light->SetAttenuationRadius(FlashRadius);
		Light->SetLightColor(FLinearColor(1.0f, 0.56f, 0.22f));
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
		Light->RegisterComponent();
		(Index < FlashCount ? Lights : BlastLights).Add(Light);
	}
	Fire.SetNum(FireCount);
	Blasts.SetNum(BlastCapacity);
	Flashes.SetNum(FlashCount);
	Sparks.SetNum(SparkCount);
	Dust.SetNum(DustCount);
	return true;
}

// ------------------------------------------------------------------------------------------------------------ events

void UFPSShotEffects::MuzzleFlash(const AFPSWeaponBase* Weapon, bool bSuppressed)
{
	if (!Weapon || !EnsureComponents())
	{
		return;
	}
	// One flash per weapon: the next round of a burst takes over the last one's.
	int32 Slot = Flashes.IndexOfByPredicate([Weapon](const FFlash& Flash) { return Flash.bActive && Flash.Weapon == Weapon; });
	if (Slot == INDEX_NONE)
	{
		Slot = NextFlash;
		NextFlash = (NextFlash + 1) % FlashCount;
	}
	FFlash& Flash = Flashes[Slot];
	Flash.Weapon = Weapon;
	Flash.Age = 0.0f;
	Flash.Frames = 0;
	Flash.Size = FMath::FRandRange(0.85f, 1.2f) * (bSuppressed ? 0.35f : 1.0f);
	Flash.Roll = FMath::FRandRange(0.0f, 360.0f);
	Flash.Seed = FMath::FRand();
	Flash.Light = FlashLight * FMath::FRandRange(0.85f, 1.15f) * (bSuppressed ? 0.2f : 1.0f);
	Flash.bActive = true;
}

void UFPSShotEffects::EjectCase(const AFPSWeaponBase* Weapon)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!ShowCases || !Weapon || !PC || !PC->PlayerCameraManager || !EnsureComponents() || !CasePool)
	{
		return;
	}
	const FTransform Gun(Weapon->GetActorQuat(), Weapon->GetActorLocation());
	if (FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), Gun.GetLocation()) > FMath::Square(CaseRange))
	{
		return;
	}
	const UFPSWeaponDataAsset* Data = Weapon->WeaponDataAsset;
	const EFPSWeaponArchetype Kind = Data ? Data->Archetype : EFPSWeaponArchetype::AssaultRifle;

	// Real sizes in cm, a touch larger than life or you would never see them.
	float Length = 4.8f, Width = 1.1f;
	switch (Kind)
	{
	case EFPSWeaponArchetype::Pistol:      Length = 2.2f; Width = 1.1f; break;
	case EFPSWeaponArchetype::Shotgun:     Length = 7.0f; Width = 2.2f; break;
	case EFPSWeaponArchetype::BattleRifle: Length = 5.6f; Width = 1.4f; break;
	default: break;
	}

	FCase& Case = Cases[NextCase];
	Case = FCase();
	Case.Weapon = Weapon;
	Case.Position = Gun.TransformPosition(Data ? Data->EjectionPortOffset : FVector(2.0f, 2.2f, 3.0f));
	Case.Velocity = Gun.TransformVectorNoScale(FVector(FMath::FRandRange(-70.0f, -15.0f), FMath::FRandRange(170.0f, 260.0f), FMath::FRandRange(90.0f, 170.0f)));
	if (const AActor* Shooter = Weapon->GetOwner())
	{
		Case.Velocity += Shooter->GetVelocity();
	}
	Case.Rotation = FRotationMatrix::MakeFromZ(Gun.GetUnitAxis(EAxis::X)).ToQuat();  // the cylinder stands along Z
	Case.SpinAxis = FMath::VRandCone(Gun.GetUnitAxis(EAxis::Z), 0.5f);
	Case.Spin = FMath::FRandRange(14.0f, 34.0f) * (FMath::RandBool() ? 1.0f : -1.0f);
	Case.Scale = FVector(Width, Width, Length) * 0.01f;  // the mesh is a metre each way
	Case.bFlying = true;
	CasePool->SetCustomDataValue(NextCase, 0, Kind == EFPSWeaponArchetype::Shotgun ? 1.0f : 0.0f, false);
	NextCase = (NextCase + 1) % CaseCount;
	bCasesLive = true;
}

void UFPSShotEffects::Impact(const FHitResult& Hit, const FVector& ShotDirection)
{
	if (!Hit.bBlockingHit || !EnsureComponents())
	{
		return;
	}
	const ESurface Surface = SurfaceOf(Hit);
	const FVector Normal = Hit.ImpactNormal.GetSafeNormal(UE_SMALL_NUMBER, -ShotDirection);
	const FVector Point = Hit.ImpactPoint;
	const FVector Bounce = FMath::GetReflectionVector(ShotDirection, Normal);

	if (Surface == ESurface::Hard)
	{
		const int32 Count = FMath::RandRange(7, 11);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			FParticle& Spark = Sparks[NextSpark];
			NextSpark = (NextSpark + 1) % SparkCount;
			Spark.Position = Point + Normal * 1.5f;
			Spark.Velocity = FMath::VRandCone((Normal + Bounce * 0.7f).GetSafeNormal(), 0.85f) * FMath::FRandRange(180.0f, 620.0f);
			Spark.Age = 0.0f;
			Spark.Life = FMath::FRandRange(0.12f, 0.38f);
			Spark.Size = FMath::FRandRange(0.5f, 1.0f);
		}
		bSparksLive = true;
	}

	const FVector3f Color = Surface == ESurface::Body ? FVector3f(0.16f, 0.035f, 0.028f) : Surface == ESurface::Soft ? FVector3f(0.15f, 0.11f, 0.07f) : FVector3f(0.36f, 0.33f, 0.30f);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		FParticle& Puff = Dust[NextDust];
		NextDust = (NextDust + 1) % DustCount;
		Puff.Position = Point + Normal * 3.0f;
		Puff.Velocity = FMath::VRandCone(Normal, 0.5f) * FMath::FRandRange(50.0f, 170.0f);
		Puff.Color = Color * FMath::FRandRange(0.8f, 1.15f);
		Puff.Age = 0.0f;
		Puff.Life = FMath::FRandRange(0.25f, 0.5f);
		Puff.Size = FMath::FRandRange(8.0f, 15.0f) * (Surface == ESurface::Body ? 0.7f : 1.0f);
		Puff.Seed = FMath::FRand();
		Puff.Rise = 12.0f;
	}
	bDustLive = true;

	// A hole would hang in the air next to something that moves: bodies, tipping targets, doors.
	const UPrimitiveComponent* Component = Hit.GetComponent();
	if (Surface != ESurface::Body && Component && Component->Mobility != EComponentMobility::Movable && !Cast<AFPSRangeTarget>(Hit.GetActor()))
	{
		const float Size = FMath::FRandRange(0.075f, 0.115f);
		HolePool->UpdateInstanceTransform(NextHole, FTransform(PlaneFacing(Normal, FMath::FRandRange(0.0f, 360.0f)), Point + Normal * 0.35f, FVector(Size)), true, false, true);
		HolePool->SetCustomDataValue(NextHole, 0, FMath::FRand(), false);
		HolePool->SetCustomDataValue(NextHole, 1, Surface == ESurface::Hard ? 1.0f : 0.0f, false);
		NextHole = (NextHole + 1) % HoleCount;
	}

	if (ImpactSound && Surface == ESurface::Hard)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, ImpactSound, Point, 0.30f, 150.0f, 2600.0f, FMath::FRandRange(0.88f, 1.14f), EFPSAudioChannel::SFX);
	}
}

void UFPSShotEffects::ImpactAt(const FVector& Muzzle, const FVector& Point, const AActor* Shooter)
{
	const FVector Direction = (Point - Muzzle).GetSafeNormal();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ShotEffects), false, Shooter);
	// A little short of the point and a little past it: the surface is there, only its direction is missing.
	if (!Direction.IsNearlyZero() && GetWorld()->LineTraceSingleByChannel(Hit, Point - Direction * 40.0f, Point + Direction * 20.0f, ECC_Visibility, Params))
	{
		Impact(Hit, Direction);
	}
}

void UFPSShotEffects::AddSpark(const FVector& Where, const FVector& Velocity, float Life, float Size)
{
	FParticle& Spark = Sparks[NextSpark];
	NextSpark = (NextSpark + 1) % SparkCount;
	Spark.Position = Where;
	Spark.Velocity = Velocity;
	Spark.Age = 0.0f;
	Spark.Life = Life;
	Spark.Size = Size;
	bSparksLive = true;
}

void UFPSShotEffects::AddPuff(const FVector& Where, const FVector& Velocity, const FVector3f& Color, float Life, float Size, float Rise)
{
	FParticle& Puff = Dust[NextDust];
	NextDust = (NextDust + 1) % DustCount;
	Puff.Position = Where;
	Puff.Velocity = Velocity;
	Puff.Color = Color;
	Puff.Age = 0.0f;
	Puff.Life = Life;
	Puff.Size = Size;
	Puff.Seed = FMath::FRand();
	Puff.Rise = Rise;
	bDustLive = true;
}

void UFPSShotEffects::StartBlast(const FVector& Where, const FLinearColor& Color, float Light, float Radius, float Life, float StarSize, float StarLife)
{
	FBlast& Blast = Blasts[NextBlast];
	UPointLightComponent* Lamp = BlastLights[NextBlast];
	NextBlast = (NextBlast + 1) % BlastCapacity;
	Blast = FBlast();
	Blast.Where = Where;
	Blast.Life = Life;
	Blast.Light = Light;
	Blast.StarSize = StarSize;
	Blast.StarLife = StarLife;
	Blast.Seed = FMath::FRand();
	Lamp->SetWorldLocation(Where + FVector(0.0f, 0.0f, 60.0f));
	Lamp->SetLightColor(Color);
	Lamp->SetAttenuationRadius(Radius);
	++BlastCount;
}

void UFPSShotEffects::ShakeFrom(const FVector& Where, float Strength, float Radius)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->IsLocalController() && PC->PlayerCameraManager)
	{
		const float Near = 1.0f - FVector::Dist(PC->PlayerCameraManager->GetCameraLocation(), Where) / Radius;
		if (Near > 0.0f)
		{
			UFPSBlastShake::Play(PC, Strength * Near);
		}
	}
}

void UFPSShotEffects::Explosion(const FVector& Where)
{
	if (!EnsureComponents())
	{
		return;
	}
	StartBlast(Where, FLinearColor(1.0f, 0.50f, 0.18f), 90000.0f, 2200.0f, 0.42f, 5.0f, 0.07f);

	for (int32 Index = 0; Index < 9; ++Index)
	{
		FParticle& Ball = Fire[NextFire];
		NextFire = (NextFire + 1) % FireCount;
		const FVector Out = FMath::VRandCone(FVector::UpVector, 1.35f);
		Ball.Position = Where + Out * FMath::FRandRange(10.0f, 45.0f);
		Ball.Velocity = Out * FMath::FRandRange(260.0f, 950.0f);
		Ball.Age = 0.0f;
		Ball.Life = FMath::FRandRange(0.28f, 0.60f);
		Ball.Size = FMath::FRandRange(130.0f, 270.0f);
		Ball.Seed = FMath::FRand();
	}
	bFireLive = true;
	for (int32 Index = 0; Index < 52; ++Index)
	{
		AddSpark(Where, FMath::VRandCone(FVector::UpVector, 1.45f) * FMath::FRandRange(500.0f, 2300.0f), FMath::FRandRange(0.25f, 0.95f), FMath::FRandRange(0.8f, 2.2f));
	}
	for (int32 Index = 0; Index < 24; ++Index)  // smoke that climbs and stays a while
	{
		const FVector Out = FMath::VRandCone(FVector::UpVector, 1.2f);
		AddPuff(Where + Out * 40.0f, Out * FMath::FRandRange(120.0f, 620.0f), FVector3f(0.15f, 0.14f, 0.13f) * FMath::FRandRange(0.7f, 1.3f),
			FMath::FRandRange(1.8f, 4.2f), FMath::FRandRange(90.0f, 170.0f), FMath::FRandRange(45.0f, 110.0f));
	}
	for (int32 Index = 0; Index < 10; ++Index)  // and dust blown out along the ground
	{
		const FVector Out = FRotator(0.0f, Index * 36.0f + FMath::FRandRange(-12.0f, 12.0f), 0.0f).Vector();
		AddPuff(Where + Out * 50.0f, Out * FMath::FRandRange(900.0f, 1700.0f), FVector3f(0.24f, 0.20f, 0.16f) * FMath::FRandRange(0.7f, 1.1f),
			FMath::FRandRange(0.6f, 1.2f), FMath::FRandRange(35.0f, 70.0f), 14.0f);
	}

	FHitResult Ground;
	if (GetWorld()->LineTraceSingleByChannel(Ground, Where + FVector(0.0f, 0.0f, 20.0f), Where - FVector(0.0f, 0.0f, 90.0f), ECC_WorldStatic) && !Cast<APawn>(Ground.GetActor()))
	{
		const FVector Normal = Ground.ImpactNormal;
		ScorchPool->UpdateInstanceTransform(NextScorch, FTransform(PlaneFacing(Normal, FMath::FRandRange(0.0f, 360.0f)), Ground.ImpactPoint + Normal * 1.2f, FVector(FMath::FRandRange(2.4f, 3.1f))), true, false, true);
		ScorchPool->SetCustomDataValue(NextScorch, 0, FMath::FRand(), false);
		NextScorch = (NextScorch + 1) % ScorchCount;
	}
	ShakeFrom(Where, 1.0f, 3000.0f);
	if (ExplosionSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, ExplosionSound, Where, 1.0f, 700.0f, 12000.0f, FMath::FRandRange(0.93f, 1.05f), EFPSAudioChannel::SFX);
	}
}

void UFPSShotEffects::Crash(const FVector& Where, float Radius)
{
	if (!EnsureComponents())
	{
		return;
	}
	for (int32 Index = 0; Index < 30; ++Index)
	{
		const FVector Out = FRotator(0.0f, Index * 12.0f + FMath::FRandRange(-5.0f, 5.0f), 0.0f).Vector();
		AddPuff(Where + Out * Radius * FMath::FRandRange(0.5f, 1.0f) + FVector(0.0f, 0.0f, 25.0f), Out * FMath::FRandRange(250.0f, 900.0f),
			FVector3f(0.26f, 0.24f, 0.21f) * FMath::FRandRange(0.7f, 1.1f), FMath::FRandRange(1.6f, 3.6f), FMath::FRandRange(90.0f, 200.0f), 30.0f);
	}
	for (int32 Index = 0; Index < 34; ++Index)
	{
		AddSpark(Where + FMath::VRand() * FVector(Radius, Radius, 20.0f), FMath::VRandCone(FVector::UpVector, 1.5f) * FMath::FRandRange(300.0f, 1300.0f),
			FMath::FRandRange(0.25f, 0.8f), FMath::FRandRange(0.8f, 1.8f));
	}
	ShakeFrom(Where, 0.9f, 4000.0f);
	if (ExplosionSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, ExplosionSound, Where, 0.9f, 900.0f, 14000.0f, 0.62f, EFPSAudioChannel::SFX);
	}
}

void UFPSShotEffects::FlashBang(const FVector& Where)
{
	if (!EnsureComponents())
	{
		return;
	}
	StartBlast(Where, FLinearColor(0.90f, 0.95f, 1.0f), 260000.0f, 3000.0f, 0.22f, 5.0f, 0.10f);
	for (int32 Index = 0; Index < 34; ++Index)
	{
		AddSpark(Where, FMath::VRandCone(FVector::UpVector, 1.7f) * FMath::FRandRange(400.0f, 1300.0f), FMath::FRandRange(0.2f, 0.6f), FMath::FRandRange(0.7f, 1.5f));
	}
	for (int32 Index = 0; Index < 7; ++Index)
	{
		const FVector Out = FMath::VRandCone(FVector::UpVector, 1.5f);
		AddPuff(Where + Out * 15.0f, Out * FMath::FRandRange(80.0f, 380.0f), FVector3f(0.42f, 0.43f, 0.45f) * FMath::FRandRange(0.8f, 1.1f),
			FMath::FRandRange(0.9f, 2.0f), FMath::FRandRange(28.0f, 60.0f), 40.0f);
	}
	ShakeFrom(Where, 0.55f, 2000.0f);
	if (FlashBangSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, FlashBangSound, Where, 1.0f, 600.0f, 10000.0f, FMath::FRandRange(0.97f, 1.04f), EFPSAudioChannel::SFX);
	}
}

void UFPSShotEffects::ShowArc(const TArray<FVector>& Points, bool bLands)
{
	if (Points.Num() < 2 || !EnsureComponents())
	{
		return;
	}
	ArcFrame = GFrameCounter;
	float Length = 0.0f;
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		Length += FVector::Dist(Points[Index - 1], Points[Index]);
	}
	// Evenly spaced dots; the last one marks where it lands.
	const int32 Count = FMath::Clamp(FMath::CeilToInt(Length / 55.0f), 2, ArcCount);
	const float Step = Length / Count;
	float Walked = 0.0f, Next = Step;
	int32 Dot = 0;
	for (int32 Index = 1; Index < Points.Num() && Dot < Count - 1; ++Index)
	{
		const float Segment = FVector::Dist(Points[Index - 1], Points[Index]);
		while (Dot < Count - 1 && Next <= Walked + Segment)
		{
			const FVector At = FMath::Lerp(Points[Index - 1], Points[Index], (Next - Walked) / FMath::Max(Segment, 0.01f));
			ArcPool->UpdateInstanceTransform(Dot, FTransform(FQuat::Identity, At, FVector(0.036f + 0.050f * Dot / Count)), true, false, true);
			ArcPool->SetCustomDataValue(Dot, 0, 0.35f + 0.65f * Dot / Count, false);
			++Dot;
			Next += Step;
		}
		Walked += Segment;
	}
	ArcPool->UpdateInstanceTransform(Dot, bLands ? FTransform(FQuat::Identity, Points.Last(), FVector(0.34f, 0.34f, 0.05f)) : Hidden, true, false, true);
	ArcPool->SetCustomDataValue(Dot, 0, 1.4f, false);
	for (int32 Index = Dot + 1; Index < ArcShown; ++Index)
	{
		ArcPool->UpdateInstanceTransform(Index, Hidden, true, false, true);
	}
	ArcShown = Dot + 1;
}

// ------------------------------------------------------------------------------------------------------------ update

void UFPSShotEffects::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	static const bool bShotTest = FParse::Param(FCommandLine::Get(), TEXT("NFShotTest"));
	if (bShotTest)
	{
		TickShotTest(DeltaTime);
	}
	static const bool bGrenadeTest = FParse::Param(FCommandLine::Get(), TEXT("NFGrenadeTest"));
	if (bGrenadeTest)
	{
		TickGrenadeTest(DeltaTime);
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Host || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
	UpdateFlashes(DeltaTime, Eye);
	UpdateBlasts(DeltaTime, Eye);
	if (bFireLive)
	{
		UpdateFire(DeltaTime, Eye);
	}
	if (ArcShown > 0 && GFrameCounter > ArcFrame + 1)
	{
		for (int32 Index = 0; Index < ArcShown; ++Index)
		{
			ArcPool->UpdateInstanceTransform(Index, Hidden, true, false, true);
		}
		ArcShown = 0;
	}
	if (bSparksLive)
	{
		UpdateSparks(DeltaTime);
	}
	if (bDustLive)
	{
		UpdateDust(DeltaTime, Eye);
	}
	if (bCasesLive)
	{
		UpdateCases(DeltaTime);
	}
}

void UFPSShotEffects::UpdateFlashes(float DeltaTime, const FVector& Eye)
{
	for (int32 Index = 0; Index < FlashCount; ++Index)
	{
		FFlash& Flash = Flashes[Index];
		if (!Flash.bActive)
		{
			continue;
		}
		const AFPSWeaponBase* Weapon = Flash.Weapon.Get();
		Flash.Age += Flash.Frames > 0 ? DeltaTime : 0.0f;
		// On a slow machine one frame lasts longer than the flash: it is still drawn once.
		if (!Weapon || (Flash.Frames > 0 && Flash.Age > FlashSeconds))
		{
			Flash.bActive = false;
			FlashPool->UpdateInstanceTransform(Index * 2, Hidden, true, false, true);
			FlashPool->UpdateInstanceTransform(Index * 2 + 1, Hidden, true, false, true);
			Lights[Index]->SetVisibility(false);
			continue;
		}
		++Flash.Frames;
		const float Fade = 1.0f - 0.6f * FMath::Clamp(Flash.Age / FlashSeconds, 0.0f, 1.0f);
		const FVector Muzzle = Weapon->GetMuzzleWorldLocation();
		const APawn* Shooter = Cast<APawn>(Weapon->GetOwner());
		const FVector Forward = Shooter ? Shooter->GetBaseAimRotation().Vector() : Weapon->GetActorForwardVector();
		const FVector ToEye = (Eye - Muzzle).GetSafeNormal(UE_SMALL_NUMBER, -Forward);

		// A star that faces the camera, and a smaller one further along the barrel that gives it length.
		FlashPool->UpdateInstanceTransform(Index * 2, FTransform(PlaneFacing(ToEye, Flash.Roll), Muzzle + Forward * 6.0f, FVector(0.46f * Flash.Size)), true, false, true);
		FlashPool->UpdateInstanceTransform(Index * 2 + 1, FTransform(PlaneFacing(ToEye, -Flash.Roll), Muzzle + Forward * 20.0f * Flash.Size, FVector(0.26f * Flash.Size)), true, false, true);
		for (int32 Quad = 0; Quad < 2; ++Quad)
		{
			FlashPool->SetCustomDataValue(Index * 2 + Quad, 0, Flash.Seed + Quad * 0.37f, false);
			FlashPool->SetCustomDataValue(Index * 2 + Quad, 1, Fade, false);
		}
		Lights[Index]->SetWorldLocation(Muzzle + Forward * 12.0f + FVector(0.0f, 0.0f, 8.0f));
		Lights[Index]->SetIntensity(Flash.Light * Fade);
		Lights[Index]->SetVisibility(true);
	}
}

void UFPSShotEffects::UpdateBlasts(float DeltaTime, const FVector& Eye)
{
	for (int32 Index = 0; Index < BlastCapacity; ++Index)
	{
		FBlast& Blast = Blasts[Index];
		if (Blast.Life <= 0.0f)
		{
			continue;
		}
		Blast.Age += Blast.Frames > 0 ? DeltaTime : 0.0f;
		const int32 First = (FlashCount + Index) * 2;
		const bool bStar = Blast.Frames == 0 || Blast.Age < Blast.StarLife;
		const float StarFade = 1.0f - 0.7f * FMath::Clamp(Blast.Age / Blast.StarLife, 0.0f, 1.0f);
		const FVector ToEye = (Eye - Blast.Where).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		for (int32 Quad = 0; Quad < 2; ++Quad)
		{
			// Towards the camera a little, so the ground does not cut it in half.
			const FTransform Star(PlaneFacing(ToEye, Blast.Seed * 360.0f + Quad * 47.0f), Blast.Where + ToEye * 40.0f + FVector(0.0f, 0.0f, 25.0f), FVector(Blast.StarSize * (Quad ? 0.55f : 1.0f)));
			FlashPool->UpdateInstanceTransform(First + Quad, bStar ? Star : Hidden, true, false, true);
			FlashPool->SetCustomDataValue(First + Quad, 0, Blast.Seed + Quad * 0.37f, false);
			FlashPool->SetCustomDataValue(First + Quad, 1, StarFade * 1.6f, false);
		}
		const float Left = 1.0f - FMath::Clamp(Blast.Age / Blast.Life, 0.0f, 1.0f);
		if (Blast.Frames > 0 && Left <= 0.0f)
		{
			Blast.Life = 0.0f;
			BlastLights[Index]->SetVisibility(false);
			continue;
		}
		++Blast.Frames;
		BlastLights[Index]->SetIntensity(Blast.Light * Left * Left);
		BlastLights[Index]->SetVisibility(true);
	}
}

void UFPSShotEffects::UpdateFire(float DeltaTime, const FVector& Eye)
{
	bFireLive = false;
	for (int32 Index = 0; Index < FireCount; ++Index)
	{
		FParticle& Ball = Fire[Index];
		if (Ball.Life <= 0.0f)
		{
			continue;
		}
		bFireLive = true;
		const float T = Ball.Age / Ball.Life;
		Ball.Age += DeltaTime;
		if (T >= 1.0f)
		{
			Ball.Life = 0.0f;
			FirePool->UpdateInstanceTransform(Index, Hidden, true, false, true);
			continue;
		}
		Ball.Velocity *= FMath::Exp(-5.0f * DeltaTime);
		Ball.Position += (Ball.Velocity + FVector(0.0f, 0.0f, 90.0f)) * DeltaTime;
		const float Size = Ball.Size * (0.55f + 0.9f * FMath::Sqrt(T));
		FirePool->UpdateInstanceTransform(Index, FTransform(PlaneFacing((Eye - Ball.Position).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), Ball.Seed * 360.0f), Ball.Position, FVector(Size * 0.01f)), true, false, true);
		FirePool->SetCustomDataValue(Index, 0, 1.0f - T, false);
		FirePool->SetCustomDataValue(Index, 1, Ball.Seed, false);
	}
}

void UFPSShotEffects::UpdateSparks(float DeltaTime)
{
	bSparksLive = false;
	for (int32 Index = 0; Index < SparkCount; ++Index)
	{
		FParticle& Spark = Sparks[Index];
		if (Spark.Life <= 0.0f)
		{
			continue;
		}
		const float Left = 1.0f - Spark.Age / Spark.Life;
		Spark.Age += DeltaTime;
		if (Left <= 0.0f)
		{
			Spark.Life = 0.0f;
			SparkPool->UpdateInstanceTransform(Index, Hidden, true, false, true);
			continue;
		}
		bSparksLive = true;
		Spark.Velocity.Z -= 980.0f * DeltaTime;
		Spark.Velocity *= FMath::Exp(-2.5f * DeltaTime);
		Spark.Position += Spark.Velocity * DeltaTime;
		const float Length = FMath::Clamp(Spark.Velocity.Size() * 0.016f, 1.0f, 9.0f);
		const FVector Scale(Length * 0.01f, 0.0045f * Spark.Size, 0.0045f * Spark.Size);
		SparkPool->UpdateInstanceTransform(Index, FTransform(Spark.Velocity.ToOrientationQuat(), Spark.Position, Scale), true, false, true);
		SparkPool->SetCustomDataValue(Index, 0, Left, false);
	}
}

void UFPSShotEffects::UpdateCases(float DeltaTime)
{
	bCasesLive = false;
	for (int32 Index = 0; Index < CaseCount; ++Index)
	{
		FCase& Case = Cases[Index];
		if (!Case.bFlying)
		{
			continue;
		}
		Case.Age += DeltaTime;
		if (Case.Age > 6.0f)  // off a roof or through the world
		{
			Case.bFlying = false;
			CasePool->UpdateInstanceTransform(Index, Hidden, true, false, true);
			continue;
		}
		bCasesLive = true;
		Case.Velocity.Z -= 980.0f * DeltaTime;
		Case.Rotation = FQuat(Case.SpinAxis, Case.Spin * DeltaTime) * Case.Rotation;
		const FVector Next = Case.Position + Case.Velocity * DeltaTime;

		const AFPSWeaponBase* Weapon = Case.Weapon.Get();
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ShellCase), false, Weapon);
		if (Weapon && Weapon->GetOwner())
		{
			Params.AddIgnoredActor(Weapon->GetOwner());
		}
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Case.Position, Next, ECC_Visibility, Params))
		{
			Case.Position = Next;
		}
		else
		{
			const FVector Normal = Hit.ImpactNormal;
			Case.Position = Hit.ImpactPoint + Normal * (Case.Scale.X * 50.0f);
			if (Weapon && Case.Bounces < 2)
			{
				Weapon->PlayShellDrop(Case.Position, Case.Bounces == 0 ? 1.0f : 0.5f);
			}
			++Case.Bounces;
			const float Into = FVector::DotProduct(Case.Velocity, Normal);
			Case.Velocity = (Case.Velocity - Normal * Into) * 0.55f - Normal * Into * FMath::FRandRange(0.25f, 0.42f);
			Case.Spin *= -0.6f;
			Case.SpinAxis = FMath::VRandCone(Case.SpinAxis, 0.8f);
			if (Case.Bounces >= 6 || (Normal.Z > 0.6f && Case.Velocity.SizeSquared() < FMath::Square(45.0f)))
			{
				Case.bFlying = false;
				// On something that moves, a boat or a person, it would stay hanging in the air.
				const UPrimitiveComponent* Ground = Hit.GetComponent();
				if (!Ground || Ground->Mobility == EComponentMobility::Movable || Normal.Z < 0.6f)
				{
					CasePool->UpdateInstanceTransform(Index, Hidden, true, false, true);
					continue;
				}
				// Flat on its side.
				const FVector Along = FVector::VectorPlaneProject(Case.Rotation.GetAxisZ(), Normal).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
				Case.Rotation = FRotationMatrix::MakeFromZ(Along).ToQuat();
			}
		}
		CasePool->UpdateInstanceTransform(Index, FTransform(Case.Rotation, Case.Position, Case.Scale), true, false, true);
	}
}

void UFPSShotEffects::UpdateDust(float DeltaTime, const FVector& Eye)
{
	bDustLive = false;
	for (int32 Index = 0; Index < DustCount; ++Index)
	{
		FParticle& Puff = Dust[Index];
		if (Puff.Life <= 0.0f)
		{
			continue;
		}
		bDustLive = true;
		const float T = Puff.Age / Puff.Life;
		Puff.Age += DeltaTime;
		if (T >= 1.0f)
		{
			Puff.Life = 0.0f;
			DustPool->UpdateInstanceTransform(Index, Hidden, true, false, true);
			continue;
		}
		Puff.Velocity *= FMath::Exp(-6.0f * DeltaTime);
		Puff.Position += (Puff.Velocity + FVector(0.0f, 0.0f, Puff.Rise)) * DeltaTime;
		const float Size = Puff.Size * (1.0f + 1.8f * FMath::Sqrt(T));
		DustPool->UpdateInstanceTransform(Index, FTransform(PlaneFacing((Eye - Puff.Position).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), Puff.Seed * 360.0f), Puff.Position, FVector(Size * 0.01f)), true, false, true);
		const float Data[5] = { 1.0f - T, Puff.Seed, Puff.Color.X, Puff.Color.Y, Puff.Color.Z };
		DustPool->SetCustomData(Index, MakeArrayView(Data, 5), false);
	}
}

// ------------------------------------------------------------------------------------------------------------ camera shake

namespace
{
	TWeakObjectPtr<const APlayerCameraManager> ShakenCamera;
	TMap<const UFPSFireShakePattern*, FRotator> ShakeOffsets;  // a shot's and a blast's can run at the same time
}

void UFPSFireShakePattern::GetShakePatternInfoImpl(FCameraShakeInfo& OutInfo) const
{
	OutInfo.Duration = FCameraShakeDuration(Duration);
	OutInfo.BlendIn = BlendIn;
	OutInfo.BlendOut = Duration - BlendIn;
}

void UFPSFireShakePattern::StartShakePatternImpl(const FCameraShakePatternStartParams& Params)
{
	Time = 0.0f;
	Seed = FMath::FRandRange(0.0f, 100.0f);
	bFirstUpdate = true;
}

void UFPSFireShakePattern::UpdateShakePatternImpl(const FCameraShakePatternUpdateParams& Params, FCameraShakePatternUpdateResult& OutResult)
{
	// The first frame always shows the full kick, also when a frame takes longer than the whole shake.
	Time = bFirstUpdate ? FMath::Min(Params.DeltaTime, BlendIn) : Time + Params.DeltaTime;
	bFirstUpdate = false;
	const float Out = 1.0f - FMath::Clamp((Time - BlendIn) / (Duration - BlendIn), 0.0f, 1.0f);
	const float Strength = FMath::Min(Time / BlendIn, 1.0f) * Out * Out * Params.GetTotalScale();
	OutResult.Rotation = FRotator(PitchKick, SideNoise * FMath::PerlinNoise1D(Seed + Time * Frequency) * 2.0f, SideNoise * FMath::PerlinNoise1D(Seed + 37.0f + Time * Frequency) * 2.0f) * Strength;
	// Plain additive degrees, so that GetOffset can be taken off again exactly.
	OutResult.Flags = ECameraShakePatternUpdateResultFlags::SkipAutoScale | ECameraShakePatternUpdateResultFlags::SkipAutoPlaySpace;
	ShakeOffsets.Add(this, OutResult.Rotation);
}

bool UFPSFireShakePattern::IsFinishedImpl() const
{
	return Time >= Duration;
}

void UFPSFireShakePattern::TeardownShakePatternImpl()
{
	ShakeOffsets.Remove(this);
}

UFPSFireShake::UFPSFireShake(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bSingleInstance = true;
	SetRootShakePattern(CreateDefaultSubobject<UFPSFireShakePattern>(TEXT("Pattern")));
}

void UFPSFireShake::Play(APlayerController* Controller, float Scale)
{
	if (Controller && Controller->IsLocalController() && Controller->PlayerCameraManager && Scale * FireShakeScale > 0.0f)
	{
		ShakenCamera = Controller->PlayerCameraManager;
		Controller->PlayerCameraManager->StartCameraShake(UFPSFireShake::StaticClass(), Scale * FireShakeScale);
	}
}

FRotator UFPSFireShake::GetOffset(const APlayerController* Controller)
{
	FRotator Total = FRotator::ZeroRotator;
	if (Controller && ShakenCamera == Controller->PlayerCameraManager)
	{
		for (const TPair<const UFPSFireShakePattern*, FRotator>& Shake : ShakeOffsets)
		{
			Total += Shake.Value;
		}
	}
	return Total;
}

UFPSBlastShake::UFPSBlastShake(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	UFPSFireShakePattern* Pattern = CreateDefaultSubobject<UFPSFireShakePattern>(TEXT("Pattern"));
	Pattern->PitchKick = 1.6f;
	Pattern->SideNoise = 2.6f;
	Pattern->Frequency = 15.0f;
	Pattern->Duration = 0.65f;
	SetRootShakePattern(Pattern);
}

void UFPSBlastShake::Play(APlayerController* Controller, float Scale)
{
	ShakenCamera = Controller->PlayerCameraManager;
	Controller->PlayerCameraManager->StartCameraShake(UFPSBlastShake::StaticClass(), Scale);
}

// ------------------------------------------------------------------------------------------------------------ test

void UFPSShotEffects::TickGrenadeTest(float DeltaTime)
{
	// On the range: hold a frag (the arc), throw it, watch it go off; the same with a flashbang, thrown close by.
	// Run with -benchmark -fps=60 like the shot test.
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AFPSCharacter* Player = PC ? Cast<AFPSCharacter>(PC->GetPawn()) : nullptr;
	UFPSEquipmentComponent* Equipment = Player ? Player->GetEquipmentComponent() : nullptr;
	if (!Equipment || !PC->PlayerCameraManager)
	{
		return;
	}
#if WITH_EDITOR
	if (TestFrame < 0 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		TestTime = FMath::Min(TestTime, 5.0f);
	}
#endif
	if (TestTime > 2.0f && TestTime - DeltaTime <= 2.0f)
	{
		Explosion(Player->GetActorLocation() + FVector(-500.0f, 0.0f, -60.0f));  // gets the materials going
		TestBlasts = BlastCount;
	}
	TestTime += DeltaTime;
	if (TestTime < 8.0f)
	{
		Player->SetActorLocation(FVector(760.0f, 1500.0f, 100.0f), false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(-6.0f, -38.0f, 0.0f));
		return;
	}
	++TestFrame;
	auto Picture = [](const FString& Name)
	{
		const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("ShotTest"));
		FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir);
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(Dir, Name + TEXT(".png")), true, false);
	};
	const int32 FlashAt = 620;
	switch (TestFrame)
	{
	case 20: Equipment->StartCookingLethal(); break;
	case 80: Picture(TEXT("G_frag_arc")); break;
	case 90: Equipment->ReleaseAndThrowLethal(); break;
	case 106: Picture(TEXT("G_frag_throw")); break;
	case 140: Picture(TEXT("G_frag_fly")); break;
	case FlashAt: PC->SetControlRotation(FRotator(-30.0f, -38.0f, 0.0f)); Equipment->PrepareTactical(); break;
	case FlashAt + 40: Picture(TEXT("G_flash_arc")); break;
	case FlashAt + 41: Equipment->ReleaseTactical(); break;
	case 1250:
		UE_LOG(LogTemp, Log, TEXT("[ShotTest] done"));
		FGenericPlatformMisc::RequestExit(false);
		break;
	default: break;
	}
	if (BlastCount != TestBlasts)
	{
		TestBlasts = BlastCount;
		TestSince = 0;
		UE_LOG(LogTemp, Log, TEXT("[ShotTest] frame %d: grenade %d went off; health %.0f+%.0f, flashed %.2f, frags %d, flashbangs %d"), TestFrame, BlastCount - 1, Player->GetHealthComponent()->GetCurrentHealth(),
			Player->GetHealthComponent()->GetCurrentShield(), Player->GetFlashAmount(), Equipment->GetLethalCount(), Equipment->GetTacticalCount());
	}
	if (TestSince >= 0)
	{
		const TCHAR* Kind = TestFrame < FlashAt ? TEXT("frag") : TEXT("flash");
		for (const int32 Step : { 0, 2, 5, 10, 20, 45, 90, 150, 220 })
		{
			if (TestSince == Step)
			{
				Picture(FString::Printf(TEXT("G_%s_t%03d"), Kind, Step));
				UE_LOG(LogTemp, Log, TEXT("[ShotTest] %s +%d: flashed %.2f"), Kind, Step, Player->GetFlashAmount());
			}
		}
		++TestSince;
	}
}

void UFPSShotEffects::TickShotTest(float DeltaTime)
{
	// Stand in front of the tall cover wall on the range, fire once, and take a picture of every frame that matters.
	// Run with -benchmark -fps=60, so that a frame is 1/60 s of game time however long it takes to draw.
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AFPSCharacter* Player = PC ? Cast<AFPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Player || !PC->PlayerCameraManager)
	{
		return;
	}
#if WITH_EDITOR
	// The first run compiles the effect materials; until that is finished they draw nothing.
	if (TestFrame < 0 && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		TestTime = FMath::Min(TestTime, 5.0f);
	}
	if (TestTime > 2.0f && TestTime - DeltaTime <= 2.0f)
	{
		MuzzleFlash(Player->GetCurrentWeapon(), false);  // gets the pools, and so their materials, going
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, Player->GetActorLocation(), Player->GetActorLocation() - FVector(0.0f, 0.0f, 300.0f), ECC_Visibility, FCollisionQueryParams(NAME_None, false, Player)))
		{
			Impact(Hit, -FVector::UpVector);
		}
	}
#endif
	TestTime += DeltaTime;
	if (TestTime < 8.0f)
	{
		Player->SetActorLocation(FVector(980.0f, 1500.0f, 100.0f), false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(-9.0f, 0.0f, 0.0f));
		return;
	}
	++TestFrame;
	auto Picture = [](const FString& Name)
	{
		const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("ShotTest"));
		FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir);
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(Dir, Name + TEXT(".png")), true, false);
	};
	// Every 120 frames: 0 a single shot, 1 a burst, 2 the same aimed down the sights, 3 a burst seen from a step back
	const int32 Round = TestFrame / 120, Frame = TestFrame % 120;
	if (Round >= 4)
	{
		if (Round == 4 && Frame == 0)
		{
			UE_LOG(LogTemp, Log, TEXT("[ShotTest] done"));
			FGenericPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (Frame == 0)
	{
		Round == 2 ? Player->StartADS() : Player->StopADS();
		if (Round == 3)
		{
			Player->SetActorLocation(FVector(760.0f, 1500.0f, 100.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	if (Frame == 39)
	{
		Picture(FString::Printf(TEXT("R%d_before"), Round));
	}
	if (Frame == 40)
	{
		Player->StartFire();
	}
	if (Frame == (Round == 0 ? 41 : 64))
	{
		Player->StopFire();
	}
	for (const int32 Step : { 40, 41, 42, 44, 48, 53, 64, 100 })
	{
		if (Frame == Step)
		{
			Picture(FString::Printf(TEXT("R%d_f%02d"), Round, Step - 40));
			const FRotator View = PC->PlayerCameraManager->GetCameraRotation(), Offset = UFPSFireShake::GetOffset(PC);
			UE_LOG(LogTemp, Log, TEXT("[ShotTest] round %d frame %d: view pitch %.2f yaw %.2f, control pitch %.2f, shake %.2f/%.2f/%.2f, fov %.1f"), Round, Step - 40, FRotator::NormalizeAxis(View.Pitch), View.Yaw,
				FRotator::NormalizeAxis(PC->GetControlRotation().Pitch), Offset.Pitch, Offset.Yaw, Offset.Roll, PC->PlayerCameraManager->GetFOVAngle());
		}
	}
}
