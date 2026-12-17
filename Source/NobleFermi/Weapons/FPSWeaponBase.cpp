#include "Weapons/FPSWeaponBase.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Weapons/FPSWeaponDataAsset.h"
#include "Combat/FPSMeleeComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSShotEffects.h"
#include "Combat/FPSBallisticTracer.h"
#include "Combat/FPSFermiTimeBubble.h"
#include "Combat/FPSFermiDecoyActor.h"
#include "Combat/FPSRangeTarget.h"
#include "BodyMechanics/FPSHumanBones.h"
#include "Weapons/FPSDilatedBulletActor.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Radar/FPSRadarSubsystem.h"
#include "Multiplayer/FPSPlayerState.h"
#include "Weapons/FPSGunsmithComponent.h"
#include "Weapons/FPSMagazineComponent.h"
#include "Character/FPSCharacter.h"
#include "UI/FPSHUDWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMeshSocket.h"
#include "ProceduralMeshComponent.h"

namespace
{
static void AddBoxToProcMeshBuffers(
	TArray<FVector>& Vertices,
	TArray<int32>& Triangles,
	TArray<FVector>& Normals,
	TArray<FVector2D>& UVs,
	TArray<FColor>& Colors,
	const FVector& Center,
	const FVector& HalfExtent,
	const FRotator& Rotation,
	const FColor& Color)
{
	const FQuat Q = Rotation.Quaternion();

	const FVector C[8] = {
		Q.RotateVector(FVector( HalfExtent.X, -HalfExtent.Y, -HalfExtent.Z)) + Center, // 0: Front Bottom Left
		Q.RotateVector(FVector( HalfExtent.X,  HalfExtent.Y, -HalfExtent.Z)) + Center, // 1: Front Bottom Right
		Q.RotateVector(FVector( HalfExtent.X,  HalfExtent.Y,  HalfExtent.Z)) + Center, // 2: Front Top Right
		Q.RotateVector(FVector( HalfExtent.X, -HalfExtent.Y,  HalfExtent.Z)) + Center, // 3: Front Top Left
		Q.RotateVector(FVector(-HalfExtent.X, -HalfExtent.Y, -HalfExtent.Z)) + Center, // 4: Back Bottom Left
		Q.RotateVector(FVector(-HalfExtent.X,  HalfExtent.Y, -HalfExtent.Z)) + Center, // 5: Back Bottom Right
		Q.RotateVector(FVector(-HalfExtent.X,  HalfExtent.Y,  HalfExtent.Z)) + Center, // 6: Back Top Right
		Q.RotateVector(FVector(-HalfExtent.X, -HalfExtent.Y,  HalfExtent.Z)) + Center  // 7: Back Top Left
	};

	auto AddQuad = [&](int32 i0, int32 i1, int32 i2, int32 i3, const FVector& Normal)
	{
		const int32 StartIdx = Vertices.Num();

		Vertices.Add(C[i0]);
		Vertices.Add(C[i1]);
		Vertices.Add(C[i2]);
		Vertices.Add(C[i3]);

		Normals.Add(Normal);
		Normals.Add(Normal);
		Normals.Add(Normal);
		Normals.Add(Normal);

		UVs.Add(FVector2D(0.0f, 0.0f));
		UVs.Add(FVector2D(1.0f, 0.0f));
		UVs.Add(FVector2D(1.0f, 1.0f));
		UVs.Add(FVector2D(0.0f, 1.0f));

		Colors.Add(Color);
		Colors.Add(Color);
		Colors.Add(Color);
		Colors.Add(Color);

		Triangles.Add(StartIdx + 0);
		Triangles.Add(StartIdx + 1);
		Triangles.Add(StartIdx + 2);

		Triangles.Add(StartIdx + 0);
		Triangles.Add(StartIdx + 2);
		Triangles.Add(StartIdx + 3);
	};

	AddQuad(0, 1, 2, 3, Q.RotateVector(FVector( 1.0f,  0.0f,  0.0f))); // Front (+X)
	AddQuad(5, 4, 7, 6, Q.RotateVector(FVector(-1.0f,  0.0f,  0.0f))); // Back (-X)
	AddQuad(1, 5, 6, 2, Q.RotateVector(FVector( 0.0f,  1.0f,  0.0f))); // Right (+Y)
	AddQuad(4, 0, 3, 7, Q.RotateVector(FVector( 0.0f, -1.0f,  0.0f))); // Left (-Y)
	AddQuad(3, 2, 6, 7, Q.RotateVector(FVector( 0.0f,  0.0f,  1.0f))); // Top (+Z)
	AddQuad(4, 5, 1, 0, Q.RotateVector(FVector( 0.0f,  0.0f, -1.0f))); // Bottom (-Z)
}
} // namespace

AFPSWeaponBase::AFPSWeaponBase()
{
	PrimaryActorTick.bCanEverTick = true;

	WeaponMesh = CreateDefaultSubobject<USceneComponent>(TEXT("WeaponMesh"));
	RootComponent = WeaponMesh;
	WeaponMesh->SetMobility(EComponentMobility::Movable);

	// Guaranteed 3D Procedural Carbine Geometry (100% immune to missing uncooked uasset meshes in packaged builds)
	CarbineProcMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CarbineProcMesh"));
	CarbineProcMesh->SetupAttachment(WeaponMesh);
	CarbineProcMesh->SetMobility(EComponentMobility::Movable);
	CarbineProcMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CarbineProcMesh->SetCastShadow(true);
	CarbineProcMesh->bCastDynamicShadow = true;
	CarbineProcMesh->SetOwnerNoSee(false);
	CarbineProcMesh->SetOnlyOwnerSee(false);
	CarbineProcMesh->SetHiddenInGame(false);
	CarbineProcMesh->SetVisibility(true, true);

	GunsmithComponent = CreateDefaultSubobject<UFPSGunsmithComponent>(TEXT("GunsmithComponent"));
	MagazineHandling = CreateDefaultSubobject<UFPSMagazineComponent>(TEXT("MagazineHandling"));

	// Find standard basic shape assets for procedural 3D model
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	UStaticMesh* CubeMesh = CubeFinder.Succeeded() ? CubeFinder.Object : nullptr;
	UStaticMesh* CylinderMesh = CylinderFinder.Succeeded() ? CylinderFinder.Object : nullptr;
	UStaticMesh* SphereMesh = SphereFinder.Succeeded() ? SphereFinder.Object : nullptr;
	UMaterialInterface* BaseMat = BaseMatFinder.Succeeded() ? BaseMatFinder.Object : nullptr;

	auto SetupMeshComp = [this, BaseMat](TObjectPtr<UStaticMeshComponent>& Comp, const TCHAR* Name, UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale)
	{
		Comp = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(WeaponMesh);
		Comp->SetMobility(EComponentMobility::Movable);
		if (Mesh) Comp->SetStaticMesh(Mesh);
		if (BaseMat) Comp->SetMaterial(0, BaseMat);
		Comp->SetRelativeLocation(Loc);
		Comp->SetRelativeRotation(Rot);
		Comp->SetRelativeScale3D(Scale);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(true);
	};

	// 1. Lower & Upper Receiver (22cm x 3.8cm x 5.6cm)
	SetupMeshComp(ReceiverMesh, TEXT("ReceiverMesh"), CubeMesh, FVector(4.0f, 0.0f, 0.0f), FRotator::ZeroRotator, FVector(0.22f, 0.038f, 0.056f));

	// 2. Picatinny Top Rail (36cm x 2.4cm x 0.8cm)
	SetupMeshComp(TopRailMesh, TEXT("TopRailMesh"), CubeMesh, FVector(10.0f, 0.0f, 3.2f), FRotator::ZeroRotator, FVector(0.36f, 0.024f, 0.008f));

	// 3. Handguard (20cm x 4.2cm x 4.6cm)
	SetupMeshComp(HandguardMesh, TEXT("HandguardMesh"), CubeMesh, FVector(25.0f, 0.0f, 0.2f), FRotator::ZeroRotator, FVector(0.20f, 0.042f, 0.046f));

	// 4. Barrel (38cm long, cylinder aligned along X axis)
	SetupMeshComp(BarrelMesh, TEXT("BarrelMesh"), CylinderMesh, FVector(28.0f, 0.0f, 0.3f), FRotator(90.0f, 0.0f, 0.0f), FVector(0.016f, 0.016f, 0.38f));

	// 5. Muzzle Compensator / Birdcage Flash Hider (4cm long, 2.4cm diameter)
	SetupMeshComp(MuzzleCompMesh, TEXT("MuzzleCompMesh"), CylinderMesh, FVector(48.5f, 0.0f, 0.3f), FRotator(90.0f, 0.0f, 0.0f), FVector(0.024f, 0.024f, 0.04f));

	// 6. Pistol Grip (Angled back 18 deg)
	SetupMeshComp(GripMesh, TEXT("GripMesh"), CubeMesh, FVector(-1.5f, 0.0f, -8.0f), FRotator(-18.0f, 0.0f, 0.0f), FVector(0.042f, 0.032f, 0.12f));

	// 7. Buffer Tube & Buttstock
	SetupMeshComp(BufferTubeMesh, TEXT("BufferTubeMesh"), CylinderMesh, FVector(-15.0f, 0.0f, 0.8f), FRotator(90.0f, 0.0f, 0.0f), FVector(0.026f, 0.026f, 0.16f));
	SetupMeshComp(StockMesh, TEXT("StockMesh"), CubeMesh, FVector(-20.0f, 0.0f, -1.0f), FRotator(-4.0f, 0.0f, 0.0f), FVector(0.12f, 0.036f, 0.13f));

	// 8. Magazine Assembly (Root scene component + Mesh for procedural reload translation)
	MagazineBaseLoc = FVector(8.0f, 0.0f, -2.8f);
	MagazineRoot = CreateDefaultSubobject<USceneComponent>(TEXT("MagazineRoot"));
	MagazineRoot->SetupAttachment(WeaponMesh);
	MagazineRoot->SetRelativeLocation(MagazineBaseLoc);

	MagazineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MagazineMesh"));
	MagazineMesh->SetupAttachment(MagazineRoot);
	MagazineMesh->SetMobility(EComponentMobility::Movable);
	if (CubeMesh) MagazineMesh->SetStaticMesh(CubeMesh);
	if (BaseMat) MagazineMesh->SetMaterial(0, BaseMat);
	MagazineMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -7.5f));
	MagazineMesh->SetRelativeRotation(FRotator(8.0f, 0.0f, 0.0f));
	MagazineMesh->SetRelativeScale3D(FVector(0.065f, 0.025f, 0.16f));
	MagazineMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MagazineMesh->SetCastShadow(true);

	// 9. Reflex Optic Sight (Mount + Frame Hood + Glowing Reticle Dot at Z = +6.8cm)
	SetupMeshComp(SightBaseMesh, TEXT("SightBaseMesh"), CubeMesh, FVector(5.0f, 0.0f, 4.2f), FRotator::ZeroRotator, FVector(0.07f, 0.026f, 0.012f));
	SetupMeshComp(SightHoodMesh, TEXT("SightHoodMesh"), CubeMesh, FVector(5.0f, 0.0f, 8.8f), FRotator::ZeroRotator, FVector(0.05f, 0.036f, 0.008f));
	SetupMeshComp(ReticleDotMesh, TEXT("ReticleDotMesh"), SphereMesh, FVector(5.0f, 0.0f, 6.8f), FRotator::ZeroRotator, FVector(0.007f, 0.007f, 0.007f));

	// 10. Front Iron Sight Post & Tritium Pip (Co-witnessed at Z = +6.2cm)
	SetupMeshComp(FrontSightPostMesh, TEXT("FrontSightPostMesh"), CubeMesh, FVector(33.0f, 0.0f, 4.6f), FRotator::ZeroRotator, FVector(0.015f, 0.012f, 0.030f));
	SetupMeshComp(FrontSightDotMesh, TEXT("FrontSightDotMesh"), SphereMesh, FVector(33.0f, 0.0f, 6.2f), FRotator::ZeroRotator, FVector(0.005f, 0.005f, 0.005f));

	// 11. 3D AK-47 Rifle Mesh (aligned 1:1 with weapon_r bone socket on SK_BaseMale)
	AK47StaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AK47StaticMesh"));
	AK47StaticMesh->SetupAttachment(WeaponMesh);
	AK47StaticMesh->SetMobility(EComponentMobility::Movable);
	AK47StaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AK47StaticMesh->SetCastShadow(true);
	AK47StaticMesh->SetRelativeLocation(FVector::ZeroVector);
	AK47StaticMesh->SetRelativeRotation(FRotator::ZeroRotator);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> AK47MeshFinder(TEXT("/Game/Characters/BaseMale/SM_AK47.SM_AK47"));
	if (AK47MeshFinder.Succeeded())
	{
		AK47StaticMesh->SetStaticMesh(AK47MeshFinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> AKSteelMatFinder(TEXT("/Game/Characters/BaseMale/Materials/M_AK47_Steel.M_AK47_Steel"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> AKWoodMatFinder(TEXT("/Game/Characters/BaseMale/Materials/M_AK47_Wood.M_AK47_Wood"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> AKBakeMatFinder(TEXT("/Game/Characters/BaseMale/Materials/M_AK47_Bakelite.M_AK47_Bakelite"));
	if (AKSteelMatFinder.Succeeded()) AK47StaticMesh->SetMaterial(0, AKSteelMatFinder.Object);
	if (AKWoodMatFinder.Succeeded()) AK47StaticMesh->SetMaterial(1, AKWoodMatFinder.Object);
	if (AKBakeMatFinder.Succeeded()) AK47StaticMesh->SetMaterial(2, AKBakeMatFinder.Object);
}

void AFPSWeaponBase::BeginPlay()
{
	Super::BeginPlay();

	// Construct guaranteed procedural 3D NF-98 carbine geometry
	BuildProceduralCarbineGeometry();

	// ApplyWeaponDataAsset deferred to end of BeginPlay

	if (AK47StaticMesh && !AK47StaticMesh->GetStaticMesh())
	{
		UStaticMesh* LoadedAK47 = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Characters/BaseMale/SM_AK47.SM_AK47"));
		if (LoadedAK47)
		{
			AK47StaticMesh->SetStaticMesh(LoadedAK47);
		}
	}

	// Hide low-poly blockout mesh and use high-detail procedural Kalashnikov assault rifle
	if (AK47StaticMesh)
	{
		AK47StaticMesh->SetVisibility(false);
		AK47StaticMesh->SetHiddenInGame(true);
	}
	if (CarbineProcMesh)
	{
		CarbineProcMesh->SetVisibility(true, true);
		CarbineProcMesh->SetHiddenInGame(false);
		CarbineProcMesh->SetOnlyOwnerSee(false);
		CarbineProcMesh->SetOwnerNoSee(false);
		CarbineProcMesh->SetCastShadow(true);
	}

	// Hide legacy basic shape static mesh components to avoid rendering duplicate or empty shapes
	TArray<UStaticMeshComponent*> LegacyBasicParts = {
		ReceiverMesh, TopRailMesh, HandguardMesh, BarrelMesh, MuzzleCompMesh,
		GripMesh, BufferTubeMesh, StockMesh, MagazineMesh, SightBaseMesh,
		SightHoodMesh, ReticleDotMesh, FrontSightPostMesh, FrontSightDotMesh
	};
	for (UStaticMeshComponent* Comp : LegacyBasicParts)
	{
		if (Comp) Comp->SetVisibility(false);
	}

	// Initialize tactical dynamic material finishes
	auto ApplyCompColor = [](UStaticMeshComponent* Comp, const FLinearColor& Color)
	{
		if (Comp)
		{
			UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(0);
			if (MID)
			{
				MID->SetVectorParameterValue(TEXT("Color"), Color);
			}
		}
	};

	ApplyCompColor(ReceiverMesh, FLinearColor(0.06f, 0.065f, 0.075f));
	ApplyCompColor(TopRailMesh, FLinearColor(0.035f, 0.035f, 0.04f));
	ApplyCompColor(BufferTubeMesh, FLinearColor(0.035f, 0.035f, 0.04f));
	ApplyCompColor(BarrelMesh, FLinearColor(0.03f, 0.03f, 0.035f));
	ApplyCompColor(MuzzleCompMesh, FLinearColor(0.025f, 0.025f, 0.03f));
	ApplyCompColor(HandguardMesh, FLinearColor(0.05f, 0.052f, 0.055f));
	ApplyCompColor(GripMesh, FLinearColor(0.04f, 0.04f, 0.045f));
	ApplyCompColor(StockMesh, FLinearColor(0.045f, 0.045f, 0.05f));
	ApplyCompColor(MagazineMesh, FLinearColor(0.035f, 0.035f, 0.038f));
	ApplyCompColor(SightBaseMesh, FLinearColor(0.03f, 0.03f, 0.035f));
	ApplyCompColor(SightHoodMesh, FLinearColor(0.03f, 0.03f, 0.035f));
	ApplyCompColor(FrontSightPostMesh, FLinearColor(0.035f, 0.035f, 0.04f));

	// High-intensity emissive reflex red dot reticle (creates vibrant optic bloom)
	ApplyCompColor(ReticleDotMesh, FLinearColor(15.0f, 0.02f, 0.02f));
	// Glowing green tritium night-sight pip
	ApplyCompColor(FrontSightDotMesh, FLinearColor(0.1f, 12.0f, 0.1f));

	if (GunsmithComponent)
	{
		GunsmithComponent->ApplyModifiersToWeapon(this);
		MagazineCapacity += GunsmithComponent->GetTotalMagazineCapacityBonus();
		TacticalReloadDuration *= GunsmithComponent->GetTotalReloadDurationMultiplier();
		EmptyReloadDuration *= GunsmithComponent->GetTotalReloadDurationMultiplier();
	}

	CurrentAmmo = MagazineCapacity;
	ReserveAmmo = MaxReserveAmmo;
	CurrentSpread = HipfireMinSpread;
	CurrentState = EFPSWeaponState::Idle;
	CurrentADSAlpha = 0.0f;

	// Load authentic audio defaults if not overridden in blueprint
	if (!FireSound)
	{
		FireSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Fire/A_Carbine_556_Single_Shot.A_Carbine_556_Single_Shot"));
		if (!FireSound)
		{
			FireSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Fire/A_Carbine_556_Fire_Unsuppressed.A_Carbine_556_Fire_Unsuppressed"));
		}
	}
	if (!ShellDropSound)
	{
		ShellDropSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/A_Shell_Casing_Drop.A_Shell_Casing_Drop"));
	}
	if (!ReloadSound)
	{
		ReloadSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Reloads/A_Reload_Phase2_MagRelease_TopCover.A_Reload_Phase2_MagRelease_TopCover"));
	}
	if (!DryFireSound)
	{
		DryFireSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Reloads/A_Weapon_DryFire_Click.A_Weapon_DryFire_Click"));
	}

	if (WeaponDataAsset)
	{
		ApplyWeaponDataAsset(WeaponDataAsset);
	}

	APawn* PawnOwner = Cast<APawn>(GetOwner());
	if (PawnOwner)
	{
		LastControlRot = PawnOwner->GetControlRotation();
	}
}

void AFPSWeaponBase::BuildProceduralCarbineGeometry()
{
	if (!CarbineProcMesh) return;

	CarbineProcMesh->ClearAllMeshSections();

	// =========================================================================
	// SECTION 0: Blued Gunmetal Carbon Steel Components (Milled Receiver, Barrel, Sights)
	// =========================================================================
	TArray<FVector> Vertices0;
	TArray<int32> Triangles0;
	TArray<FVector> Normals0;
	TArray<FVector2D> UVs0;
	TArray<FColor> Colors0;
	TArray<FProcMeshTangent> Tangents0;

	// 1. Lower Receiver Housing (origin at pistol grip contact point)
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(4.5f, 0.0f, -0.6f), FVector(12.5f, 1.8f, 2.2f), FRotator::ZeroRotator, FColor(28, 30, 32, 255));

	// 2. Stamped Ribbed Steel Dust Cover (curved upper housing)
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(2.8f, 0.0f, 2.2f), FVector(10.8f, 1.7f, 1.4f), FRotator::ZeroRotator, FColor(34, 36, 40, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(2.8f, 0.0f, 3.2f), FVector(9.5f, 1.2f, 0.6f), FRotator::ZeroRotator, FColor(26, 28, 30, 255));

	// 3. Bolt Carrier & Right Charging Handle
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(3.2f, 1.9f, 1.8f), FVector(1.4f, 0.9f, 0.45f), FRotator(0.0f, 15.0f, 0.0f), FColor(45, 48, 52, 255));
	// Fire Selector Switch (right side)
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(0.5f, 1.95f, 0.2f), FVector(3.6f, 0.2f, 0.5f), FRotator(-16.0f, 0.0f, 0.0f), FColor(24, 26, 28, 255));

	// 4. Trigger Guard & Curved Steel Trigger
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(1.8f, 0.0f, -3.8f), FVector(3.2f, 0.45f, 0.25f), FRotator::ZeroRotator, FColor(20, 20, 22, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(2.2f, 0.0f, -2.6f), FVector(0.5f, 0.25f, 1.0f), FRotator(-20.0f, 0.0f, 0.0f), FColor(40, 42, 45, 255));

	// 5. Gas Tube & Stepped Barrel
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(21.5f, 0.0f, 2.2f), FVector(8.5f, 0.95f, 0.95f), FRotator::ZeroRotator, FColor(30, 32, 35, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(34.0f, 0.0f, 0.6f), FVector(17.5f, 0.85f, 0.85f), FRotator::ZeroRotator, FColor(26, 28, 30, 255));
	// Gas Block & Bayonet Lug
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(36.5f, 0.0f, 1.5f), FVector(2.0f, 0.95f, 1.8f), FRotator::ZeroRotator, FColor(24, 25, 28, 255));

	// 6. Iconic 45-Degree Slanted AKM Muzzle Compensator
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(52.8f, 0.0f, 0.6f), FVector(1.8f, 1.05f, 1.05f), FRotator(0.0f, 0.0f, 0.0f), FColor(20, 22, 24, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(53.6f, 0.0f, 1.2f), FVector(0.8f, 0.95f, 0.4f), FRotator(-40.0f, 0.0f, 0.0f), FColor(16, 18, 20, 255));

	// 7. Hooded Front Sight Tower & Rear Tangent Leaf Sight
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(48.5f, 0.0f, 2.2f), FVector(1.2f, 0.8f, 2.2f), FRotator::ZeroRotator, FColor(22, 24, 26, 255));
	// Circular Front Sight Protective Ears
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(48.5f, -0.75f, 3.6f), FVector(1.0f, 0.2f, 1.2f), FRotator::ZeroRotator, FColor(20, 20, 22, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(48.5f, 0.75f, 3.6f), FVector(1.0f, 0.2f, 1.2f), FRotator::ZeroRotator, FColor(20, 20, 22, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(48.5f, 0.0f, 3.5f), FVector(0.35f, 0.35f, 1.0f), FRotator::ZeroRotator, FColor(18, 18, 20, 255));
	// Rear Tangent Sight Block & Leaf
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(13.2f, 0.0f, 3.2f), FVector(3.2f, 0.9f, 0.85f), FRotator::ZeroRotator, FColor(24, 25, 28, 255));

	// 8. Steel Buttplate & Rear Trunnion
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(-8.6f, 0.0f, 0.2f), FVector(2.4f, 1.5f, 1.8f), FRotator::ZeroRotator, FColor(28, 30, 32, 255));
	AddBoxToProcMeshBuffers(Vertices0, Triangles0, Normals0, UVs0, Colors0,
		FVector(-28.2f, 0.0f, -1.8f), FVector(0.8f, 1.65f, 6.2f), FRotator(-4.0f, 0.0f, 0.0f), FColor(22, 24, 26, 255));

	CarbineProcMesh->CreateMeshSection(0, Vertices0, Triangles0, Normals0, UVs0, Colors0, Tangents0, false);

	// =========================================================================
	// SECTION 1: Russian Birch Wood Furniture (Upper & Lower Handguard, Buttstock, Grip)
	// =========================================================================
	TArray<FVector> Vertices1;
	TArray<int32> Triangles1;
	TArray<FVector> Normals1;
	TArray<FVector2D> UVs1;
	TArray<FColor> Colors1;
	TArray<FProcMeshTangent> Tangents1;

	// 1. Contoured Lower Handguard with Palm Swell
	AddBoxToProcMeshBuffers(Vertices1, Triangles1, Normals1, UVs1, Colors1,
		FVector(21.8f, 0.0f, -0.6f), FVector(9.2f, 1.85f, 1.6f), FRotator::ZeroRotator, FColor(135, 75, 35, 255));
	// Upper Handguard around Gas Tube with Cooling Vents
	AddBoxToProcMeshBuffers(Vertices1, Triangles1, Normals1, UVs1, Colors1,
		FVector(21.0f, 0.0f, 2.1f), FVector(7.8f, 1.6f, 1.2f), FRotator::ZeroRotator, FColor(140, 80, 38, 255));

	// 2. Contoured Russian Birch Buttstock with Comb
	AddBoxToProcMeshBuffers(Vertices1, Triangles1, Normals1, UVs1, Colors1,
		FVector(-18.5f, 0.0f, -0.8f), FVector(8.8f, 1.6f, 4.6f), FRotator(-3.5f, 0.0f, 0.0f), FColor(130, 70, 32, 255));
	AddBoxToProcMeshBuffers(Vertices1, Triangles1, Normals1, UVs1, Colors1,
		FVector(-16.0f, 0.0f, 0.8f), FVector(6.0f, 1.4f, 1.6f), FRotator(0.0f, 0.0f, 0.0f), FColor(138, 76, 36, 255));

	// 3. Ergonomic Contoured Pistol Grip with Finger Ridges
	AddBoxToProcMeshBuffers(Vertices1, Triangles1, Normals1, UVs1, Colors1,
		FVector(-1.8f, 0.0f, -6.8f), FVector(2.1f, 1.5f, 5.8f), FRotator(-19.0f, 0.0f, 0.0f), FColor(125, 65, 30, 255));

	CarbineProcMesh->CreateMeshSection(1, Vertices1, Triangles1, Normals1, UVs1, Colors1, Tangents1, false);

	// =========================================================================
	// SECTION 2: Iconic 7.62x39mm Curved 30-Round Banana Magazine
	// =========================================================================
	TArray<FVector> Vertices2;
	TArray<int32> Triangles2;
	TArray<FVector> Normals2;
	TArray<FVector2D> UVs2;
	TArray<FColor> Colors2;
	TArray<FProcMeshTangent> Tangents2;

	// Curved Segment 1: Upper Mag Well
	AddBoxToProcMeshBuffers(Vertices2, Triangles2, Normals2, UVs2, Colors2,
		FVector(8.5f, 0.0f, -5.5f), FVector(3.2f, 1.25f, 3.8f), FRotator(5.0f, 0.0f, 0.0f), FColor(45, 28, 18, 255));
	// Curved Segment 2: Mid Arc
	AddBoxToProcMeshBuffers(Vertices2, Triangles2, Normals2, UVs2, Colors2,
		FVector(9.8f, 0.0f, -12.2f), FVector(3.3f, 1.2f, 3.8f), FRotator(15.0f, 0.0f, 0.0f), FColor(42, 26, 16, 255));
	// Curved Segment 3: Lower Base Arc
	AddBoxToProcMeshBuffers(Vertices2, Triangles2, Normals2, UVs2, Colors2,
		FVector(12.2f, 0.0f, -18.6f), FVector(3.4f, 1.15f, 3.5f), FRotator(25.0f, 0.0f, 0.0f), FColor(38, 24, 15, 255));
	// Steel Magazine Floorplate
	AddBoxToProcMeshBuffers(Vertices2, Triangles2, Normals2, UVs2, Colors2,
		FVector(14.2f, 0.0f, -22.2f), FVector(3.8f, 1.25f, 0.5f), FRotator(25.0f, 0.0f, 0.0f), FColor(22, 24, 26, 255));
	// Horizontal Strengthening Ribs
	AddBoxToProcMeshBuffers(Vertices2, Triangles2, Normals2, UVs2, Colors2,
		FVector(9.2f, 0.0f, -8.5f), FVector(3.4f, 1.35f, 0.35f), FRotator(8.0f, 0.0f, 0.0f), FColor(48, 30, 20, 255));
	AddBoxToProcMeshBuffers(Vertices2, Triangles2, Normals2, UVs2, Colors2,
		FVector(10.8f, 0.0f, -15.0f), FVector(3.5f, 1.3f, 0.35f), FRotator(18.0f, 0.0f, 0.0f), FColor(48, 30, 20, 255));

	CarbineProcMesh->CreateMeshSection(2, Vertices2, Triangles2, Normals2, UVs2, Colors2, Tangents2, false);

	// =========================================================================
	// SECTION 3: High-Visibility Tritium Night-Sight Pip
	// =========================================================================
	TArray<FVector> Vertices3;
	TArray<int32> Triangles3;
	TArray<FVector> Normals3;
	TArray<FVector2D> UVs3;
	TArray<FColor> Colors3;
	TArray<FProcMeshTangent> Tangents3;

	// Center Glowing Tritium Pip on Front Sight
	AddBoxToProcMeshBuffers(Vertices3, Triangles3, Normals3, UVs3, Colors3,
		FVector(48.5f, 0.0f, 4.3f), FVector(0.25f, 0.25f, 0.35f), FRotator::ZeroRotator, FColor(50, 255, 80, 255));

	CarbineProcMesh->CreateMeshSection(3, Vertices3, Triangles3, Normals3, UVs3, Colors3, Tangents3, false);

	// Apply PBR Materials to All Sections
	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!BaseMat)
	{
		BaseMat = UMaterial::GetDefaultMaterial(MD_Surface);
	}
	if (BaseMat)
	{
		// Slot 0: Blued Gunmetal Carbon Steel
		if (UMaterialInstanceDynamic* SteelMID = CarbineProcMesh->CreateDynamicMaterialInstance(0, BaseMat))
		{
			SteelMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.045f, 0.048f, 0.052f, 1.0f));
			SteelMID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.045f, 0.048f, 0.052f, 1.0f));
			SteelMID->SetScalarParameterValue(TEXT("Roughness"), 0.35f);
			SteelMID->SetScalarParameterValue(TEXT("Metallic"), 0.95f);
		}

		// Slot 1: Russian Birch Wood Furniture
		if (UMaterialInstanceDynamic* WoodMID = CarbineProcMesh->CreateDynamicMaterialInstance(1, BaseMat))
		{
			WoodMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.38f, 0.18f, 0.07f, 1.0f));
			WoodMID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.38f, 0.18f, 0.07f, 1.0f));
			WoodMID->SetScalarParameterValue(TEXT("Roughness"), 0.52f);
			WoodMID->SetScalarParameterValue(TEXT("Metallic"), 0.05f);
		}

		// Slot 2: Authentic Bakelite / Steel Ribbed Magazine
		if (UMaterialInstanceDynamic* MagMID = CarbineProcMesh->CreateDynamicMaterialInstance(2, BaseMat))
		{
			MagMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.24f, 0.11f, 0.05f, 1.0f));
			MagMID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.24f, 0.11f, 0.05f, 1.0f));
			MagMID->SetScalarParameterValue(TEXT("Roughness"), 0.40f);
			MagMID->SetScalarParameterValue(TEXT("Metallic"), 0.30f);
		}

		// Slot 3: High-Intensity Glowing Tritium Pip
		if (UMaterialInstanceDynamic* PipMID = CarbineProcMesh->CreateDynamicMaterialInstance(3, BaseMat))
		{
			PipMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.1f, 16.0f, 0.2f, 1.0f));
			PipMID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.1f, 16.0f, 0.2f, 1.0f));
			PipMID->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(0.1f, 16.0f, 0.2f, 1.0f));
			PipMID->SetScalarParameterValue(TEXT("Emissive"), 12.0f);
		}
	}
}

void AFPSWeaponBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// 1. Dynamic spread recovery towards target min spread
	const float TargetSpread = bIsAimingDownSights ? ADSMinSpread : HipfireMinSpread;
	CurrentSpread = FMath::FInterpTo(CurrentSpread, TargetSpread, DeltaTime, RecoilRecoverySpeed);

	// 2. Smooth ADS Alpha interpolation
	const float TargetADSAlpha = bIsAimingDownSights ? 1.0f : 0.0f;
	CurrentADSAlpha = FMath::FInterpTo(CurrentADSAlpha, TargetADSAlpha, DeltaTime, ADSSpeed);

	// 3. Physical Second-Order Spring-Damper Recoil Integration (Harmonic Oscillator)
	const float SpringStiffness = 185.0f;
	const float SpringDamping = 18.0f;

	// In small steps: below about 12 frames per second one big step makes the spring swing wider and wider.
	for (float TimeLeft = FMath::Min(DeltaTime, 0.25f); TimeLeft > 0.0f; TimeLeft -= 1.0f / 60.0f)
	{
		const float Step = FMath::Min(TimeLeft, 1.0f / 60.0f);
		const FVector LinearAccel = -SpringStiffness * RecoilOffsetLoc - SpringDamping * RecoilSpringVel;
		RecoilSpringVel += LinearAccel * Step;
		RecoilOffsetLoc += RecoilSpringVel * Step;

		const float PitchAccel = -SpringStiffness * RecoilOffsetRot.Pitch - SpringDamping * RecoilSpringRotVel.Pitch;
		const float YawAccel = -SpringStiffness * RecoilOffsetRot.Yaw - SpringDamping * RecoilSpringRotVel.Yaw;
		const float RollAccel = -SpringStiffness * RecoilOffsetRot.Roll - SpringDamping * RecoilSpringRotVel.Roll;
		RecoilSpringRotVel += FRotator(PitchAccel, YawAccel, RollAccel) * Step;
		RecoilOffsetRot += RecoilSpringRotVel * Step;
	}

	// 4. Mouse look sway inertia
	APawn* PawnOwner = Cast<APawn>(GetOwner());
	if (PawnOwner)
	{
		const FRotator CurrentControlRot = PawnOwner->GetControlRotation();
		FRotator DeltaRot = CurrentControlRot - LastControlRot;
		DeltaRot.Normalize();
		LastControlRot = CurrentControlRot;

		// Dampen weapon sway by 85% when aiming down sights and inject Lissajous breathing curve
		const float SwayDampener = FMath::Lerp(1.0f, 0.15f, CurrentADSAlpha);
		const float WorldTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		const float BreathPitch = FMath::Sin(WorldTime * 1.8f) * 0.22f * SwayDampener;
		const float BreathYaw = FMath::Cos(WorldTime * 0.9f) * 0.32f * SwayDampener;
		const FRotator TargetSway = FRotator(
			(-DeltaRot.Pitch * 0.7f * SwayDampener) + BreathPitch,
			(DeltaRot.Yaw * 0.7f * SwayDampener) + BreathYaw,
			DeltaRot.Yaw * 0.4f * SwayDampener
		);
		CurrentSwayRot = FMath::RInterpTo(CurrentSwayRot, TargetSway, DeltaTime, 14.0f);
	}

	// 5. Multi-Phase Procedural Reload Animation
	FVector ReloadOffsetLoc = FVector::ZeroVector;
	FRotator ReloadOffsetRot = FRotator::ZeroRotator;

	if (CurrentState == EFPSWeaponState::Reloading)
	{
		ReloadElapsedTime += DeltaTime;
		const float Alpha = FMath::Clamp(ReloadElapsedTime / ReloadDuration, 0.0f, 1.0f);

		// Weapon Cant & Tilt (Rolls 22 deg outward so magwell faces operator)
		const FVector CantLoc = FVector(-3.5f, 2.0f, -3.0f);
		const FRotator CantRot = FRotator(6.0f, -4.0f, 22.0f);

		float CantWeight = 0.0f;
		if (Alpha < 0.20f)
		{
			CantWeight = FMath::SmoothStep(0.0f, 0.20f, Alpha);
		}
		else if (Alpha <= 0.78f)
		{
			CantWeight = 1.0f;
		}
		else
		{
			CantWeight = 1.0f - FMath::SmoothStep(0.78f, 1.0f, Alpha);
		}
		ReloadOffsetLoc = CantLoc * CantWeight;
		ReloadOffsetRot = CantRot * CantWeight;

		// Magazine Movement
		if (MagazineHandling && MagazineHandling->IsWorking())
		{
			MagazineHandling->Update(Alpha);
		}
		else if (MagazineRoot)
		{
			FVector MagOffset = FVector::ZeroVector;
			FRotator MagRot = FRotator::ZeroRotator;

			if (Alpha >= 0.20f && Alpha < 0.42f)
			{
				// Phase 2: Mag Drop (ejects downward out of magwell)
				const float DropT = (Alpha - 0.20f) / (0.42f - 0.20f);
				MagOffset = FVector(-DropT * 2.0f, 0.0f, -DropT * 28.0f);
				MagRot = FRotator(DropT * 18.0f, 0.0f, 0.0f);
			}
			if (Alpha >= 0.22f && Alpha < 0.66f)
			{
				// Hide weapon MagazineRoot while hand_l pulls HeldMagComp from BeltMagComp_1 on the belt and guides it into the magwell
				MagazineRoot->SetVisibility(false, true);
			}
			else
			{
				MagazineRoot->SetVisibility(true, true);
				if (Alpha >= 0.66f && Alpha < 0.75f)
				{
					const float InsertT = FMath::Clamp((Alpha - 0.66f) / (0.75f - 0.66f), 0.0f, 1.0f);
					MagOffset = FVector(-(1.0f - InsertT) * 1.2f, 0.0f, -(1.0f - InsertT) * 12.0f);
					MagRot = FRotator((1.0f - InsertT) * 8.0f, 0.0f, 0.0f);
				}
				else if (Alpha >= 0.75f && Alpha < 0.82f)
				{
					// Palm Slap Bump
					const float SlapT = (Alpha - 0.75f) / 0.07f;
					MagOffset = FVector(0.0f, 0.0f, FMath::Sin(SlapT * PI) * 0.6f);
				}
			}

			MagazineRoot->SetRelativeLocation(MagazineBaseLoc + MagOffset);
			MagazineRoot->SetRelativeRotation(MagRot);
		}

		// Phase 4: Bolt Rack Snap (if empty reload)
		if (bIsEmptyReload && Alpha >= 0.77f && Alpha <= 0.86f)
		{
			const float BoltT = (Alpha - 0.77f) / 0.09f;
			const float BoltPulse = FMath::Sin(BoltT * PI);
			ReloadOffsetLoc += FVector(-1.2f, 0.0f, -0.4f) * BoltPulse;
			ReloadOffsetRot += FRotator(1.8f, 0.0f, -1.2f) * BoltPulse;
		}

		if (ReloadElapsedTime >= ReloadDuration)
		{
			FinishReload();
		}
	}

	CurrentReloadOffsetLoc = ReloadOffsetLoc;
	CurrentReloadOffsetRot = ReloadOffsetRot;

	// Recoil Spring-Back Recovery: When not actively firing, smoothly spring the camera pitch back
	if (CurrentState != EFPSWeaponState::Firing && FMath::Abs(AccumulatedPitchRecoil) > 0.005f)
	{
		APlayerController* PC = Cast<APlayerController>(PawnOwner ? PawnOwner->GetController() : nullptr);
		if (PC)
		{
			const float RecoverStep = FMath::FInterpTo(AccumulatedPitchRecoil, 0.0f, DeltaTime, RecoilRecoverySpeed);
			const float DeltaPitch = AccumulatedPitchRecoil - RecoverStep;
			PC->AddPitchInput(-DeltaPitch);
			AccumulatedPitchRecoil = RecoverStep;
		}
		else
		{
			AccumulatedPitchRecoil = 0.0f;
		}
	}

	// 6. Blend Final Weapon Relative Transform (Hipfire <-> ADS + Recoil + Reload + Sway)
	USceneComponent* AttachParentComp = GetRootComponent() ? GetRootComponent()->GetAttachParent() : nullptr;
	const bool bIsAttachedToMesh = (AttachParentComp && AttachParentComp->IsA<USkeletalMeshComponent>());

	if (bIsAttachedToMesh)
	{
		// 3rd-person tactical weapon orientation and dual-hand grip are pinned authoritatively by AFPSCharacter::Tick
		return;
	}

	const FVector BaseLoc = FMath::Lerp(HipfireRelativeLocation, ADSRelativeLocation, CurrentADSAlpha);
	const FRotator BaseRot = FMath::Lerp(HipfireRelativeRotation, ADSRelativeRotation, CurrentADSAlpha);

	const FVector FinalLoc = BaseLoc + RecoilOffsetLoc + ReloadOffsetLoc;
	const FRotator FinalRot = BaseRot + RecoilOffsetRot + ReloadOffsetRot + CurrentSwayRot;

	SetActorRelativeLocation(FinalLoc);
	SetActorRelativeRotation(FinalRot);
}

bool AFPSWeaponBase::IsBlade() const
{
	return WeaponDataAsset && WeaponDataAsset->Archetype == EFPSWeaponArchetype::Melee;
}

void AFPSWeaponBase::StartFire()
{
	UFPSMeleeComponent* Melee = GetOwner() ? GetOwner()->FindComponentByClass<UFPSMeleeComponent>() : nullptr;
	if (IsBlade())
	{
		if (Melee)
		{
			Melee->Swing();
		}
		return;
	}
	if (Melee && Melee->IsSwinging())
	{
		return;  // the gun is a club for a moment
	}
	if (CurrentState == EFPSWeaponState::Reloading) return;

	if (CurrentAmmo <= 0)
	{
		if (DryFireSound)
		{
			UGameplayStatics::PlaySound2D(this, DryFireSound);
		}
		Reload();
		return;
	}

	CurrentState = EFPSWeaponState::Firing;
	ShotsFiredInBurst = 0;

	FireShot();

	if (FireMode == EFPSFireMode::FullAuto)
	{
		GetWorldTimerManager().SetTimer(FireTimerHandle, this, &AFPSWeaponBase::FireShot, GetTimeBetweenShots(), true);
	}
}

void AFPSWeaponBase::StopFire()
{
	if (CurrentState == EFPSWeaponState::Firing)
	{
		CurrentState = EFPSWeaponState::Idle;
	}
	GetWorldTimerManager().ClearTimer(FireTimerHandle);
}

void AFPSWeaponBase::FireShot()
{
	if (CurrentAmmo <= 0)
	{
		StopFire();
		Reload();
		return;
	}

	CurrentAmmo--;
	ShotsFiredInBurst++;
	OnAmmoChanged.Broadcast(CurrentAmmo, ReserveAmmo);
	OnWeaponFired.Broadcast();
	PlayOwnerAction(EFPSOperatorAction::Fire);

	// Weapon Gunshot Audio (Strictly 1 single shot per trigger cycle with dynamic distance attenuation)
	const FVector MuzzleWorldLoc = GetMuzzleWorldLocation();
	if (FireSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(
			this,
			FireSound,
			MuzzleWorldLoc,
			bIsSuppressed ? 0.45f : 0.90f,
			250.0f,
			GunshotMaxAudibleDistance,
			FMath::FRandRange(0.94f, 1.06f),  // a burst of identical shots sounds like a machine
			EFPSAudioChannel::SFX
		);
	}

	if (UFPSShotEffects* Effects = UFPSShotEffects::Get(this))
	{
		Effects->MuzzleFlash(this, bIsSuppressed);
		Effects->EjectCase(this);
	}

	APawn* PawnOwner = Cast<APawn>(GetOwner());

	// Deaf Accessibility / Visual Audio: Notify local player's HUD if gunfire originated from another pawn
	if (UWorld* ShotWorld = GetWorld())
	{
		if (APlayerController* FirstPC = ShotWorld->GetFirstPlayerController())
		{
			APawn* LocalPawn = FirstPC->GetPawn();
			if (LocalPawn && LocalPawn != PawnOwner)
			{
				if (AFPSCharacter* LocalChar = Cast<AFPSCharacter>(LocalPawn))
				{
					if (UFPSHUDWidget* LocalHUD = LocalChar->GetActiveHUDWidget())
					{
						const float ShotDist = FVector::Dist(MuzzleWorldLoc, LocalChar->GetActorLocation());
						if (ShotDist <= GunshotMaxAudibleDistance)
						{
							const float Attenuation = FMath::Clamp(1.0f - (ShotDist / GunshotMaxAudibleDistance), 0.25f, 1.0f);
							const float GunfireIntensity = (bIsSuppressed ? 0.75f : 1.5f) * Attenuation;
							LocalHUD->AddDirectionalIndicator(MuzzleWorldLoc, GunfireIntensity, EThreatIndicatorType::Gunfire);
						}
					}
				}
			}
		}
	}

	// Trace line calculation from Owner Camera or Tactical Bot Aim
	if (PawnOwner)
	{
		AFPSCharacter* ShooterFPSChar = Cast<AFPSCharacter>(PawnOwner);
		APlayerController* PC = Cast<APlayerController>(PawnOwner->GetController());

		FVector CameraLoc = FVector::ZeroVector;
		FRotator CameraRot = FRotator::ZeroRotator;
		bool bHasValidAimOrigin = false;

		if (PC && PC->PlayerCameraManager)
		{
			CameraLoc = PC->PlayerCameraManager->GetCameraLocation();
			CameraRot = PC->PlayerCameraManager->GetCameraRotation() - UFPSFireShake::GetOffset(PC);
			bHasValidAimOrigin = true;
		}
		else if (ShooterFPSChar && ShooterFPSChar->IsTacticalBot())
		{
			CameraLoc = ShooterFPSChar->GetBotEyeLocation();
			CameraRot = ShooterFPSChar->GetBotAimRotation();
			bHasValidAimOrigin = true;
		}

		if (bHasValidAimOrigin)
		{
			// Dynamic spread bloom (reduced by 55% during Max Payne Ballistic Dive for crisp mid-air marksmanship)
			const bool bIsDiving = (ShooterFPSChar && ShooterFPSChar->IsBallisticDiving());
			const float DiveSpreadScale = bIsDiving ? 0.45f : 1.0f;

			CurrentSpread = FMath::Min(MaxSpread * DiveSpreadScale, CurrentSpread + SpreadPerShot * DiveSpreadScale);
			float SpreadHalfAngleRad = FMath::DegreesToRadians((ShooterFPSChar && ShooterFPSChar->IsTacticalBot()) ? BotSpread : (CurrentSpread * 0.5f));
			FVector ShotDirection = FMath::VRandCone(CameraRot.Vector(), SpreadHalfAngleRad);

			UWorld* World = GetWorld();
			if (World)
			{
				UFPSRadarSubsystem* RadarSubsystem = World->GetSubsystem<UFPSRadarSubsystem>();
				if (RadarSubsystem)
				{
					EFPSPlayerTeam ShooterTeam = EFPSPlayerTeam::None;
					AFPSPlayerState* PS = PawnOwner->GetPlayerState<AFPSPlayerState>();
					if (PS)
					{
						ShooterTeam = PS->GetPlayerTeam();
					}
					else if (ShooterFPSChar)
					{
						ShooterTeam = ShooterFPSChar->GetBotTeam();
					}
					RadarSubsystem->ReportGunfire(PawnOwner, PawnOwner->GetActorLocation(), ShooterTeam, bIsSuppressed);
				}

				const FVector ResolvedImpact = ResolveShot(CameraLoc, ShotDirection, MuzzleWorldLoc);

				// Networking: an owning client predicts its own shot (tracer, sound, hit marker; damage is
				// ignored without authority by UFPSHealthComponent) and asks the server to resolve it.
				// Authority (server bots, listen-server host) resolves directly and replicates cosmetics.
				if (ShooterFPSChar)
				{
					if (!ShooterFPSChar->HasAuthority())
					{
						if (ShooterFPSChar->IsLocallyControlled())
						{
							ShooterFPSChar->ServerFireShot(CameraLoc, ShotDirection);
						}
					}
					else
					{
						ShooterFPSChar->MulticastFireCosmetic(MuzzleWorldLoc, ResolvedImpact);
					}
				}
			}

			// Apply camera recoil kick (scaled by Gunsmith attachment modifiers)
			float RecoilMod = GunsmithComponent ? GunsmithComponent->GetTotalRecoilMultiplier() : 1.0f;
			float PitchKick = -RecoilPitchKick * (bIsAimingDownSights ? 0.5f : 1.0f) * RecoilMod;
			float YawKick = FMath::RandRange(-RecoilYawSpread, RecoilYawSpread) * RecoilMod;
			if (PC)
			{
				PC->AddPitchInput(PitchKick);
				PC->AddYawInput(YawKick);
				AccumulatedPitchRecoil += PitchKick;

				UFPSFireShake::Play(PC, (bIsAimingDownSights ? 0.5f : 1.0f) * RecoilMod);
				if (UFPSHUDWidget* HUD = ShooterFPSChar ? ShooterFPSChar->GetActiveHUDWidget() : nullptr)
				{
					HUD->KickCrosshair(bIsAimingDownSights ? 0.5f : 1.0f);
				}
			}

			KickGun();
		}
	}

	// Burst mode cutoff check
	if (FireMode == EFPSFireMode::Burst && ShotsFiredInBurst >= 3)
	{
		StopFire();
	}
}

void AFPSWeaponBase::KickGun()
{
	const float RecoilMod = GunsmithComponent ? GunsmithComponent->GetTotalRecoilMultiplier() : 1.0f;
	const float ADSRecoilDamp = bIsAimingDownSights ? 0.42f : 1.0f;
	const float ImpulseBackwards = -42.0f * ADSRecoilDamp * RecoilMod;
	const float ImpulseLateral = FMath::RandRange(-4.5f, 4.5f) * RecoilMod;
	const float ImpulseVertical = 11.0f * ADSRecoilDamp * RecoilMod;
	RecoilSpringVel += FVector(ImpulseBackwards, ImpulseLateral, ImpulseVertical);

	const float ImpulsePitch = FMath::RandRange(60.0f, 90.0f) * ADSRecoilDamp * RecoilMod;
	const float ImpulseYaw = FMath::RandRange(-15.0f, 15.0f) * RecoilMod;
	const float ImpulseRoll = FMath::RandRange(-8.0f, 8.0f) * RecoilMod;
	RecoilSpringRotVel += FRotator(ImpulsePitch, ImpulseYaw, ImpulseRoll);
}

void AFPSWeaponBase::JoltGun()
{
	RecoilSpringVel += FVector(0.0f, 0.0f, 14.0f);
	RecoilSpringRotVel += FRotator(24.0f, 0.0f, -10.0f);
}

FVector AFPSWeaponBase::GetMuzzleWorldLocation() const
{
	if (AK47StaticMesh && AK47StaticMesh->DoesSocketExist(TEXT("Muzzle_Flash_Socket")))
	{
		return AK47StaticMesh->GetSocketLocation(TEXT("Muzzle_Flash_Socket"));
	}
	if (WeaponDataAsset && WeaponDataAsset->ReceiverMesh)
	{
		return GetActorTransform().TransformPosition(WeaponDataAsset->MuzzleSocketOffset);
	}
	return GetActorLocation() + GetActorForwardVector() * 48.0f + FVector(0.0f, 0.0f, 4.0f);
}

FVector AFPSWeaponBase::ResolveShot(const FVector& CameraLoc, const FVector& ShotDirection, const FVector& MuzzleWorldLoc)
{
	UWorld* World = GetWorld();
	APawn* PawnOwner = Cast<APawn>(GetOwner());
	if (!World || !PawnOwner)
	{
		return CameraLoc + (ShotDirection * MaxRange);
	}

	AFPSCharacter* ShooterFPSChar = Cast<AFPSCharacter>(PawnOwner);
	const bool bIsDiving = (ShooterFPSChar && ShooterFPSChar->IsBallisticDiving());

	const FVector TraceEnd = CameraLoc + (ShotDirection * MaxRange);
	FHitResult HitResult;
	FCollisionQueryParams TraceParams;
	TraceParams.AddIgnoredActor(this);
	TraceParams.AddIgnoredActor(PawnOwner);
	TraceParams.bReturnPhysicalMaterial = true;

	FVector ResolvedImpact = MuzzleWorldLoc;

	const bool bShooterInTimeBubble = bIsDiving
		|| (ShooterFPSChar && ShooterFPSChar->IsFermiTimeBubbleActive())
		|| AFPSFermiTimeBubble::IsLocationInsideAnyBubble(World, CameraLoc)
		|| AFPSFermiTimeBubble::IsLocationInsideAnyBubble(World, MuzzleWorldLoc);

	if (bShooterInTimeBubble)
	{
		// Case 1: Shooter is inside an active Fermi Bubble
		// Convert hitscan immediately into a physical 3D dilated slug starting at muzzle/eye location
		AFPSDilatedBulletActor* DilatedBullet = World->SpawnActor<AFPSDilatedBulletActor>(AFPSDilatedBulletActor::StaticClass(), MuzzleWorldLoc, ShotDirection.Rotation());
		if (DilatedBullet)
		{
			DilatedBullet->InitializeSlug(MuzzleWorldLoc, ShotDirection, BaseDamage, MaxRange, PawnOwner);
		}
	}
	else
	{
		// Case 2: Shooter is outside. Check if hitscan ray intersects any active Fermi Bubble
		// First, test world geometry line trace to find hit distance
		const bool bHitWorld = World->LineTraceSingleByChannel(HitResult, CameraLoc, TraceEnd, ECC_Visibility, TraceParams);
		const float WorldHitDistance = bHitWorld ? HitResult.Distance : MaxRange;

		FVector BubbleEntryLoc = FVector::ZeroVector;
		float BubbleEntryDist = 0.0f;
		const bool bEntersBubble = AFPSFermiTimeBubble::FindEarliestBubbleEntry(World, CameraLoc, TraceEnd, WorldHitDistance, BubbleEntryLoc, BubbleEntryDist);

		if (bEntersBubble && BubbleEntryDist < WorldHitDistance)
		{
			// Ray encounters bubble boundary BEFORE hitting world geometry!
			// Terminate ray at boundary and spawn physical dilated slug cruising inward
			AFPSBallisticTracer* LeadTracer = World->SpawnActor<AFPSBallisticTracer>(AFPSBallisticTracer::StaticClass(), MuzzleWorldLoc, ShotDirection.Rotation());
			if (LeadTracer)
			{
				LeadTracer->InitializeTracer(MuzzleWorldLoc, BubbleEntryLoc, false, false);
			}

			ResolvedImpact = BubbleEntryLoc;
			const float RemainingDist = FMath::Max(100.0f, MaxRange - BubbleEntryDist);
			AFPSDilatedBulletActor* DilatedBullet = World->SpawnActor<AFPSDilatedBulletActor>(AFPSDilatedBulletActor::StaticClass(), BubbleEntryLoc, ShotDirection.Rotation());
			if (DilatedBullet)
			{
				DilatedBullet->InitializeSlug(BubbleEntryLoc, ShotDirection, BaseDamage, RemainingDist, PawnOwner);
			}
		}
		else
		{
			// Ray does NOT enter any bubble before hitting geometry (or at all). Standard instantaneous hitscan resolution!
			FVector TracerImpactPoint = TraceEnd;
			if (bHitWorld)
			{
				TracerImpactPoint = HitResult.ImpactPoint;
				AActor* HitActor = HitResult.GetActor();
				if (HitActor)
				{
					if (AFPSFermiDecoyActor* Decoy = Cast<AFPSFermiDecoyActor>(HitActor))
					{
						Decoy->OnDecoyHit(PawnOwner, HitResult.ImpactPoint);
					}
					else if (AFPSRangeTarget* RangeTarget = Cast<AFPSRangeTarget>(HitActor))
					{
						AFPSRangeTarget::ShowHitMarker(ShooterFPSChar, RangeTarget->RegisterHit(HitResult, PawnOwner));
					}
					else
					{
						UFPSHealthComponent* HealthComp = HitActor->FindComponentByClass<UFPSHealthComponent>();
						if (HealthComp)
						{
							const bool bIsHead = (HitResult.BoneName == FName(TEXT("head")));
							const bool bIsArmorProtected = FFPSHumanSkeleton::IsBoneArmorProtected(HitResult.BoneName);
							const float PreHealth = HealthComp->GetCurrentHealth();
							const float PreShield = HealthComp->GetCurrentShield();

							HealthComp->ApplyDamage(BaseDamage, PawnOwner, HitResult);

							const bool bKilled = HealthComp->IsDead() || (PreHealth > 0.0f && HealthComp->GetCurrentHealth() <= 0.0f);
							const bool bShieldBroken = (PreShield > 0.0f && HealthComp->GetCurrentShield() <= 0.0f) || (bIsArmorProtected && PreShield > 0.0f);

							if (ShooterFPSChar && (ShooterFPSChar->IsLocallyControlled() || ShooterFPSChar->IsTacticalBot()))
							{
								ShooterFPSChar->NotifyEnemyHit(HitActor, HitResult, bIsHead, bShieldBroken, bKilled);
							}
						}
					}
				}
			}

			ResolvedImpact = TracerImpactPoint;
			if (bHitWorld)
			{
				if (UFPSShotEffects* Effects = UFPSShotEffects::Get(this))
				{
					Effects->Impact(HitResult, ShotDirection);
				}
			}

			// Visual tracer streak
			AFPSBallisticTracer* Tracer = World->SpawnActor<AFPSBallisticTracer>(AFPSBallisticTracer::StaticClass(), MuzzleWorldLoc, ShotDirection.Rotation());
			if (Tracer)
			{
				Tracer->InitializeTracer(MuzzleWorldLoc, TracerImpactPoint, false, false);
			}

			// Deaf Accessibility / Bullet Flyby: Detect supersonic crack passing near local player
			if (APlayerController* FirstPC = World->GetFirstPlayerController())
			{
				APawn* LocalPawn = FirstPC->GetPawn();
				if (LocalPawn && LocalPawn != PawnOwner)
				{
					if (AFPSCharacter* LocalChar = Cast<AFPSCharacter>(LocalPawn))
					{
						if (UFPSHUDWidget* LocalHUD = LocalChar->GetActiveHUDWidget())
						{
							const FVector LocalPlayerHead = LocalChar->GetActorLocation() + FVector(0.0f, 0.0f, 60.0f);
							const FVector ClosestPt = FMath::ClosestPointOnSegment(LocalPlayerHead, MuzzleWorldLoc, TracerImpactPoint);
							const float FlybyDist = FVector::Dist(ClosestPt, LocalPlayerHead);

							if (FlybyDist <= 450.0f) // Within 4.5 meters
							{
								const float FlybyIntensity = FMath::Clamp(1.8f - (FlybyDist / 450.0f) * 0.8f, 1.0f, 2.0f);
								LocalHUD->AddDirectionalIndicator(MuzzleWorldLoc, FlybyIntensity, EThreatIndicatorType::Gunfire);
							}
						}
					}
				}
			}
		}
	}

	return ResolvedImpact;
}

void AFPSWeaponBase::ServerHandleClientShot(const FVector& TraceOrigin, const FVector& ShotDirection)
{
	AFPSCharacter* ShooterFPSChar = Cast<AFPSCharacter>(GetOwner());
	UWorld* World = GetWorld();
	if (!World || !ShooterFPSChar || !ShooterFPSChar->HasAuthority() || ShooterFPSChar->IsDead())
	{
		return;
	}

	// The client finishes reloading slightly before the server (RPC latency), so complete the
	// server-side reload early when the remaining time is within tolerance.
	if (CurrentState == EFPSWeaponState::Reloading)
	{
		if (ReloadElapsedTime >= ReloadDuration - ServerReloadTolerance)
		{
			FinishReload();
		}
		else
		{
			UE_LOG(LogTemp, Verbose, TEXT("[Net] Rejected shot from %s: still reloading"), *ShooterFPSChar->GetName());
			return;
		}
	}

	if (CurrentAmmo <= 0)
	{
		UE_LOG(LogTemp, Verbose, TEXT("[Net] Rejected shot from %s: no ammo"), *ShooterFPSChar->GetName());
		return;
	}

	// Rate limit with a small burst budget so packet bunching doesn't drop legitimate shots
	const double Now = World->GetTimeSeconds();
	if (LastServerShotTime >= 0.0)
	{
		ServerShotBudget = FMath::Min(ServerShotBurstAllowance, ServerShotBudget + (float)((Now - LastServerShotTime) / GetTimeBetweenShots()));
	}
	LastServerShotTime = Now;
	if (ServerShotBudget < 1.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Net] Rejected shot from %s: fire rate exceeded"), *ShooterFPSChar->GetName());
		return;
	}
	ServerShotBudget -= 1.0f;

	// The origin must be near the shooter (the over-the-shoulder camera sits on a boom behind the pawn)
	if (FVector::Dist(TraceOrigin, ShooterFPSChar->GetPawnViewLocation()) > MaxServerShotOriginDistance)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Net] Rejected shot from %s: origin too far from pawn"), *ShooterFPSChar->GetName());
		return;
	}

	// The direction must roughly match the server's view of the shooter's aim
	const FVector SafeDir = ShotDirection.GetSafeNormal();
	if (SafeDir.IsNearlyZero())
	{
		return;
	}
	const FVector ServerAimDir = ShooterFPSChar->GetBaseAimRotation().Vector();
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(SafeDir, ServerAimDir), -1.0f, 1.0f)));
	if (AngleDeg > MaxSpread + MaxServerAimDeviationDeg)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Net] Rejected shot from %s: aim deviation %.1f deg"), *ShooterFPSChar->GetName(), AngleDeg);
		return;
	}

	CurrentAmmo--;

	// TODO(netcode): rewind hitboxes to the client's fire timestamp before tracing (lag compensation).
	const FVector MuzzleWorldLoc = GetMuzzleWorldLocation();
	const FVector ResolvedImpact = ResolveShot(TraceOrigin, SafeDir, MuzzleWorldLoc);
	ShooterFPSChar->MulticastFireCosmetic(MuzzleWorldLoc, ResolvedImpact);
}

void AFPSWeaponBase::PlayRemoteFireCosmetics(const FVector& MuzzleWorldLoc, const FVector& ImpactPoint, bool bSpawnTracer, bool bPlaySound)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	OnWeaponFired.Broadcast();
	PlayOwnerAction(EFPSOperatorAction::Fire);

	// What this machine has already shown for the shot (see MulticastFireCosmetic) is not shown twice.
	if (UFPSShotEffects* Effects = UFPSShotEffects::Get(this))
	{
		if (bPlaySound)
		{
			Effects->MuzzleFlash(this, bIsSuppressed);
			Effects->EjectCase(this);
			KickGun();
		}
		if (bSpawnTracer)
		{
			Effects->ImpactAt(MuzzleWorldLoc, ImpactPoint, GetOwner());
		}
	}

	if (bPlaySound && FireSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(
			this,
			FireSound,
			MuzzleWorldLoc,
			bIsSuppressed ? 0.45f : 0.90f,
			250.0f,
			GunshotMaxAudibleDistance,
			FMath::FRandRange(0.94f, 1.06f),  // a burst of identical shots sounds like a machine
			EFPSAudioChannel::SFX
		);
	}

	if (bSpawnTracer)
	{
		if (AFPSBallisticTracer* Tracer = World->SpawnActor<AFPSBallisticTracer>(AFPSBallisticTracer::StaticClass(), MuzzleWorldLoc, (ImpactPoint - MuzzleWorldLoc).Rotation()))
		{
			Tracer->InitializeTracer(MuzzleWorldLoc, ImpactPoint, false, false);
		}
	}

	// Visual-audio gunfire indicator for the local player
	if (APlayerController* FirstPC = World->GetFirstPlayerController())
	{
		if (AFPSCharacter* LocalChar = Cast<AFPSCharacter>(FirstPC->GetPawn()))
		{
			if (LocalChar != GetOwner())
			{
				if (UFPSHUDWidget* LocalHUD = LocalChar->GetActiveHUDWidget())
				{
					const float ShotDist = FVector::Dist(MuzzleWorldLoc, LocalChar->GetActorLocation());
					if (ShotDist <= GunshotMaxAudibleDistance)
					{
						const float Attenuation = FMath::Clamp(1.0f - (ShotDist / GunshotMaxAudibleDistance), 0.25f, 1.0f);
						LocalHUD->AddDirectionalIndicator(MuzzleWorldLoc, (bIsSuppressed ? 0.75f : 1.5f) * Attenuation, EThreatIndicatorType::Gunfire);
					}
				}
			}
		}
	}
}

void AFPSWeaponBase::PlayOwnerAction(EFPSOperatorAction Action, float DurationSeconds) const
{
	// Operator (Game Animation Sample) characters only; the legacy rig animates the weapon procedurally.
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Cast<ACharacter>(GetOwner())))
	{
		if (GetNetMode() != NM_DedicatedServer)
		{
			Anim->PlayWeaponAction(Action, DurationSeconds);
		}
	}
}

void AFPSWeaponBase::Reload()
{
	if (CurrentState == EFPSWeaponState::Reloading || IsBlade()) return;
	if (CurrentAmmo >= MagazineCapacity || ReserveAmmo <= 0) return;

	CurrentState = EFPSWeaponState::Reloading;
	StopFire();
	bIsAimingDownSights = false; // Drop ADS when reloading

	bIsEmptyReload = (CurrentAmmo == 0);
	ReloadDuration = bIsEmptyReload ? EmptyReloadDuration : TacticalReloadDuration;
	ReloadElapsedTime = 0.0f;
	PlayOwnerAction(EFPSOperatorAction::Reload, ReloadDuration);
	if (MagazineHandling)
	{
		MagazineHandling->Begin(bIsEmptyReload);
	}

	if (ReloadSound)
	{
		UGameplayStatics::PlaySound2D(this, ReloadSound);
	}
}

void AFPSWeaponBase::AbortReload()
{
	if (CurrentState == EFPSWeaponState::Reloading)
	{
		CurrentState = EFPSWeaponState::Idle;
	}
	if (MagazineHandling)
	{
		MagazineHandling->End();
	}
	ReloadElapsedTime = 0.0f;
	CurrentReloadOffsetLoc = FVector::ZeroVector;
	CurrentReloadOffsetRot = FRotator::ZeroRotator;
	if (MagazineRoot)
	{
		MagazineRoot->SetVisibility(true, true);
		MagazineRoot->SetRelativeLocation(MagazineBaseLoc);
		MagazineRoot->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void AFPSWeaponBase::FinishReload()
{
	int32 NeededAmmo = MagazineCapacity - CurrentAmmo;
	int32 AmmoToLoad = FMath::Min(NeededAmmo, ReserveAmmo);

	CurrentAmmo += AmmoToLoad;
	ReserveAmmo -= AmmoToLoad;
	if (MagazineHandling)
	{
		MagazineHandling->End();
	}

	CurrentState = EFPSWeaponState::Idle;
	CurrentReloadOffsetLoc = FVector::ZeroVector;
	CurrentReloadOffsetRot = FRotator::ZeroRotator;
	if (MagazineRoot)
	{
		MagazineRoot->SetVisibility(true, true);
		MagazineRoot->SetRelativeLocation(MagazineBaseLoc);
		MagazineRoot->SetRelativeRotation(FRotator::ZeroRotator);
	}

	OnAmmoChanged.Broadcast(CurrentAmmo, ReserveAmmo);
}

void AFPSWeaponBase::SetADS(bool bInADS)
{
	if (bInADS && (CurrentState == EFPSWeaponState::Reloading || IsBlade()))
	{
		return;
	}
	bIsAimingDownSights = bInADS;
}

void AFPSWeaponBase::ApplyLoadoutCosmetics(int32 CamoIndex, int32 HeadgearIndex, int32 ArmorIndex, int32 WeaponFinishIndex)
{
	FLinearColor SteelColor(0.18f, 0.20f, 0.22f, 1.0f);
	FLinearColor WoodOrGuardColor(0.32f, 0.14f, 0.06f, 1.0f);
	FLinearColor MagColor(0.42f, 0.18f, 0.05f, 1.0f);
	float MetallicVal = 0.85f;
	float RoughnessVal = 0.35f;

	switch (WeaponFinishIndex)
	{
	case 1: // Tactical Blackout Polymer
		SteelColor = FLinearColor(0.04f, 0.04f, 0.05f, 1.0f);
		WoodOrGuardColor = FLinearColor(0.06f, 0.07f, 0.08f, 1.0f);
		MagColor = FLinearColor(0.05f, 0.05f, 0.06f, 1.0f);
		MetallicVal = 0.75f;
		RoughnessVal = 0.42f;
		break;
	case 2: // Desert Sand Cerakote
		SteelColor = FLinearColor(0.42f, 0.36f, 0.26f, 1.0f);
		WoodOrGuardColor = FLinearColor(0.54f, 0.47f, 0.34f, 1.0f);
		MagColor = FLinearColor(0.34f, 0.29f, 0.20f, 1.0f);
		MetallicVal = 0.45f;
		RoughnessVal = 0.55f;
		break;
	case 3: // 24K Gold & Opal Prestige
		SteelColor = FLinearColor(0.95f, 0.72f, 0.18f, 1.0f);
		WoodOrGuardColor = FLinearColor(0.08f, 0.10f, 0.14f, 1.0f);
		MagColor = FLinearColor(0.0f, 0.85f, 0.95f, 1.0f);
		MetallicVal = 0.98f;
		RoughnessVal = 0.18f;
		break;
	default: // 0: Classic Blued Steel & Russian Redwood
		break;
	}

	auto ApplyTintToMesh = [MetallicVal, RoughnessVal](UStaticMeshComponent* Comp, int32 MatIdx, const FLinearColor& Tint)
	{
		if (!Comp) return;
		if (UMaterialInstanceDynamic* MID = Comp->CreateDynamicMaterialInstance(MatIdx))
		{
			MID->SetVectorParameterValue(TEXT("Color"), Tint);
			MID->SetVectorParameterValue(TEXT("BaseColor"), Tint);
			MID->SetScalarParameterValue(TEXT("Metallic"), MetallicVal);
			MID->SetScalarParameterValue(TEXT("Roughness"), RoughnessVal);
		}
	};

	if (AK47StaticMesh)
	{
		ApplyTintToMesh(AK47StaticMesh, 0, SteelColor);
		ApplyTintToMesh(AK47StaticMesh, 1, WoodOrGuardColor);
		ApplyTintToMesh(AK47StaticMesh, 2, MagColor);
	}

	if (CarbineProcMesh)
	{
		if (UMaterialInstanceDynamic* MID = CarbineProcMesh->CreateDynamicMaterialInstance(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), SteelColor);
			MID->SetVectorParameterValue(TEXT("BaseColor"), SteelColor);
			MID->SetScalarParameterValue(TEXT("Metallic"), MetallicVal);
			MID->SetScalarParameterValue(TEXT("Roughness"), RoughnessVal);
		}
	}

	ApplyTintToMesh(ReceiverMesh, 0, SteelColor);
	ApplyTintToMesh(BarrelMesh, 0, SteelColor);
	ApplyTintToMesh(HandguardMesh, 0, WoodOrGuardColor);
	ApplyTintToMesh(StockMesh, 0, WoodOrGuardColor);
	ApplyTintToMesh(MagazineMesh, 0, MagColor);
}

bool AFPSWeaponBase::AddReserveAmmo(int32 Rounds)
{
	if (Rounds <= 0 || ReserveAmmo >= MaxReserveAmmo || IsBlade())
	{
		return false;
	}
	ReserveAmmo = FMath::Min(MaxReserveAmmo, ReserveAmmo + Rounds);
	OnAmmoChanged.Broadcast(CurrentAmmo, ReserveAmmo);
	return true;
}

void AFPSWeaponBase::RefillBotAmmo()
{
	ReserveAmmo = FMath::Max(ReserveAmmo, MagazineCapacity * 4);
	if (CurrentAmmo <= 0)
	{
		CurrentAmmo = MagazineCapacity;
	}
}

void AFPSWeaponBase::PlayShellDrop(const FVector& Where, float Loudness) const
{
	if (!ShellDropSound)
	{
		return;
	}
	UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(
		this,
		ShellDropSound,
		Where,
		ShellDropBaseVolume * Loudness,
		ShellDropMinDistance,
		ShellDropMaxDistance,
		FMath::RandRange(0.94f, 1.06f),
		EFPSAudioChannel::SFX
	);
}

FVector AFPSWeaponBase::GetForegripWorldLocation() const
{
	if (WeaponDataAsset && WeaponDataAsset->ReceiverMesh && !WeaponDataAsset->LeftHandGripTransform.GetLocation().IsNearlyZero())
	{
		return GetActorTransform().TransformPosition(WeaponDataAsset->LeftHandGripTransform.GetLocation());
	}
	if (CarbineProcMesh && CarbineProcMesh->IsVisible())
	{
		return CarbineProcMesh->GetComponentTransform().TransformPosition(FVector(25.0f, 0.0f, 0.2f));
	}
	if (HandguardMesh && HandguardMesh->IsVisible())
	{
		return HandguardMesh->GetComponentLocation();
	}
	if (ReceiverMesh)
	{
		return ReceiverMesh->GetComponentTransform().TransformPosition(FVector(25.0f, 0.0f, 0.2f));
	}
	return GetActorLocation() + GetActorForwardVector() * 30.0f;
}

void AFPSWeaponBase::ApplyWeaponDataAsset(UFPSWeaponDataAsset* InDataAsset)
{
	if (!InDataAsset) return;
	StopFire();
	AbortReload();

	WeaponDataAsset = InDataAsset;
	WeaponDisplayName = InDataAsset->WeaponDisplayName;
	MagazineCapacity = InDataAsset->MagazineCapacity;
	CurrentAmmo = MagazineCapacity;
	ReserveAmmo = InDataAsset->ReserveAmmo;
	BaseDamage = InDataAsset->BaseDamage;
	FireRateRPM = InDataAsset->FireRateRPM;
	TacticalReloadDuration = InDataAsset->ReloadTimeSeconds;
	EmptyReloadDuration = InDataAsset->EmptyReloadTimeSeconds;
	RecoilPitchKick = InDataAsset->RecoilPitch;
	RecoilYawSpread = InDataAsset->RecoilYawSpread;
	MaxRange = InDataAsset->EffectiveRangeMeters * 100.0f;

	// Set fire mode appropriate for weapon archetype
	switch (InDataAsset->Archetype)
	{
	case EFPSWeaponArchetype::AssaultRifle:
		FireMode = EFPSFireMode::FullAuto;
		break;
	case EFPSWeaponArchetype::BattleRifle:
	case EFPSWeaponArchetype::Shotgun:
	case EFPSWeaponArchetype::Pistol:
	default:
		FireMode = EFPSFireMode::SemiAuto;
		break;
	}

	if (ReceiverMesh && InDataAsset->ReceiverMesh)
	{
		ReceiverMesh->SetStaticMesh(InDataAsset->ReceiverMesh);
		ReceiverMesh->SetRelativeLocation(FVector::ZeroVector);
		ReceiverMesh->SetRelativeRotation(FRotator::ZeroRotator);
		ReceiverMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
		ReceiverMesh->EmptyOverrideMaterials();
		ReceiverMesh->SetVisibility(true, true);
		ReceiverMesh->SetHiddenInGame(false);

		// Guarantee authentic gunmetal material on all slots
		UMaterialInterface* GunmetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Weapons/Materials/MI_Weapon_Gunmetal.MI_Weapon_Gunmetal"));
		if (!GunmetalMat)
		{
			GunmetalMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		if (GunmetalMat)
		{
			const int32 NumMats = ReceiverMesh->GetNumMaterials();
			for (int32 i = 0; i < FMath::Max(1, NumMats); ++i)
			{
				if (!ReceiverMesh->GetMaterial(i))
				{
					ReceiverMesh->SetMaterial(i, GunmetalMat);
				}
			}
		}

		// Hide procedural carbine when an authoritative receiver asset is installed
		if (CarbineProcMesh)
		{
			CarbineProcMesh->SetVisibility(false, true);
			CarbineProcMesh->SetHiddenInGame(true);
		}
	}
	else
	{
		// Fallback to high-detail procedural carbine if receiver asset is not loaded
		if (CarbineProcMesh)
		{
			CarbineProcMesh->SetVisibility(true, true);
			CarbineProcMesh->SetHiddenInGame(false);
		}
	}

	if (MagazineMesh)
	{
		if (InDataAsset->MagazineMesh)
		{
			MagazineMesh->SetStaticMesh(InDataAsset->MagazineMesh);
			MagazineMesh->SetRelativeLocation(FVector::ZeroVector);
			MagazineMesh->SetRelativeRotation(FRotator::ZeroRotator);
			MagazineMesh->SetRelativeScale3D(FVector(1.0f, 1.0f, 1.0f));
			MagazineMesh->EmptyOverrideMaterials();
			MagazineMesh->SetVisibility(true);
			MagazineMesh->SetHiddenInGame(false);

			if (MagazineRoot)
			{
				MagazineRoot->SetRelativeLocation(InDataAsset->MagWellSocketOffset);
				MagazineRoot->SetRelativeRotation(FRotator::ZeroRotator);
			}
			MagazineBaseLoc = InDataAsset->MagWellSocketOffset;
		}
		else
		{
			MagazineMesh->SetVisibility(false);
			MagazineMesh->SetHiddenInGame(true);
		}
	}

	OnAmmoChanged.Broadcast(CurrentAmmo, ReserveAmmo);
}

FTransform AFPSWeaponBase::GetRightHandGripTransform() const
{
	return WeaponDataAsset ? WeaponDataAsset->RightHandGripTransform : FTransform::Identity;
}

FTransform AFPSWeaponBase::GetLeftHandGripTransform() const
{
	return WeaponDataAsset ? WeaponDataAsset->LeftHandGripTransform : FTransform::Identity;
}
