// FPSOperatorAnimInstance.cpp

#include "Character/FPSOperatorAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "BodyMechanics/FPSHumanBones.h"
#include "Character/FPSCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Weapons/FPSWeaponBase.h"
#include "Weapons/FPSWeaponDataAsset.h"

namespace
{
	/** Retargeted Lyra content (Scripts/ThirdPartyContent/README.md). */
	TSoftObjectPtr<UAnimSequenceBase> LyraAnim(const TCHAR* SubPath)
	{
		const FString Name = FPaths::GetBaseFilename(SubPath);
		return TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(
			FString::Printf(TEXT("/Game/Characters/UEFN_Mannequin/Animations/Lyra/%s.%s"), SubPath, *Name)));
	}

	/** The Game Animation Sample's own slides. */
	TSoftObjectPtr<UAnimSequenceBase> SlideAnim(const TCHAR* Name)
	{
		return TSoftObjectPtr<UAnimSequenceBase>(FSoftObjectPath(
			FString::Printf(TEXT("/Game/Characters/UEFN_Mannequin/Animations/Slide/M_Relaxed_Slide_FootOut_%s.M_Relaxed_Slide_FootOut_%s"), Name, Name)));
	}

	/** The set for the side a hit came from. WorldHitDirection points from attacker to victim. */
	const TArray<TSoftObjectPtr<UAnimSequenceBase>>& PickSide(const AActor& Victim, const FVector& WorldHitDirection,
		const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Front, const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Back,
		const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Left, const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Right)
	{
		const FVector From = -WorldHitDirection.GetSafeNormal2D();
		const float ToFront = FVector::DotProduct(From, Victim.GetActorForwardVector());
		const float ToRight = FVector::DotProduct(From, Victim.GetActorRightVector());
		if (FMath::Abs(ToFront) >= FMath::Abs(ToRight))
		{
			return ToFront >= 0.0f ? Front : Back;
		}
		return ToRight >= 0.0f ? Right : Left;
	}

	/** Lyra has fire/reload/melee for every family, equip for rifle and pistol, grenade toss for rifle only. */
	FFPSOperatorWeaponAnims MakeWeaponAnims(const FString& Family, bool bHasEquip)
	{
		FFPSOperatorWeaponAnims Anims;
		Anims.Fire = LyraAnim(*(TEXT("Actions/MM_") + Family + TEXT("_Fire")));
		Anims.Reload = LyraAnim(*(TEXT("Actions/MM_") + Family + TEXT("_Reload")));
		Anims.Melee = LyraAnim(*(TEXT("Actions/MM_") + Family + TEXT("_Melee")));
		Anims.Equip = LyraAnim(*(TEXT("Actions/MM_") + (bHasEquip ? Family : FString(TEXT("Rifle"))) + TEXT("_Equip")));
		Anims.GrenadeToss = LyraAnim(TEXT("Actions/MM_Rifle_GrenadeToss"));
		return Anims;
	}

	void LoadInto(const TSoftObjectPtr<UAnimSequenceBase>& Soft, TArray<TObjectPtr<UAnimSequenceBase>>& Out)
	{
		if (!Soft.IsNull())
		{
			if (UAnimSequenceBase* Anim = Soft.LoadSynchronous())
			{
				Out.AddUnique(Anim);
			}
		}
	}
}

UFPSOperatorAnimInstance::UFPSOperatorAnimInstance()
{
	RifleAnims = MakeWeaponAnims(TEXT("Rifle"), true);
	PistolAnims = MakeWeaponAnims(TEXT("Pistol"), true);
	ShotgunAnims = MakeWeaponAnims(TEXT("Shotgun"), false);

	HitReactsFront = { LyraAnim(TEXT("Actions/MM_HitReact_Front_Lgt_01")), LyraAnim(TEXT("Actions/MM_HitReact_Front_Lgt_02")),
		LyraAnim(TEXT("Actions/MM_HitReact_Front_Med_01")), LyraAnim(TEXT("Actions/MM_HitReact_Front_Med_02")) };
	HitReactsBack = { LyraAnim(TEXT("Actions/MM_HitReact_Back_Lgt_01")), LyraAnim(TEXT("Actions/MM_HitReact_Back_Med_01")) };
	HitReactsLeft = { LyraAnim(TEXT("Actions/MM_HitReact_Left_Lgt_01")), LyraAnim(TEXT("Actions/MM_HitReact_Left_Med_01")) };
	HitReactsRight = { LyraAnim(TEXT("Actions/MM_HitReact_Right_Lgt_01")), LyraAnim(TEXT("Actions/MM_HitReact_Right_Med_01")) };

	DeathsFront = { LyraAnim(TEXT("Actions/MM_Death_Front_01")), LyraAnim(TEXT("Actions/MM_Death_Front_02")), LyraAnim(TEXT("Actions/MM_Death_Front_03")) };
	DeathsBack = { LyraAnim(TEXT("Actions/MM_Death_Back_01")) };
	DeathsLeft = { LyraAnim(TEXT("Actions/MM_Death_Left_01")) };
	DeathsRight = { LyraAnim(TEXT("Actions/MM_Death_Right_01")) };

	DivesFront = { LyraAnim(TEXT("Actions/MM_Dash_Forward")) };
	DivesBack = { LyraAnim(TEXT("Actions/MM_Dash_Backward")) };
	DivesLeft = { LyraAnim(TEXT("Actions/MM_Dash_Left")) };
	DivesRight = { LyraAnim(TEXT("Actions/MM_Dash_Right")) };

	// The order of EFPSSlideAnim.
	SlideAnims = { SlideAnim(TEXT("Into_Sprint_Lfoot")), SlideAnim(TEXT("Into_Sprint_Rfoot")), SlideAnim(TEXT("Loop")),
		SlideAnim(TEXT("Out_Moving_Run")), SlideAnim(TEXT("Out_Moving_Crouch")) };
}

UFPSOperatorAnimInstance* UFPSOperatorAnimInstance::Get(const ACharacter* Character)
{
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	return Mesh ? Cast<UFPSOperatorAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
}

void UFPSOperatorAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	OwnerCharacter = Cast<AFPSCharacter>(TryGetPawnOwner());

	if (!OwnerCharacter.IsValid())
	{
		return; // editor preview: nothing to aim or fire
	}
	LoadedAnims.Reset();
	for (const FFPSOperatorWeaponAnims* Family : { &RifleAnims, &PistolAnims, &ShotgunAnims })
	{
		for (const TSoftObjectPtr<UAnimSequenceBase>* Soft : { &Family->Fire, &Family->Reload, &Family->Equip, &Family->Melee, &Family->GrenadeToss })
		{
			LoadInto(*Soft, LoadedAnims);
		}
	}
	for (const TArray<TSoftObjectPtr<UAnimSequenceBase>>* Set : { &HitReactsFront, &HitReactsBack, &HitReactsLeft, &HitReactsRight,
		&DeathsFront, &DeathsBack, &DeathsLeft, &DeathsRight, &SlideAnims,
		&DivesFront, &DivesBack, &DivesLeft, &DivesRight })
	{
		for (const TSoftObjectPtr<UAnimSequenceBase>& Soft : *Set)
		{
			LoadInto(Soft, LoadedAnims);
		}
	}
}

void UFPSOperatorAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	AFPSCharacter* Character = OwnerCharacter.Get();
	if (!Character)
	{
		return;
	}

	// Remote players' pitch arrives through RemoteViewPitch inside GetBaseAimRotation.
	FRotator Delta = (Character->GetBaseAimRotation() - Character->GetActorRotation()).GetNormalized();
	if (!BodyTilt.IsIdentity(0.001f))
	{
		// Head first through the air the arms reach up past the helmet to point ahead. Not FVector::Rotation(): that swings
		// round to the back when the aim goes past straight up.
		const FVector Aim = BodyTilt.UnrotateVector(Delta.Vector());
		Delta.Pitch = FMath::RadiansToDegrees(FMath::Atan2(Aim.Z, FMath::Max(Aim.X, 0.0)));
		Delta.Yaw = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Aim.Y, -1.0, 1.0)));
	}
	FlinchGoal = FMath::RInterpTo(FlinchGoal, FRotator::ZeroRotator, DeltaSeconds, 5.0f);
	FlinchNow = FMath::RInterpTo(FlinchNow, FlinchGoal, DeltaSeconds, 25.0f);
	const AFPSWeaponBase* Weapon = Character->GetCurrentWeapon();
	// A shot throws the shoulders back and the arms up along with the gun. Only for the eyes: shots leave from the camera.
	const FRotator Kick = (Weapon ? Weapon->GetRecoilOffsetRot() * 0.6f : FRotator::ZeroRotator) + FlinchNow;
	AimPitch = FMath::Clamp(Delta.Pitch + Kick.Pitch, -MaxAimAngle, MaxAimAngle);
	AimYaw = FMath::Clamp(Delta.Yaw + Kick.Yaw, -MaxAimAngle, MaxAimAngle);

	const UFPSWeaponDataAsset* Data = Weapon ? Weapon->WeaponDataAsset.Get() : nullptr;
	bUsePistolPose = Data && Data->Archetype == EFPSWeaponArchetype::Pistol;

	// Weapon switches go through the inventory component; play the equip when the weapon changes
	// (not for the first weapon after spawning).
	if (Weapon != LastWeapon.Get())
	{
		const bool bHadWeapon = LastWeapon.IsValid();
		LastWeapon = Weapon;
		if (bHadWeapon && Weapon && !Weapon->IsBlade())  // a blade comes out swinging
		{
			PlayWeaponAction(EFPSOperatorAction::Equip);
		}
	}

	const bool bArmed = Weapon != nullptr && Data && Data->Archetype != EFPSWeaponArchetype::Melee;
	const float Target = (bArmed && !Character->IsDead() && !IsForeignMontagePlaying()) ? 1.0f : 0.0f;
	WeaponLayerAlpha = FMath::FInterpConstantTo(WeaponLayerAlpha, Target, DeltaSeconds, WeaponLayerBlendSpeed);

	// Left hand on the foregrip for two-handed weapons, except while an action animates it.
	const bool bHandFree = GetWorld() && GetWorld()->GetTimeSeconds() >= LeftHandBusyUntil;
	const bool bReaching = bHandFree && GetWorld()->GetTimeSeconds() < ReachUntil;
	ReachAlpha = FMath::FInterpConstantTo(ReachAlpha, bReaching ? 1.0f : 0.0f, DeltaSeconds, 4.0f);
	const float IKTarget = bReaching || (bArmed && !bUsePistolPose && bHandFree && WeaponLayerAlpha > 0.99f) ? 1.0f : 0.0f;
	LeftHandIKAlpha = FMath::FInterpConstantTo(LeftHandIKAlpha, IKTarget, DeltaSeconds, LeftHandIKBlendSpeed);
	if (Character->IsDead())
	{
		LeftHandIKAlpha = 0.0f; // at once, or the hand follows the falling gun
	}
	if (Weapon)
	{
		LeftHandIKLocation = Weapon->GetForegripWorldLocation() + Weapon->GetActorQuat().RotateVector(LeftWristFromForegrip);
	}
	if (ReachAlpha > 0.0f)
	{
		constexpr float ArmToWrist = 48.0f;  // not quite stretched
		constexpr float WristToFingers = 14.0f;
		const FVector Shoulder = Character->GetMesh()->GetSocketLocation(TEXT("upperarm_l"));
		const FVector To = ReachPoint - Shoulder;
		const FVector Wrist = Shoulder + To.GetSafeNormal() * FMath::Clamp(To.Size() - WristToFingers, 15.0f, ArmToWrist);
		const bool bFromGun = bArmed && !bUsePistolPose;
		LeftHandIKLocation = bFromGun ? FMath::Lerp(LeftHandIKLocation, Wrist, FMath::SmoothStep(0.0f, 1.0f, ReachAlpha)) : Wrist;
	}
}

void UFPSOperatorAnimInstance::ReachFor(const FVector& Point, float Seconds)
{
	ReachPoint = Point;
	ReachUntil = GetWorld() ? GetWorld()->GetTimeSeconds() + Seconds : -1.0f;
}

bool UFPSOperatorAnimInstance::IsForeignMontagePlaying() const
{
	// The sample plays traversal (vault, mantle, hurdle) as full-body montages; hands must leave the weapon pose.
	for (const FAnimMontageInstance* Instance : MontageInstances)
	{
		const UAnimMontage* Montage = Instance ? Instance->Montage.Get() : nullptr;
		if (Montage && Montage != MoveMontage.Get() && Instance->IsActive() && !Montage->IsValidSlot(UpperBodySlot) && !Montage->IsValidSlot(FullBodySlot))
		{
			return true;
		}
	}
	return false;
}

const FFPSOperatorWeaponAnims& UFPSOperatorAnimInstance::AnimsForEquippedWeapon() const
{
	const AFPSCharacter* Character = OwnerCharacter.Get();
	const AFPSWeaponBase* Weapon = Character ? Character->GetCurrentWeapon() : nullptr;
	const UFPSWeaponDataAsset* Data = Weapon ? Weapon->WeaponDataAsset.Get() : nullptr;
	switch (Data ? Data->Archetype : EFPSWeaponArchetype::AssaultRifle)
	{
	case EFPSWeaponArchetype::Melee:   // one-handed, like a pistol
	case EFPSWeaponArchetype::Pistol:  return PistolAnims;
	case EFPSWeaponArchetype::Shotgun: return ShotgunAnims;
	default:                           return RifleAnims;
	}
}

void UFPSOperatorAnimInstance::PlayWeaponAction(EFPSOperatorAction Action, float DurationSeconds)
{
	const FFPSOperatorWeaponAnims& Anims = AnimsForEquippedWeapon();
	const TSoftObjectPtr<UAnimSequenceBase>* Soft = nullptr;
	switch (Action)
	{
	case EFPSOperatorAction::Fire:        Soft = &Anims.Fire; break;
	case EFPSOperatorAction::Reload:      Soft = &Anims.Reload; break;
	case EFPSOperatorAction::Equip:       Soft = &Anims.Equip; break;
	case EFPSOperatorAction::Melee:       Soft = &Anims.Melee; break;
	case EFPSOperatorAction::GrenadeToss: Soft = &Anims.GrenadeToss; break;
	}
	UAnimSequenceBase* Anim = Soft ? Soft->Get() : nullptr;
	if (!Anim)
	{
		return; // content not imported on this machine, or still loading
	}
	const float Length = Anim->GetPlayLength();
	const float Rate = (DurationSeconds > 0.05f && Length > 0.05f) ? Length / DurationSeconds : 1.0f;
	const float BlendIn = Action == EFPSOperatorAction::Fire ? 0.03f : 0.15f;
	PlayInSlot(Anim, UpperBodySlot, BlendIn, 0.2f, Rate);
	if (Action != EFPSOperatorAction::Fire)
	{
		UE_LOG(LogTemp, Log, TEXT("[OperatorAnim] %s plays %s in %s at rate %.2f"),
			*GetNameSafe(OwnerCharacter.Get()), *Anim->GetName(), *UpperBodySlot.ToString(), Rate);
	}
	if (Action != EFPSOperatorAction::Fire && GetWorld())
	{
		LeftHandBusyUntil = GetWorld()->GetTimeSeconds() + Length / FMath::Max(Rate, 0.01f);
	}
}

void UFPSOperatorAnimInstance::PlayHitReact(const FVector& WorldHitDirection, float Damage)
{
	const AFPSCharacter* Character = OwnerCharacter.Get();
	if (!Character || Character->IsDead() || WorldHitDirection.IsNearlyZero())
	{
		return;
	}
	const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Set =
		PickSide(*Character, WorldHitDirection, HitReactsFront, HitReactsBack, HitReactsLeft, HitReactsRight);
	if (Set.IsEmpty())
	{
		return;
	}
	// Light variants first in each list; heavier hits pick from the back half.
	const int32 Half = FMath::Max(1, Set.Num() / 2);
	const int32 Index = Damage >= 35.0f ? FMath::RandRange(Set.Num() - Half, Set.Num() - 1) : FMath::RandRange(0, Half - 1);
	if (UAnimSequenceBase* Anim = Set[Index].Get())
	{
		PlayInSlot(Anim, FullBodySlot, 0.05f, 0.25f);
	}
}

UAnimMontage* UFPSOperatorAnimInstance::PlayInSlot(UAnimSequenceBase* Anim, FName Slot, float BlendIn, float BlendOut, float Rate, int32 Loops, bool bHoldEnd)
{
	TArray<const UAnimMontage*, TInlineAllocator<4>> Replaced;
	for (const FAnimMontageInstance* Instance : MontageInstances)
	{
		const UAnimMontage* Old = Instance && Instance->IsActive() ? Instance->Montage.Get() : nullptr;
		if (Old && Old->IsValidSlot(Slot))
		{
			Replaced.AddUnique(Old);
		}
	}
	for (const UAnimMontage* Old : Replaced)
	{
		Montage_Stop(BlendIn, Old);
	}
	UAnimMontage* Montage = UAnimMontage::CreateSlotAnimationAsDynamicMontage(Anim, Slot, BlendIn, BlendOut, 1.0f, Loops);
	if (!Montage)
	{
		return nullptr;
	}
	Montage->bEnableAutoBlendOut = !bHoldEnd;
	return Montage_Play(Montage, Rate, EMontagePlayReturnType::MontageLength, 0.0f, /*bStopAllMontages=*/ false) > 0.0f ? Montage : nullptr;
}

bool UFPSOperatorAnimInstance::PlayDeath(const FVector& WorldHitDirection)
{
	const AFPSCharacter* Character = OwnerCharacter.Get();
	if (!Character)
	{
		return false;
	}
	// Without a shooter (a fall, drowning) the operator goes down as if hit from the front.
	const FVector Direction = WorldHitDirection.IsNearlyZero() ? -Character->GetActorForwardVector() : WorldHitDirection;
	const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Set = PickSide(*Character, Direction, DeathsFront, DeathsBack, DeathsLeft, DeathsRight);
	UAnimSequenceBase* Anim = Set.IsEmpty() ? nullptr : Set[FMath::RandRange(0, Set.Num() - 1)].Get();
	if (!Anim)
	{
		return false;
	}
	StopAllMontages(0.1f);
	UE_LOG(LogTemp, Log, TEXT("[OperatorAnim] %s dies with %s"), *Character->GetName(), *Anim->GetName());
	return PlayInSlot(Anim, FullBodySlot, 0.08f, 0.2f, 1.0f, 1, /*bHoldEnd=*/ true) != nullptr;
}

float UFPSOperatorAnimInstance::PlaySlide(EFPSSlideAnim Piece)
{
	const int32 Index = int32(Piece);
	UAnimSequenceBase* Anim = SlideAnims.IsValidIndex(Index) ? SlideAnims[Index].Get() : nullptr;
	if (!Anim)
	{
		return 0.0f;
	}
	return PlayMove(Anim, 0.12f, 0.2f, 1.0f, Piece == EFPSSlideAnim::Loop ? 20 : 1, false) ? Anim->GetPlayLength() : 0.0f;
}

bool UFPSOperatorAnimInstance::PlayMove(UAnimSequenceBase* Anim, float BlendIn, float BlendOut, float Rate, int32 Loops, bool bHoldEnd)
{
	UAnimMontage* Montage = PlayInSlot(Anim, LocomotionSlot, BlendIn, BlendOut, Rate, Loops, bHoldEnd);
	if (!Montage)
	{
		return false;
	}
	MoveMontage = Montage;
	// The animations carry their own movement. The movement component decides how far it goes, on every PC the same.
	if (FAnimMontageInstance* Instance = GetActiveInstanceForMontage(Montage))
	{
		Instance->PushDisableRootMotion();
	}
	return true;
}

void UFPSOperatorAnimInstance::PlayDive(const FVector& WorldDirection, float Seconds)
{
	const AFPSCharacter* Character = OwnerCharacter.Get();
	if (!Character)
	{
		return;
	}
	const TArray<TSoftObjectPtr<UAnimSequenceBase>>& Set = PickSide(*Character, -WorldDirection, DivesFront, DivesBack, DivesLeft, DivesRight);
	if (UAnimSequenceBase* Anim = Set.IsEmpty() ? nullptr : Set[0].Get())
	{
		PlayMove(Anim, 0.1f, 0.3f, Anim->GetPlayLength() / FMath::Max(Seconds, 0.1f), 1, /*bHoldEnd=*/ true);
	}
}

void UFPSOperatorAnimInstance::StopDive(float BlendOut)
{
	StopSlide(BlendOut);
}

void UFPSOperatorAnimInstance::Flinch(EFPSBodyDamageZone Zone)
{
	const float Side = FMath::RandBool() ? 1.0f : -1.0f;
	switch (Zone)
	{
	case EFPSBodyDamageZone::Head:
	case EFPSBodyDamageZone::Neck:
		FlinchGoal = FRotator(38.0f, 22.0f * Side, 0.0f);
		break;
	case EFPSBodyDamageZone::UpperArms:
	case EFPSBodyDamageZone::LowerArms:
	case EFPSBodyDamageZone::Hands:
		FlinchGoal = FRotator(-18.0f, 40.0f * Side, 0.0f);
		break;
	case EFPSBodyDamageZone::Thighs:
	case EFPSBodyDamageZone::Calves:
	case EFPSBodyDamageZone::Feet:
		FlinchGoal = FRotator(-40.0f, 12.0f * Side, 0.0f);
		break;
	default:
		FlinchGoal = FRotator(10.0f, 8.0f * Side, 0.0f);
		break;
	}
}

void UFPSOperatorAnimInstance::StopSlide(float BlendOut)
{
	if (const UAnimMontage* Montage = MoveMontage.Get())
	{
		Montage_Stop(BlendOut, Montage);
		MoveMontage.Reset();
	}
}
