// FPSOperatorAnimInstance.h
// Parent class of the operator's animation blueprint (ABP_FPSOperator, generated from the Game Animation
// Sample's motion-matching ABP by Scripts/ThirdPartyContent/create_operator_anim_blueprint.py).
// The sample graph drives locomotion; this class feeds the weapon layer that the generator inserts on top
// (hold pose + aim offset above spine_01) and plays Lyra's weapon and hit-react animations in its slots.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "FPSOperatorAnimInstance.generated.h"

class UAnimMontage;
class UAnimSequenceBase;
class AFPSCharacter;
enum class EFPSBodyDamageZone : uint8;

UENUM(BlueprintType)
enum class EFPSOperatorAction : uint8
{
	Fire,
	Reload,
	Equip,
	Melee,
	GrenadeToss
};

/** The slide in pieces: on the ground with the left or right foot planted, sliding, and up again. */
UENUM(BlueprintType)
enum class EFPSSlideAnim : uint8
{
	IntoLeft,
	IntoRight,
	Loop,
	OutRunning,
	OutCrouching
};

/** Action animations for one weapon family (rifle, pistol, shotgun). */
USTRUCT(BlueprintType)
struct FFPSOperatorWeaponAnims
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Operator Anims")
	TSoftObjectPtr<UAnimSequenceBase> Fire;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Operator Anims")
	TSoftObjectPtr<UAnimSequenceBase> Reload;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Operator Anims")
	TSoftObjectPtr<UAnimSequenceBase> Equip;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Operator Anims")
	TSoftObjectPtr<UAnimSequenceBase> Melee;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Operator Anims")
	TSoftObjectPtr<UAnimSequenceBase> GrenadeToss;
};

UCLASS(Blueprintable)
class NOBLEFERMI_API UFPSOperatorAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UFPSOperatorAnimInstance();

	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** The operator anim instance on a character's mesh, or null when it runs another anim class. */
	static UFPSOperatorAnimInstance* Get(const ACharacter* Character);

	/**
	 * Plays the action animation for the equipped weapon family in the upper-body slot.
	 * DurationSeconds > 0 stretches the animation to fit (e.g. the weapon's reload time).
	 */
	UFUNCTION(BlueprintCallable, Category = "Operator Anims")
	void PlayWeaponAction(EFPSOperatorAction Action, float DurationSeconds = 0.0f);

	/** Plays a directional hit react (additive) in the full-body slot. WorldHitDirection points from attacker to victim. */
	UFUNCTION(BlueprintCallable, Category = "Operator Anims")
	void PlayHitReact(const FVector& WorldHitDirection, float Damage);

	/**
	 * Falls away from the shot and holds the last pose. False when the animation is not on this machine. WorldHitDirection
	 * points from attacker to victim, zero when there is no attacker.
	 */
	bool PlayDeath(const FVector& WorldHitDirection);

	/** One piece of the slide, under the weapon layer: the gun stays up. Returns how long it takes, 0 without the animation. */
	float PlaySlide(EFPSSlideAnim Piece);
	void StopSlide(float BlendOut);

	/** The dash for this world direction, stretched to Seconds and held at its end until StopDive. */
	void PlayDive(const FVector& WorldDirection, float Seconds);
	void StopDive(float BlendOut);

	/** The aim is knocked off for a moment: up by a hit in the head, to the side by one in an arm, down by one in a leg. */
	void Flinch(EFPSBodyDamageZone Zone);

	/** The left hand goes to this point in the world, as far as the arm allows, and back after Seconds. Call again to stay there. */
	void ReachFor(const FVector& Point, float Seconds = 0.2f);

	/** How far the whole body is tipped over (UFPSDiveComponent), in actor space. The aim is bent back by as much. */
	FQuat BodyTilt = FQuat::Identity;

	// --- Read by the generated weapon layer in ABP_FPSOperator (names must match FFPSWeaponLayerSettings) ---

	/** Aim relative to the body, degrees: + is up. */
	UPROPERTY(BlueprintReadOnly, Category = "Operator Anims|Weapon Layer")
	float AimPitch = 0.0f;

	/** Aim relative to the body, degrees: + is right. */
	UPROPERTY(BlueprintReadOnly, Category = "Operator Anims|Weapon Layer")
	float AimYaw = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Operator Anims|Weapon Layer")
	bool bUsePistolPose = false;

	/** Weight of the weapon layer: 0 when unarmed, dead, or while the sample plays a traversal montage. */
	UPROPERTY(BlueprintReadOnly, Category = "Operator Anims|Weapon Layer")
	float WeaponLayerAlpha = 0.0f;

	/** World-space target for the left wrist: under the weapon's foregrip. */
	UPROPERTY(BlueprintReadOnly, Category = "Operator Anims|Weapon Layer")
	FVector LeftHandIKLocation = FVector::ZeroVector;

	/** 0 for pistols and while a weapon action (reload, equip, melee, grenade) needs the left hand. */
	UPROPERTY(BlueprintReadOnly, Category = "Operator Anims|Weapon Layer")
	float LeftHandIKAlpha = 0.0f;

	/** Left wrist relative to the foregrip, in weapon space (X forward, Y right, Z up), cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Weapon Layer")
	FVector LeftWristFromForegrip = FVector(-4.0f, -3.0f, -7.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Weapon Layer")
	float LeftHandIKBlendSpeed = 6.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Slots")
	FName UpperBodySlot = TEXT("NF_UpperBody");

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Slots")
	FName FullBodySlot = TEXT("NF_FullBody");

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	FFPSOperatorWeaponAnims RifleAnims;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	FFPSOperatorWeaponAnims PistolAnims;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	FFPSOperatorWeaponAnims ShotgunAnims;

	/** Hit reacts by direction the hit came from: Front, Back, Left, Right. Light and medium variants. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> HitReactsFront;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> HitReactsBack;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> HitReactsLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> HitReactsRight;

	/** Deaths by direction the shot came from. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DeathsFront;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DeathsBack;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DeathsLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DeathsRight;

	/** From the Game Animation Sample, in the order of EFPSSlideAnim. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> SlideAnims;

	/** Whole-body leaps in four directions, for the dive. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DivesFront;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DivesBack;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DivesLeft;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> DivesRight;

	/** The sample's own slot, below the weapon layer. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Slots")
	FName LocomotionSlot = TEXT("DefaultSlot");

	/** Aim offsets in the Lyra set cover +-90 degrees of pitch and yaw. */
	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Weapon Layer")
	float MaxAimAngle = 90.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Operator Anims|Weapon Layer")
	float WeaponLayerBlendSpeed = 8.0f;

private:
	const FFPSOperatorWeaponAnims& AnimsForEquippedWeapon() const;
	bool IsForeignMontagePlaying() const;

	/**
	 * Replaces what plays in this slot and leaves the other slots alone. All slots share one montage group, so the engine's own
	 * PlaySlotAnimationAsDynamicMontage would end a slide or a reload with every shot and every hit.
	 */
	UAnimMontage* PlayInSlot(UAnimSequenceBase* Anim, FName Slot, float BlendIn, float BlendOut, float Rate = 1.0f, int32 Loops = 1, bool bHoldEnd = false);

	TWeakObjectPtr<AFPSCharacter> OwnerCharacter;
	TWeakObjectPtr<const class AFPSWeaponBase> LastWeapon;
	/** The slide or the dive. The movement component moves the body, not the animation. The gun stays up. */
	bool PlayMove(UAnimSequenceBase* Anim, float BlendIn, float BlendOut, float Rate, int32 Loops, bool bHoldEnd);

	TWeakObjectPtr<UAnimMontage> MoveMontage;

	FVector ReachPoint = FVector::ZeroVector;
	float ReachUntil = -1.0f;
	float ReachAlpha = 0.0f;

	FRotator FlinchGoal = FRotator::ZeroRotator;
	FRotator FlinchNow = FRotator::ZeroRotator;

	/** World time until which a non-fire weapon action owns the left hand. */
	float LeftHandBusyUntil = 0.0f;

	/** Hard references to everything above once loaded, so playback never hitches mid-match. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnimSequenceBase>> LoadedAnims;
};
