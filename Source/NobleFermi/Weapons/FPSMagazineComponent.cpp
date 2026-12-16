#include "Weapons/FPSMagazineComponent.h"

#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sound/SoundBase.h"
#include "Weapons/FPSFallingBody.h"
#include "Weapons/FPSWeaponBase.h"
#include "Weapons/FPSWeaponDataAsset.h"

namespace MagazineReload
{
	const FName Hand(TEXT("hand_l"));
	constexpr float AtTheGun = 8.0f;       // cm between where the hand holds it and where it belongs
	constexpr float PalmReach = 16.0f;     // it never hangs further from the wrist than this
	constexpr float SlideIn = 0.05f;       // part of the reload
	constexpr float SlideCm = 4.5f;
	constexpr float BoltAfter = 0.14f;     // part of the reload, after the magazine is in
	constexpr float GroundSeconds = 25.0f;
	constexpr float Kilos = 0.4f;

	/** A shotgun is loaded shell by shell, and a revolver's cylinder stays on the gun. */
	bool HasLooseMagazine(const UFPSWeaponDataAsset& Data)
	{
		return Data.Archetype != EFPSWeaponArchetype::Shotgun && !Data.GetName().Contains(TEXT("W07"));
	}
}

UFPSMagazineComponent::UFPSMagazineComponent()
{
	PrimaryComponentTick.bCanEverTick = false;  // the weapon calls Update while it reloads
}

void UFPSMagazineComponent::BeginPlay()
{
	Super::BeginPlay();
	InsertSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Reloads/A_Reload_Phase3_MagInsert_Cocking.A_Reload_Phase3_MagInsert_Cocking"));
	BoltSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Reloads/A_Reload_Phase4_BoltCatch_Release.A_Reload_Phase4_BoltCatch_Release"));

	FString Value;
	TArray<FString> Parts;
	if (FParse::Value(FCommandLine::Get(), TEXT("NFMag="), Value, /*bShouldStopOnSeparator=*/ false) && Value.ParseIntoArray(Parts, TEXT(",")) == 5)
	{
		PullAt = FCString::Atof(*Parts[0]);
		LetGoAt = FCString::Atof(*Parts[1]);
		FetchAt = FCString::Atof(*Parts[2]);
		EarliestIn = FCString::Atof(*Parts[3]);
		LatestIn = FCString::Atof(*Parts[4]);
	}
}

AFPSWeaponBase* UFPSMagazineComponent::GetWeapon() const
{
	return Cast<AFPSWeaponBase>(GetOwner());
}

AFPSCharacter* UFPSMagazineComponent::GetShooter() const
{
	AFPSCharacter* Shooter = GetOwner() ? Cast<AFPSCharacter>(GetOwner()->GetOwner()) : nullptr;
	return Shooter && Shooter->UsesSampleLocomotion() && Shooter->GetMesh() ? Shooter : nullptr;
}

bool UFPSMagazineComponent::Begin(bool bEmpty)
{
	End();
	const AFPSWeaponBase* Weapon = GetWeapon();
	const UStaticMeshComponent* InGun = Weapon ? Weapon->MagazineMesh.Get() : nullptr;
	const UFPSWeaponDataAsset* Data = Weapon ? Weapon->WeaponDataAsset.Get() : nullptr;
	if (!GetShooter() || !InGun || !InGun->GetStaticMesh() || !InGun->IsVisible() || !Data || !MagazineReload::HasLooseMagazine(*Data)
		|| GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	Stage = EStage::InGun;
	bWasEmpty = bEmpty;
	bBoltDone = false;
	InsertedAt = 0.0f;
	return true;
}

void UFPSMagazineComponent::Update(float Alpha)
{
	AFPSWeaponBase* Weapon = GetWeapon();
	const AFPSCharacter* Shooter = GetShooter();
	if (Stage == EStage::None || !Weapon)
	{
		return;
	}
	if (!Shooter || Shooter->IsDead())
	{
		End();
		return;
	}

	switch (Stage)
	{
	case EStage::InGun:
		if (Alpha >= PullAt)
		{
			const FTransform Old = Weapon->MagazineMesh->GetComponentTransform();
			TakeIntoHand(*Shooter);
			ShowInGun(false);
			if (bWasEmpty)
			{
				// Out by its own weight, while the hand is already on its way to the rig.
				HandMagazine->SetVisibility(false);
				Drop(Old, Shooter->GetVelocity() - Weapon->GetActorUpVector() * 90.0f);
				Stage = EStage::HandEmpty;
			}
			else
			{
				Stage = EStage::OldInHand;
			}
		}
		break;

	case EStage::OldInHand:
		if (Alpha >= LetGoAt)
		{
			HandMagazine->SetVisibility(false);
			Drop(HandMagazine->GetComponentTransform(), Shooter->GetVelocity() + Shooter->GetActorForwardVector() * 40.0f);
			Stage = EStage::HandEmpty;
		}
		break;

	case EStage::HandEmpty:
		if (Alpha >= FetchAt)
		{
			HandMagazine->SetVisibility(true);
			Stage = EStage::NewInHand;
		}
		break;

	case EStage::NewInHand:
	{
		const float Away = FVector::Dist(HandMagazine->GetComponentLocation(), Weapon->MagazineMesh->GetComponentLocation());
		if ((Alpha >= EarliestIn && Away < MagazineReload::AtTheGun) || Alpha >= LatestIn)
		{
			HandMagazine->SetVisibility(false);
			ShowInGun(true);
			Weapon->JoltGun();
			PlayAt(InsertSound, 0.6f);
			InsertedAt = Alpha;
			Stage = EStage::Inserted;
		}
		break;
	}

	case EStage::Inserted:
		if (bWasEmpty && !bBoltDone && Alpha >= InsertedAt + MagazineReload::BoltAfter)
		{
			bBoltDone = true;
			Weapon->JoltGun();
			PlayAt(BoltSound, 0.6f);
		}
		break;

	default:
		break;
	}

	// The last bit of the way in.
	if (Weapon->MagazineRoot)
	{
		const float Left = Stage == EStage::Inserted ? 1.0f - FMath::Clamp((Alpha - InsertedAt) / MagazineReload::SlideIn, 0.0f, 1.0f) : 0.0f;
		Weapon->MagazineRoot->SetRelativeLocation(Weapon->GetMagazineRestLocation() - FVector(0.0f, 0.0f, MagazineReload::SlideCm * Left));
		Weapon->MagazineRoot->SetRelativeRotation(FRotator::ZeroRotator);
	}
}

void UFPSMagazineComponent::End()
{
	if (Stage == EStage::None)
	{
		return;
	}
	Stage = EStage::None;
	if (HandMagazine)
	{
		HandMagazine->SetVisibility(false);
	}
	ShowInGun(true);
}

void UFPSMagazineComponent::ShowInGun(bool bShow) const
{
	const AFPSWeaponBase* Weapon = GetWeapon();
	if (Weapon && Weapon->MagazineMesh)
	{
		Weapon->MagazineMesh->SetVisibility(bShow);
	}
}

void UFPSMagazineComponent::TakeIntoHand(const AFPSCharacter& Shooter)
{
	const UStaticMeshComponent* InGun = GetWeapon()->MagazineMesh;
	USkeletalMeshComponent* Body = Shooter.GetMesh();
	if (!HandMagazine)
	{
		HandMagazine = NewObject<UStaticMeshComponent>(GetOwner());
		HandMagazine->SetMobility(EComponentMobility::Movable);
		HandMagazine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		HandMagazine->SetupAttachment(Body, MagazineReload::Hand);
		HandMagazine->RegisterComponent();
	}
	HandMagazine->SetStaticMesh(InGun->GetStaticMesh());
	for (int32 Index = 0; Index < InGun->GetNumMaterials(); ++Index)
	{
		HandMagazine->SetMaterial(Index, InGun->GetMaterial(Index));
	}
	// The hand is at the magazine now: keep it in the fingers as it is. The new one is held the same way.
	const FTransform HandNow = Body->GetSocketTransform(MagazineReload::Hand);
	FTransform InHand = InGun->GetComponentTransform().GetRelativeTransform(HandNow);
	InHand.SetTranslation(InHand.GetTranslation().GetClampedToMaxSize(MagazineReload::PalmReach));
	HandMagazine->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, MagazineReload::Hand);
	HandMagazine->SetRelativeTransform(InHand);
	HandMagazine->SetVisibility(true);
}

void UFPSMagazineComponent::Drop(const FTransform& Where, const FVector& Velocity) const
{
	UStaticMesh* Mesh = HandMagazine ? HandMagazine->GetStaticMesh() : nullptr;
	if (!Mesh || !GetWorld())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AActor* Dropped = GetWorld()->SpawnActor<AActor>(Params);
	if (!Dropped)
	{
		return;
	}
	UStaticMeshComponent* Model = NewObject<UStaticMeshComponent>(Dropped);
	Model->SetMobility(EComponentMobility::Movable);
	Model->SetStaticMesh(Mesh);
	for (int32 Index = 0; Index < HandMagazine->GetNumMaterials(); ++Index)
	{
		Model->SetMaterial(Index, HandMagazine->GetMaterial(Index));
	}
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Model->SetCanEverAffectNavigation(false);
	Dropped->SetRootComponent(Model);
	Model->SetWorldTransform(Where);
	Model->RegisterComponent();
	const FBox Shape = Mesh->GetBoundingBox();
	const FVector Scale = Where.GetScale3D();
	FPSFallingBody::Start(*Dropped, FBox(Shape.Min * Scale, Shape.Max * Scale), MagazineReload::Kilos, Velocity, 220.0f);
	Dropped->SetLifeSpan(MagazineReload::GroundSeconds);
}

void UFPSMagazineComponent::PlayAt(USoundBase* Sound, float Volume) const
{
	if (Sound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, Sound, GetOwner()->GetActorLocation(), Volume, 120.0f, 1500.0f,
			FMath::FRandRange(0.97f, 1.03f), EFPSAudioChannel::SFX);
	}
}
