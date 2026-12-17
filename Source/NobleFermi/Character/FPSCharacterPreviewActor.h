#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FPSCharacterPreviewActor.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class USceneComponent;
class UCameraComponent;
class USpotLightComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UFPSOperatorGearComponent;
class UFPSBeltGearComponent;
class UFPSBreathVaporComponent;

UENUM(BlueprintType)
enum class EOperatorCamo : uint8
{
	UrbanDigital UMETA(DisplayName = "Task Force Echo Slate"),
	WoodlandTactical UMETA(DisplayName = "Woodland Tactical"),
	DesertSpecOps UMETA(DisplayName = "Desert Spec Ops"),
	StealthBlackout UMETA(DisplayName = "Stealth Blackout")
};

UENUM(BlueprintType)
enum class EOperatorHeadgear : uint8
{
	BallisticHelmet UMETA(DisplayName = "Fast Ballistic Helmet"),
	NightVisionGoggles UMETA(DisplayName = "NVG Quad-Nods"),
	SpecOpsBalaclava UMETA(DisplayName = "Spec Ops Balaclava"),
	CommCap UMETA(DisplayName = "Tactical Headset & Cap")
};

UENUM(BlueprintType)
enum class EOperatorArmorVest : uint8
{
	HeavyPlateCarrier UMETA(DisplayName = "Level IV Heavy Carrier"),
	LightweightJPC UMETA(DisplayName = "Lightweight JPC Vest"),
	ReconChestRig UMETA(DisplayName = "Recon Tactical Rig")
};

UENUM(BlueprintType)
enum class EOperatorWeaponFinish : uint8
{
	FactoryBluedSteel UMETA(DisplayName = "Factory Blued Steel"),
	DesertTanCerakote UMETA(DisplayName = "Desert Tan Cerakote"),
	CarbonFiberSpecOps UMETA(DisplayName = "Carbon Fiber Spec-Ops"),
	GoldOpalDamascene UMETA(DisplayName = "24K Gold & Opal Damascene")
};

/**
 * 3D Rotating Task Force Echo Operator Model for Main Menu Hangar Diorama & Customization.
 * Displays animated SK_BaseMale operator driven by UFPSAnimInstance (grounded 180cm posture,
 * 0.18 Hz weight transfer, 0.32 Hz thoracic breathing, situational micro-look), modular 3D belt gear
 * (STANAG fast-mag pouches, M67 frag grenade, M84 flashbang), and Hangar Table Loadout Rifle display.
 */
UCLASS()
class NOBLEFERMI_API AFPSCharacterPreviewActor : public AActor
{
	GENERATED_BODY()

public:
	AFPSCharacterPreviewActor();

	virtual void Tick(float DeltaTime) override;
	virtual void CalcCamera(float DeltaTime, struct FMinimalViewInfo& OutResult) override;

	// Core Scene Components
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Scene")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Camera")
	TObjectPtr<UCameraComponent> PreviewCamera;

	// Studio Lighting Setup (ensures illumination even in empty levels)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Lighting")
	TObjectPtr<USpotLightComponent> StudioKeyLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Lighting")
	TObjectPtr<USpotLightComponent> StudioRimLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Lighting")
	TObjectPtr<UPointLightComponent> StudioFillLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Lighting")
	TObjectPtr<UPointLightComponent> StudioAmbientLight;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Lighting")
	TObjectPtr<class UDirectionalLightComponent> StudioSunLight;

	// Turntable Pivot Root (rotates the character and platform)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Turntable")
	TObjectPtr<USceneComponent> TurntableRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Turntable")
	TObjectPtr<UStaticMeshComponent> PedestalMesh;

	// Static posed fallback mesh
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Operator")
	TObjectPtr<UStaticMeshComponent> OperatorMesh;

	// Live Skinned Operator Mesh (SK_BaseMale driven by UFPSAnimInstance)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Skeletal")
	TObjectPtr<USkeletalMeshComponent> BodyMesh;

	// Modular 3D Belt Gear Component (STANAG mags, M67 Frag, M84 Flashbang)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UFPSBeltGearComponent> BeltGearComponent;

	// Procedural Cold Breath Vapor Component
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Effects")
	TObjectPtr<UFPSBreathVaporComponent> BreathVaporComponent;

	// 7-Zone Socket-Driven 3D Tactical Gear Component
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UFPSOperatorGearComponent> OperatorGearComponent;

	// Hangar Armory Table & Loadout Weapon Display (reflects active loadout archetype & finish)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|TableWeapon")
	TObjectPtr<USceneComponent> TableWeaponRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|TableWeapon")
	TObjectPtr<UStaticMeshComponent> TablePedestalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|TableWeapon")
	TObjectPtr<UStaticMeshComponent> TableRackStandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|TableWeapon")
	TObjectPtr<UStaticMeshComponent> TableRifleReceiverMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|TableWeapon")
	TObjectPtr<UStaticMeshComponent> TableRifleMagMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|TableWeapon")
	TObjectPtr<USpotLightComponent> TableWeaponKeyLight;

	// Hand-held rifle meshes (shown when previewing High-Ready ADS stance in customization)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|HeldWeapon")
	TObjectPtr<UStaticMeshComponent> HeldRifleReceiverMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|HeldWeapon")
	TObjectPtr<UStaticMeshComponent> HeldRifleMagMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Skeletal")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	// Anatomical Human Male Bone Structure Components (180 cm anthropometry fallback)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> PelvisMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> SpineLowerMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> SpineUpperMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> ChestMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> NeckMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UStaticMeshComponent> HelmetMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UStaticMeshComponent> NVGMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UStaticMeshComponent> BalaclavaMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UStaticMeshComponent> CapMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Gear")
	TObjectPtr<UStaticMeshComponent> VestMesh;

	// Arms & Hands
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightClavicleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightUpperArmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightForearmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightHandMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftClavicleMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftUpperArmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftForearmMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftHandMesh;

	// Legs & Footwear
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftThighMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftCalfMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> LeftBootMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightThighMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightCalfMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Anatomy")
	TObjectPtr<UStaticMeshComponent> RightBootMesh;

	// Weapon Subsystem
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<USceneComponent> WeaponRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponReceiverMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponBarrelMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponOpticMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponMagMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponStockMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Weapon")
	TObjectPtr<UStaticMeshComponent> AK47Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Animations")
	TObjectPtr<class UAnimSequence> AnimIdleADS;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Animations")
	TObjectPtr<class UAnimSequence> AnimLowReady;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Preview|Animations")
	TObjectPtr<class UAnimSequence> AnimWalk;

	// Customization Controls
	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetCamo(EOperatorCamo NewCamo);

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetHeadgear(EOperatorHeadgear NewHeadgear);

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetArmorVest(EOperatorArmorVest NewVest);

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetWeaponFinish(EOperatorWeaponFinish NewFinish);

	/** Updates the rifle displayed on the Hangar table (and in ADS preview) based on current loadout archetype [0..4]. */
	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetEquippedWeaponArchetype(int32 ArchetypeIndex);

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	int32 GetEquippedWeaponArchetype() const { return CurrentWeaponArchetypeIndex; }

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetAimingStance(bool bInAiming);

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetPreviewStance(int32 StanceIndex);

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	int32 GetPreviewStance() const { return CurrentStanceIndex; }

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void SetRotationSpeed(float NewSpeed) { RotationSpeed = NewSpeed; }

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void ToggleRotation() { bIsRotating = !bIsRotating; }

	UFUNCTION(BlueprintCallable, Category = "FPS Operator")
	void ResetFacing();

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	bool IsAiming() const { return bIsAiming; }

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	bool IsRotating() const { return bIsRotating; }

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	EOperatorCamo GetCurrentCamo() const { return CurrentCamo; }

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	EOperatorHeadgear GetCurrentHeadgear() const { return CurrentHeadgear; }

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	EOperatorArmorVest GetCurrentVest() const { return CurrentVest; }

	UFUNCTION(BlueprintPure, Category = "FPS Operator")
	EOperatorWeaponFinish GetCurrentWeaponFinish() const { return CurrentWeaponFinish; }

	// Configuration
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Operator|Turntable")
	float RotationSpeed = 18.0f; // degrees per second

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Operator|Turntable")
	bool bIsRotating = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Operator|Stance")
	bool bIsAiming = false;

protected:
	virtual void BeginPlay() override;

private:
	EOperatorCamo CurrentCamo = EOperatorCamo::UrbanDigital;
	EOperatorHeadgear CurrentHeadgear = EOperatorHeadgear::BallisticHelmet;
	EOperatorArmorVest CurrentVest = EOperatorArmorVest::HeavyPlateCarrier;
	EOperatorWeaponFinish CurrentWeaponFinish = EOperatorWeaponFinish::FactoryBluedSteel;
	int32 CurrentStanceIndex = 0; // 0 = Relaxed Tactical Idle (rifle on table), 1 = High-Ready ADS, 2 = Patrol Walk
	int32 CurrentWeaponArchetypeIndex = 0; // 0 = NF-98, 1 = Spectre-45, 2 = VK-74, 3 = Falcon .50, 4 = Breacher-12
	FVector MagazineSeat = FVector::ZeroVector;  // where the magazine sits in the gun, from the weapon data

	void UpdateAimingPose(float DeltaTime);
	void ApplyCamoColors();
	void ApplyHeadgearVisibility();
	void ApplyVestConfiguration();
	void ApplyWeaponFinish();

	float AimBreathTimer = 0.0f;
	float IntroTransitionTimer = 0.0f;
	bool bHasTriggeredSplashTransition = false;
	FVector BaseWeaponLoc = FVector(52.0f, 10.0f, 140.0f);
	FRotator BaseWeaponRot = FRotator(0.0f, 0.0f, 0.0f);

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> UniformMaterials;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> ArmorMaterials;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> WeaponMaterials;
};
