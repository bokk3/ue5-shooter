#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Multiplayer/FPSPlayerState.h"
#include "FPSCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UProceduralMeshComponent;
class UFPSCharacterMovementComponent;
class UFPSHealthComponent;
class UFPSInventoryComponent;
class UFPSHUDWidget;
class UFPSPawnExtensionComponent;
class UFPSHeroComponent;
class UFPSEquipmentManagerComponent;
class UFPSCameraComponent;

/** Clothing on the operator body, painted by a material per body zone (Scripts/Mission/create_operator_outfit.py). */
UENUM(BlueprintType)
enum class EFPSOperatorOutfit : uint8
{
	Combat,  // combat shirt, trousers, gloves, balaclava; follows SetOperatorCamo
	Militia,  // mission guards: dark jacket, jeans, bandana
	Civilian  // somebody you help: light shirt, bare face and hands
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCharacterCombatAccoladeSignature, const FString&, AccoladeName, int32, GoldReward);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBountyEventSignature, FName, EventTag, int32, Count);

/**
 * AAA Tactical Character Class (Primary 3rd-Person Perspective)
 * Features dynamic over-the-shoulder tactical camera, camera lag, collision probe test,
 * shoulder swapping, anatomical SK_BaseMale operator body, PBR ripstop uniform,
 * full locomotion gait cycles, weapon socketing, and authoritative ragdoll physics.
 */
UCLASS()
class NOBLEFERMI_API AFPSCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AFPSCharacter(const FObjectInitializer& ObjectInitializer);

	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	/** Primary 3rd-Person Tactical Camera Boom */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	/** Primary 3rd-Person Tactical Follow Camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FollowCamera;

	/** First-Person Camera (Kept for secondary inspection / legacy fallback) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/** First-Person Mesh (Hidden in 3rd person mode) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<USkeletalMeshComponent> Mesh1P;

	/** 7-Zone Socket-Driven 3D Tactical Gear & Armor Rig Component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<class UFPSOperatorGearComponent> OperatorGearComponent;

	/** Modular 3D Tactical Belt Kit (2x STANAG Pouches, M67 Frag, M84 Flashbang) & Hand Proxies */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<class UFPSBeltGearComponent> BeltGearComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Effects")
	TObjectPtr<class UFPSBreathVaporComponent> BreathVaporComponent;

	/** The over-the-shoulder camera used with sample locomotion: one framing per stance. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Camera")
	TObjectPtr<class UFPSOperatorCameraComponent> OperatorCamera;

	/** The fall, the ragdoll and the dropped gun of the sample-locomotion operator. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Combat")
	TObjectPtr<class UFPSDeathComponent> DeathComponent;

	/** Crouch while sprinting, for the sample-locomotion operator. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Movement")
	TObjectPtr<class UFPSSlideComponent> SlideComponent;

	/** The dive of the sample-locomotion operator: direction, pose and getting up. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Movement")
	TObjectPtr<class UFPSDiveComponent> DiveComponent;

	/** Footsteps of the sample-locomotion operator, when the foot lands. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Audio")
	TObjectPtr<class UFPSFootstepComponent> FootstepComponent;

	/** Generated gear (helmets, carriers, pads...) pinned to bones; replicated. See UFPSWearableComponent. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<class UFPSWearableComponent> WearableComponent;

	/** 3rd-Person Level IV Ceramic Plate Carrier Procedural Mesh attached to spine_03 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<UProceduralMeshComponent> PlateCarrierProcMesh;

	/** 3rd-Person Tactical Ballistic Helmet Procedural Mesh attached to head */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<UProceduralMeshComponent> BallisticHelmetProcMesh;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Gear")
	void BuildProceduralTacticalGear();

	/** Retires legacy rig pieces (spring-arm camera, proc gear) when the sample Blueprint drives locomotion. */
	void SetupSampleLocomotionRig();

	/** 3rd-Person Level IV Ceramic Plate Carrier attached to spine_03 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<UStaticMeshComponent> ChestCarrierMesh;

	/** 3rd-Person Tactical Ballistic Helmet attached to head */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<UStaticMeshComponent> BallisticHelmetMesh;

	/** Physical Ceramic Plate Shard ejected on Level IV Armor Break */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Gear")
	TObjectPtr<UStaticMeshComponent> EjectedPlateShardMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UFPSCharacterMovementComponent> FPSMovementComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UFPSHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UFPSInventoryComponent> InventoryComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UFPSEquipmentComponent> EquipmentComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UFPSBodyMechanicsComponent> BodyMechanicsComponent;

	/** Lyra Modular Pawn Extension Coordinator */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lyra|Components")
	TObjectPtr<UFPSPawnExtensionComponent> PawnExtComponent;

	/** Lyra Hero Component for Input and Camera Mode mapping */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lyra|Components")
	TObjectPtr<UFPSHeroComponent> HeroComponent;

	/** Lyra Fast-Array Replicated Equipment Manager */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lyra|Components")
	TObjectPtr<UFPSEquipmentManagerComponent> EquipmentManagerComponent;

	/** Lyra Blended Multi-Mode Camera Stack */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Lyra|Components")
	TObjectPtr<UFPSCameraComponent> LyraCameraComponent;

	// IAbilitySystemInterface
	virtual class UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category = "Lyra|Components")
	UFPSPawnExtensionComponent* GetPawnExtensionComponent() const { return PawnExtComponent; }

	UFUNCTION(BlueprintPure, Category = "Lyra|Components")
	UFPSHeroComponent* GetHeroComponent() const { return HeroComponent; }

	UFUNCTION(BlueprintPure, Category = "Lyra|Components")
	UFPSEquipmentManagerComponent* GetEquipmentManagerComponent() const { return EquipmentManagerComponent; }

	UFUNCTION(BlueprintPure, Category = "Lyra|Components")
	UFPSCameraComponent* GetLyraCameraComponent() const { return LyraCameraComponent; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UFPSHUDWidget> HUDWidgetClass;

	UFUNCTION(BlueprintPure, Category = "FPS Character|UI")
	UFPSHUDWidget* GetActiveHUDWidget() const { return ActiveHUDWidget; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Components")
	UFPSCharacterMovementComponent* GetFPSMovementComponent() const { return FPSMovementComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Movement")
	bool IsHoldingCrouchKey() const { return bIsHoldingCrouchKey; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Components")
	UFPSInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Components")
	UFPSHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Weapons")
	class AFPSWeaponBase* GetCurrentWeapon() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Components")
	class UFPSBodyMechanicsComponent* GetBodyMechanicsComponent() const { return BodyMechanicsComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Components")
	class UFPSEquipmentComponent* GetEquipmentComponent() const { return EquipmentComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Gear")
	class UFPSBeltGearComponent* GetBeltGearComponent() const { return BeltGearComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Effects")
	class UFPSBreathVaporComponent* GetBreathVaporComponent() const { return BreathVaporComponent; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Movement")
	bool IsSprinting() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Movement")
	bool IsSliding() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Camera")
	bool IsADS() const { return IsAiming(); }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Camera")
	float GetReplicatedAimPitch() const;

	// Tactical Locomotion Animation Blueprint & Assets
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TSubclassOf<class UAnimInstance> AnimBlueprintClass;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Animations")
	class UFPSAnimInstance* GetFPSAnimInstance() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimIdleADS;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimLowReady;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimWalk;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimRun;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimSprint;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimJumpLoop;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimCrouchIdle;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimCrouchWalk;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimSlide;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimWalkBackwards;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animations")
	TObjectPtr<class UAnimSequence> AnimReload;

	// Tactical 3rd-Person Over-The-Shoulder (OTS) Camera Settings (Phase 5 Spec)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Camera")
	float DefaultArmLength = 165.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Camera")
	float ADSArmLength = 85.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Camera")
	FVector HipfireShoulderOffset = FVector(0.0f, 44.0f, 18.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Camera")
	FVector ADSShoulderOffset = FVector(0.0f, 30.0f, 14.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Camera")
	float DefaultFOV = 88.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Camera")
	float ADSFOV = 68.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Camera")
	bool bIsRightShoulder = true;

	/** Smoothly interpolated between +1.0f (Right Shoulder) and -1.0f (Left Shoulder) at speed 10.0f */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Camera")
	float ShoulderSideMultiplier = 1.0f;

	/** Hybrid toggle (MiddleMouseButton while aiming): switches between 3rd-Person Tight OTS ADS and 1st-Person True Optic Red-Dot ADS */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|Camera")
	bool bUseFirstPersonOpticADS = false;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Camera")
	void ToggleShoulderSwap();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Camera")
	void ToggleOpticADSMode();

	void OnMiddleMouseButtonPressed();
	void OnMiddleMouseButtonReleased();

	UFUNCTION(BlueprintPure, Category = "FPS Character|Camera")
	bool IsAiming() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Camera")
	bool IsRightShoulder() const { return bIsRightShoulder; }

	// The Fermi Paradox Engine (Dive, Clone, Swap, Shatter Time)
	UFUNCTION(BlueprintCallable, Category = "FPS Character|Fermi Engine")
	void TriggerBallisticDive();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Fermi Engine")
	void TriggerFermiEchoOrQuantumSwap();

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	bool IsBallisticDiving() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	bool IsFermiTimeBubbleActive() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	float GetFermiTimeBubbleRemaining() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|State")
	bool IsDead() const { return bIsDead; }

	/**
	 * When true, a Blueprint child built on the Game Animation Sample's character owns locomotion:
	 * its mesh/AnimBP (motion matching), movement input, gait speeds, crouch and camera. This C++ class
	 * keeps combat (weapons, health, netcode, Fermi abilities) and stops forcing the legacy SK_BaseMale
	 * rig, hand-posed UFPSAnimInstance, spring-arm camera and legacy movement bindings.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Animation")
	bool bUseSampleLocomotion = false;

	/**
	 * With sample locomotion the weapon is attached rigidly to hand_r, so the Lyra animations alone place it.
	 * These are the weapon grip (receiver pistol grip, X forward, Z up) relative to hand_r. Location comes
	 * from Lyra's hold poses (Scripts/ThirdPartyContent/measure_weapon_grip.py); rotation from the running
	 * game, since the aim offset and spine blend change the pose: launch with -NFGripLog and use the
	 * logged "suggested ...GripInHand rotation" with the aim level.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FPS Character|Animation", meta = (EditCondition = "bUseSampleLocomotion"))
	FTransform OperatorRifleGripInHand = FTransform(FRotator(10.4f, -170.0f, -15.6f), FVector(-5.654f, 0.039f, 0.418f));

	UPROPERTY(EditDefaultsOnly, Category = "FPS Character|Animation", meta = (EditCondition = "bUseSampleLocomotion"))
	FTransform OperatorPistolGripInHand = FTransform(FRotator(-8.34f, 174.826f, -14.722f), FVector(-5.705f, -0.04f, 0.203f));

	float LastGripLogTime = -100.0f;

	/** Helmet the operator wears (sample locomotion), on the head bone. Imported by Scripts/import_operator_helmet.py. */
	UPROPERTY(EditDefaultsOnly, Category = "FPS Character|Gear", meta = (EditCondition = "bUseSampleLocomotion"))
	TSoftObjectPtr<UStaticMesh> OperatorHelmetMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(
		TEXT("/Game/NobleFermi/Characters/Gear/Helmet/combat_helmet_camo/StaticMeshes/SM_CombatHelmet.SM_CombatHelmet")));

	/**
	 * Helmet placement relative to the head bone, in a frame that is upright and faces the character's
	 * forward in the reference pose (X forward, Y right, Z up, cm), so the numbers read like "2 cm forward,
	 * 9 cm up". Rotation corrects the model's own axes. Tune live with
	 * -NFHelmet=Forward,Right,Up,Yaw,Pitch,Roll[,Scale] and copy the values here.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "FPS Character|Gear", meta = (EditCondition = "bUseSampleLocomotion"))
	FTransform OperatorHelmetOnHead = FTransform(FRotator::ZeroRotator, FVector(2.0f, 0.0f, 9.0f));

	/** Puts OperatorHelmetMesh on the head (BallisticHelmetMesh, so the headshot helmet pop still works). */
	void AttachOperatorHelmet();

	/** Leaves FollowCamera as the only active camera (the sample Blueprint brings its own). */
	void KeepOnlyOperatorCameraActive();

	/** A view target with this tag (a test or cut-scene camera) keeps the view; any other is replaced by the operator's camera. */
	static inline const FName AllowedViewTag = TEXT("NFAllowedView");

	/** Attaches the active weapon to hand_r at the measured grip (sample locomotion only). */
	void AttachWeaponToOperatorHand(class AFPSWeaponBase* Weapon);

	UFUNCTION(BlueprintPure, Category = "FPS Character|Animation")
	bool UsesSampleLocomotion() const { return bUseSampleLocomotion; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	bool IsFermiDecoyActive() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	float GetFermiDecoyRemaining() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	float GetFermiDecoyCooldownRemaining() const { return FermiDecoyCooldownRemaining; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Fermi Engine")
	float GetQuantumSwapFlashAlpha() const { return FMath::Clamp(QuantumSwapFlashTimer / 0.35f, 0.0f, 1.0f); }

	// Actions
	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StartCookingLethal();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void ReleaseLethal();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void ThrowTactical();

	/** The flashbang: hold to aim, let go to throw. */
	void StartFlashbang();
	void ReleaseFlashbang();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StartFire();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StopFire();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StartADS();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StopADS();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void Reload();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StartSprint();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StopSprint();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StartCrouchOrSlide();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void StopCrouchOrSlide();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void OnJumpOrDivePressed();

	// Direct Weapon Selection & Cycling
	UFUNCTION(BlueprintCallable, Category = "FPS Character|Weapons")
	void EquipPrimary();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Weapons")
	void EquipSecondary();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Weapons")
	void EquipSidearm();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Weapons")
	void CycleNextWeapon();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Weapons")
	void CyclePreviousWeapon();

	// Surface Footstep Audio Assets (Concrete, Wood, Sand/Dirt, Water/Puddle, Metal)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepConcreteSounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepWoodSounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepSandSounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepWaterSounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FPS Character|Audio|Footsteps")
	TArray<TObjectPtr<USoundBase>> FootstepMetalSounds;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Audio|Footsteps")
	void TriggerSurfaceFootstep(float VolumeScale);

	// Death Handling
	UFUNCTION()
	void HandleOnDeath(AActor* KillerActor);

	// Damage Handling (Threat Radar Directional Hit)
	UFUNCTION()
	void HandleOnDamageTaken(float Damage, AActor* Attacker, const FHitResult& HitResult, bool bIsHeadshot, bool bShieldBroken);

	// Live Escape Menu Input Toggle
	UFUNCTION(BlueprintCallable, Category = "FPS Character|UI")
	void ToggleEscapeMenu();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Character|UI")
	TSubclassOf<class UFPSEscapeMenuWidget> EscapeMenuWidgetClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|UI")
	TObjectPtr<class UFPSEscapeMenuWidget> ActiveEscapeMenuWidget;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|UI")
	bool bIsEscapeMenuOpen = false;

	// Tactical Weapon Selection Wheel
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Character|UI")
	TSubclassOf<class UFPSWeaponWheelWidget> WeaponWheelWidgetClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "FPS Character|UI")
	TObjectPtr<class UFPSWeaponWheelWidget> ActiveWeaponWheelWidget;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|UI")
	void OnWeaponWheelPressed();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|UI")
	void OnWeaponWheelReleased();

	UFUNCTION(BlueprintPure, Category = "FPS Character|UI")
	bool IsWeaponWheelOpen() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FPS Character|Settings")
	float MouseSensitivityMultiplier = 1.0f;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void NotifyEnemyHit(AActor* Victim, const FHitResult& HitInfo, bool bIsHeadshot, bool bShieldBroken, bool bKilled);

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Actions")
	void HandleBulletGraze(float Distance);

	UPROPERTY(BlueprintAssignable, Category = "FPS Character|Accolades")
	FOnCharacterCombatAccoladeSignature OnCombatAccoladeEarned;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Accolades")
	void AwardCombatAccolade(const FString& AccoladeName, int32 GoldReward, const FLinearColor& AccentColor = FLinearColor(1.0f, 0.702f, 0.0f));

	UPROPERTY(BlueprintAssignable, Category = "FPS Character|Bounties")
	FOnBountyEventSignature OnBountyEvent;

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Bounties")
	void NotifyBountyEvent(FName EventTag, int32 Count = 1);

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Cosmetics")
	void ApplyLoadoutCosmetics(int32 CamoIndex, int32 HeadgearIndex, int32 ArmorIndex, int32 WeaponFinishIndex);

	UFUNCTION(NetMulticast, Unreliable, BlueprintCallable, Category = "FPS Character|Trauma")
	void MulticastTriggerArmorPlateShatter(FVector ShotDirection, FVector ImpactPoint);

	UFUNCTION(NetMulticast, Unreliable, BlueprintCallable, Category = "FPS Character|Trauma")
	void MulticastPopBallisticHelmet(FVector ShotDirection);

	// --- Server-authoritative weapon RPCs ---------------------------------------------------
	// Weapons are local (non-replicated) actors on every machine, so the character carries the RPCs.

	/** Owning client -> server: resolve a shot the client already predicted locally. */
	UFUNCTION(Server, Reliable)
	void ServerFireShot(FVector_NetQuantize10 TraceOrigin, FVector_NetQuantizeNormal ShotDirection);

	/** Server -> other clients: play tracer and sound for a shot the server resolved. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFireCosmetic(FVector_NetQuantize10 MuzzleLocation, FVector_NetQuantize10 ImpactPoint);

	/** Owning client -> server: start reloading the active weapon. */
	UFUNCTION(Server, Reliable)
	void ServerReloadWeapon();

	/** Owning client -> server: keep the server's active weapon slot in sync with the client. */
	UFUNCTION(Server, Reliable)
	void ServerEquipWeaponSlot(int32 SlotIndex);

	void SyncActiveWeaponSlotToServer();

	/** Swap the active weapon's archetype (weapon wheel). Applies locally and on the server so damage, fire rate and spread match. */
	void SelectWeaponArchetype(class UFPSWeaponDataAsset* WeaponData);

	UFUNCTION(Server, Reliable)
	void ServerSelectWeaponArchetype(class UFPSWeaponDataAsset* WeaponData);

	// Responsive Tactical Bot AI & Acoustic Decoy-Bait API
	UFUNCTION(BlueprintCallable, Category = "FPS Character|Tactical Bot")
	void InitializeAsTacticalBot(int32 InBotIndex, const FString& InCallsign, EFPSPlayerTeam InTeam);

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	bool IsTacticalBot() const { return bIsTacticalBot; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	EFPSPlayerTeam GetBotTeam() const { return BotTeam; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	FString GetBotCallsign() const { return BotCallsign; }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	FVector GetBotEyeLocation() const { return GetActorLocation() + FVector(0.0f, 0.0f, 64.0f); }

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	FRotator GetBotAimRotation() const { return BotAimRotation; }

	/** Hands the bot over to another brain (UFPSGuardBrainComponent); the built-in lane AI stops. */
	void SetExternalBotBrain(bool bExternal) { bHasExternalBotBrain = bExternal; }

	/** Points the bot's eyes and weapon, and turns its body with them. */
	void SetBotAimRotation(const FRotator& NewAim);

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Tactical Bot")
	void NotifyBaitedByDecoy(class AFPSFermiDecoyActor* InDecoy, float BaitDuration = 2.5f);

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	bool IsBaitedByDecoy() const;

	/** The decoy this bot falls for, or null. */
	AActor* GetBaitDecoy() const;

	UFUNCTION(BlueprintPure, Category = "FPS Character|Tactical Bot")
	float GetBaitedRemainingRatio() const { return FMath::Clamp(BaitedRemainingTimer / 2.5f, 0.0f, 1.0f); }

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Settings")
	void SetFieldOfView(float NewFOV);

	/** For a level that fixes its own exposure: the camera stops overriding it. */
	void UseLevelExposure();

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Customization")
	void SetOperatorCamo(uint8 CamoIndex);

	/** Puts clothes on the mannequin body (sample locomotion only). Keeps the plain body if the materials aren't imported. */
	UFUNCTION(BlueprintCallable, Category = "FPS Character|Customization")
	void WearOutfit(EFPSOperatorOutfit NewOutfit);

	UFUNCTION(BlueprintCallable, Category = "FPS Character|Combat")
	void RedeployOperator();

	/** Blinded by a flashbang for this long (server). A second one only counts if it lasts longer than what is left. */
	void Flash(float Seconds);

	/** 0..1: how much of the view is white. */
	float GetFlashAmount() const;

	/** Still too blind to fight; bots stop shooting and looking. */
	bool IsFlashed() const { return FlashLeft > FlashTotal * 0.3f; }

	/** The last damage came from a blast, not a bullet. */
	bool WasHitByBlast() const { return bHitByBlast; }

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	// Input Handlers
	void MoveForward(float Value);
	void MoveRight(float Value);
	void Turn(float Rate);
	void LookUp(float Rate);

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;
	virtual void OnRep_Controller() override;
	void InitializeHUD();

private:
	UPROPERTY()
	TObjectPtr<UFPSHUDWidget> ActiveHUDWidget;

	UPROPERTY()
	TObjectPtr<class AFPSFermiTimeBubble> ActiveTimeBubble;

	UPROPERTY()
	TObjectPtr<class AFPSFermiDecoyActor> ActiveFermiDecoy;

	UFUNCTION(Client, Reliable)
	void ClientFlash(float Seconds);

	void UpdateFlash(float DeltaTime);

	UPROPERTY()
	TObjectPtr<class USoundBase> EarRingSound;

	float FlashLeft = 0.0f;
	float FlashTotal = 1.0f;
	bool bHitByBlast = false;

	// Tactical Camera, Dive Posture, Gear Physics & Bot AI Updates
	void UpdateThirdPersonCamera(float DeltaTime);
	void UpdateBallisticDivePosture(float DeltaTime);
	void UpdateProceduralCameraBob(float DeltaTime);
	void UpdateWeaponSway(float DeltaTime);
	void UpdateLocomotionAnimation(float DeltaTime);
	void UpdatePhysicalArmorAndHelmetDebris(float DeltaTime);
	void TickTacticalBotAI(float DeltaTime);

	UPROPERTY()
	TObjectPtr<class UAnimSequence> CurrentLocomotionAnim;

	FVector2D CurrentMoveInput = FVector2D::ZeroVector;
	FRotator CurrentDiveMeshRotation = FRotator(0.0f, 90.0f, 0.0f);
	FRotator DiveExitMeshRotation = FRotator(0.0f, 90.0f, 0.0f);
	float DiveExitMeshZOffset = -68.0f;
	float CurrentDiveMeshZOffset = -96.0f;
	float DiveRecoveryTimer = 0.0f;
	float FermiDecoyCooldownRemaining = 0.0f;
	float QuantumSwapFlashTimer = 0.0f;
	float FOVPunchTimer = 0.0f;
	float QuantumSwapKillWindowRemaining = 0.0f;
	float LastCrouchPressTime = -10.0f;
	bool bIsHoldingCrouchKey = false;
	bool bShouldCaptureHUD = false;
	int32 CaptureHUDFrameCounter = 0;

	// 3rd-Person Armor Plate Shatter & Helmet Pop Physics State
	bool bIsArmorPlateShattered = false;
	bool bIsHelmetPopped = false;
	float ShardFlightTimer = 0.0f;
	FVector ShardVelocity = FVector::ZeroVector;
	FRotator ShardAngularVelocity = FRotator::ZeroRotator;
	float HelmetFlightTimer = 0.0f;
	FVector HelmetVelocity = FVector::ZeroVector;
	FRotator HelmetAngularVelocity = FRotator::ZeroRotator;
	float LimbTraumaFlinchTimer = 0.0f;
	FRotator LimbTraumaRotOffset = FRotator::ZeroRotator;

	// Tactical Bot AI State
	bool bIsTacticalBot = false;
	bool bHasExternalBotBrain = false;
	int32 BotLaneIndex = 0;
	int32 BotWaypointIndex = 0;
	FString BotCallsign = TEXT("BRAVO-OP");
	EFPSPlayerTeam BotTeam = EFPSPlayerTeam::Bravo;
	FRotator BotAimRotation = FRotator::ZeroRotator;
	TWeakObjectPtr<class AFPSFermiDecoyActor> BaitedDecoyTarget;
	float BaitedRemainingTimer = 0.0f;
	float BotBurstFireTimer = 0.0f;
	float BotBurstCooldownTimer = 0.0f;
	float BotStrafeTimer = 0.0f;
	float BotStrafeSign = 1.0f;
	float BotWaypointStuckTimer = 0.0f;
	bool bBotIsFiringBurst = false;

	float BobTimer = 0.0f;
	FVector DefaultCameraPos;
	FRotator LastControlRotation;
	FRotator CurrentWeaponSwayRot;
	bool bIsDead = false;

	EFPSOperatorOutfit Outfit = EFPSOperatorOutfit::Combat;
	uint8 LastCamoIndex = 0;

	float FootstepDistanceTraveled = 0.0f;
	int32 FootstepAlternator = 0;
};
