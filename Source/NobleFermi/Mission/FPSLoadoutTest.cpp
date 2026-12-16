#include "Mission/FPSLoadoutTest.h"
#include "Camera/CameraActor.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSMeleeComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Mission/FPSCampaignSave.h"
#include "UnrealClient.h"
#include "Weapons/FPSWeaponBase.h"
#include "Weapons/FPSWeaponDataAsset.h"

bool UFPSLoadoutTest::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && FParse::Param(FCommandLine::Get(), TEXT("NFLoadoutTest")) && Super::ShouldCreateSubsystem(Outer);
}

void UFPSLoadoutTest::Check(const FString& What, bool bPassed)
{
	Failed += bPassed ? 0 : 1;
	UE_LOG(LogTemp, Log, TEXT("[LoadoutTest] %s: %s"), bPassed ? TEXT("PASS") : TEXT("FAIL"), *What);
}

void UFPSLoadoutTest::Shot(const FString& Name) const
{
	FScreenshotRequest::RequestScreenshot(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("Loadout"), Name + TEXT(".png")), true, false);
}

bool UFPSLoadoutTest::FindGuard(AFPSCharacter& Player)
{
	float Best = MAX_FLT;
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist(It->GetActorLocation(), Player.GetActorLocation());
		if (It->IsTacticalBot() && !It->IsDead() && Distance < Best)
		{
			Best = Distance;
			Guard = *It;
		}
	}
	return Guard.IsValid() && !Guard->IsDead();
}

void UFPSLoadoutTest::StandAt(AFPSCharacter& Player, bool bBehind) const
{
	// The guard keeps moving and turning: hold him still for the picture.
	const FVector Facing = Guard->GetActorForwardVector().GetSafeNormal2D();
	const FVector Spot = Guard->GetActorLocation() + Facing * (bBehind ? -115.0f : 115.0f) + FVector(0.0f, 0.0f, 5.0f);
	const FRotator Look(0.0f, (Guard->GetActorLocation() - Spot).Rotation().Yaw, 0.0f);
	Player.TeleportTo(Spot, Look, false, true);
	Player.GetController()->SetControlRotation(Look);
}

void UFPSLoadoutTest::LookFromSide(const AFPSCharacter& Player)
{
	if (!SideCamera.IsValid())
	{
		SideCamera = GetWorld()->SpawnActor<ACameraActor>();
		SideCamera->Tags.Add(AFPSCharacter::AllowedViewTag);
		SideCamera->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		UPointLightComponent* Lamp = NewObject<UPointLightComponent>(SideCamera.Get());
		Lamp->SetMobility(EComponentMobility::Movable);
		Lamp->SetupAttachment(SideCamera->GetRootComponent());
		Lamp->SetIntensity(3000.0f);
		Lamp->SetAttenuationRadius(900.0f);
		Lamp->RegisterComponent();
	}
	const FVector Target = Player.GetActorLocation() + Player.GetActorForwardVector() * 50.0f + FVector(0.0f, 0.0f, 30.0f);
	const FVector Spot = Target + Player.GetActorRightVector() * 190.0f + Player.GetActorForwardVector() * 40.0f;
	SideCamera->SetActorLocationAndRotation(Spot, (Target - Spot).Rotation());
	UGameplayStatics::GetPlayerController(this, 0)->SetViewTarget(SideCamera.Get());
}

void UFPSLoadoutTest::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AFPSCharacter* Player = PC ? Cast<AFPSCharacter>(PC->GetPawn()) : nullptr;
	if (!Player || Player->IsDead() || !Player->InventoryComponent)
	{
		return;
	}
	UFPSInventoryComponent* Inventory = Player->InventoryComponent;
	UFPSEquipmentComponent* Equipment = Player->GetEquipmentComponent();
	UFPSMeleeComponent* Melee = Player->FindComponentByClass<UFPSMeleeComponent>();
	Player->GetHealthComponent()->Heal(100.0f);

	Clock += DeltaTime;
	++Frame;
	const auto Next = [this]()
	{
		++Step;
		Clock = 0.0f;
		Frame = 0;
	};

	if (Step == 0)
	{
		if (Clock < 8.0f)
		{
			return;
		}
		const FFPSLoadout& Wanted = UFPSCampaignSave::Get().Loadout;
		for (int32 Slot = 0; Slot < Inventory->GetNumSlots(); ++Slot)
		{
			const FName Id = Wanted.Get((EFPSLoadoutSlot)Slot);
			const AFPSWeaponBase* Weapon = Inventory->GetWeapon(Slot);
			const FString Has = Weapon && Weapon->WeaponDataAsset ? Weapon->WeaponDataAsset->GetName().RightChop(3) : TEXT("None");
			Check(FString::Printf(TEXT("slot %d holds %s, wanted %s, ammo %d + %d"), Slot + 1, *Has, *Id.ToString(), Weapon ? Weapon->GetCurrentAmmo() : 0, Weapon ? Weapon->GetReserveAmmo() : 0), Has == Id.ToString());
		}
		Check(FString::Printf(TEXT("%d frag, %d flash"), Equipment->GetLethalCount(), Equipment->GetTacticalCount()),
			Equipment->GetLethalCount() == (Wanted.Get(EFPSLoadoutSlot::Frag).IsNone() ? 0 : 1) && Equipment->GetTacticalCount() == (Wanted.Get(EFPSLoadoutSlot::Flash).IsNone() ? 0 : 1));
		Equipment->ResupplyEquipment(5, 5);
		Check(FString::Printf(TEXT("never more than one of each: %d and %d after five"), Equipment->GetLethalCount(), Equipment->GetTacticalCount()), Equipment->GetLethalCount() == 1 && Equipment->GetTacticalCount() == 1);
		Next();
	}
	else if (Step <= 4)  // every weapon in the hands
	{
		const int32 Slot = Step - 1;
		if (Frame == 1)
		{
			Inventory->EquipSlot(Slot);
		}
		if (Clock > 1.6f)
		{
			Shot(FString::Printf(TEXT("Hand_%d"), Slot + 1));
			Next();
		}
	}
	else if (Step == 5)  // the wheel
	{
		if (Frame == 1)
		{
			Player->OnWeaponWheelPressed();
		}
		if (Clock > 1.2f)
		{
			Shot(TEXT("Wheel"));
			Next();
		}
	}
	else if (Step == 6)
	{
		if (Frame == 1)
		{
			return;
		}
		Player->OnWeaponWheelReleased();
		Next();
	}
	else if (Step == 7)  // from behind, with a gun in the hands
	{
		if (Frame == 1)
		{
			for (GunSlot = 0; !Inventory->GetWeapon(GunSlot); ++GunSlot) {}
			Inventory->EquipSlot(GunSlot);
		}
		if (Clock > 1.0f && FindGuard(*Player))
		{
			StandAt(*Player, true);
			Next();
		}
		else if (Clock > 60.0f)
		{
			Check(TEXT("a guard to stab"), false);
			Step = 10;
		}
	}
	else if (Step == 8 || Step == 9)
	{
		const bool bBehind = Step == 8;
		if (!Melee)
		{
			Check(TEXT("there is a blade"), Inventory->GetBlade() == nullptr);
			Step = 10;
			return;
		}
		if (Frame == 1 && !bBehind)
		{
			Guard = nullptr;
			Swings = 0;
		}
		if (!Guard.IsValid() && (Clock < 1.5f || !FindGuard(*Player)))
		{
			if (Clock > 60.0f)
			{
				Check(TEXT("a second guard"), false);
				Next();
			}
			return;
		}
		if (Guard->IsDead())
		{
			if (Melee->IsSwinging())
			{
				return;
			}
			Check(FString::Printf(TEXT("%s: dead after %d swings"), bBehind ? TEXT("from behind") : TEXT("from the front"), Swings), bBehind ? Swings == 1 : Swings >= 2);
			Check(FString::Printf(TEXT("back to the gun in slot %d"), Inventory->GetActiveSlotIndex() + 1), Inventory->GetActiveSlotIndex() == GunSlot);
			Next();
			return;
		}
		if (!Melee->IsSwinging())
		{
			if (Swings >= 6)
			{
				Check(TEXT("the blade kills"), false);
				Next();
				return;
			}
			StandAt(*Player, bBehind);
			LookFromSide(*Player);
			Melee->Swing();
			++Swings;
		}
		else
		{
			Shot(FString::Printf(TEXT("%s_%d_%02d"), bBehind ? TEXT("Behind") : TEXT("Front"), Swings, Frame));
		}
	}
	else if (Step == 10)
	{
		if (Frame == 1)
		{
			PC->SetViewTarget(Player);
			Equipment->ThrowTactical();
		}
		if (Clock > 2.0f)
		{
			Check(FString::Printf(TEXT("%d flash left after throwing it"), Equipment->GetTacticalCount()), Equipment->GetTacticalCount() == 0);
			Next();
		}
	}
	else if (Step == 11)
	{
		UE_LOG(LogTemp, Log, TEXT("[LoadoutTest] done: %d failed"), Failed);
		++Step;
		FGenericPlatformMisc::RequestExit(false);
	}
}
