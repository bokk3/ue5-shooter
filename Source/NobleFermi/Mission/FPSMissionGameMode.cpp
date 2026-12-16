#include "Mission/FPSMissionGameMode.h"
#include "Mission/FPSGuardBrainComponent.h"
#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Mission/FPSCampaignSave.h"
#include "Mission/FPSMissionList.h"
#include "Mission/FPSMissionTravel.h"
#include "Mission/FPSMissionWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSOperatorCameraComponent.h"
#include "Character/FPSWearableComponent.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "HAL/PlatformFileManager.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RHIGlobals.h"
#include "Multiplayer/FPSMultiplayerGameState.h"
#include "Settings/FPSGraphicsOptions.h"
#include "UnrealClient.h"
#include "Weapons/FPSWeaponBase.h"

namespace
{
	constexpr float GuardDamage = 15.0f;     // per round; the operator takes 200 (health + plates)
	constexpr float GuardShield = 30.0f;     // thin vests: a body burst or one headshot and a half
	constexpr float BodyHearing = 900.0f;
	constexpr float CorpseSeconds = 25.0f;
	constexpr int32 MaxBodies = 6;
	constexpr int32 LootAmmo = 30;
	constexpr int32 MaxGrenades = FFPSLoadout::MaxThrowables;  // of each kind; a checkpoint gives one of each back, a body sometimes one
	constexpr float LootGrenadeChance = 0.3f;
	constexpr float LootRange = 170.0f;
	constexpr float InteractRange = 260.0f;
	constexpr float HealAfter = 5.0f;
	constexpr float HealPerSecond = 14.0f;
}

AFPSMissionGameMode::AFPSMissionGameMode()
{
	RespawnDelaySeconds = 3.5f;
}

void AFPSMissionGameMode::BeginPlay()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (AFPSMissionZone* Zone = Cast<AFPSMissionZone>(*It))
		{
			Zones.Add(Zone);
		}
		else if (AFPSMissionGuardSpawn* Spawn = Cast<AFPSMissionGuardSpawn>(*It))
		{
			GuardSpawns.Add(Spawn);
		}
		else if (AFPSMissionAtmosphere* Found = Cast<AFPSMissionAtmosphere>(*It))
		{
			Atmosphere = Found;
		}
		else if (AFPSMissionRoute* FoundRoute = Cast<AFPSMissionRoute>(*It))
		{
			Route = FoundRoute;
		}
	}
	if (Atmosphere)
	{
		View.Title = Atmosphere->Title;
		View.Subtitle = Atmosphere->Subtitle;
	}
	ApplyLaptopBaseline();

	Zones.Sort([](const AFPSMissionZone& A, const AFPSMissionZone& B) { return A.Index < B.Index; });

	Super::BeginPlay();

	// No match clock or score limit in a mission.
	if (AFPSMultiplayerGameState* State = GetGameState<AFPSMultiplayerGameState>())
	{
		State->SetMatchPhase(EFPSMatchPhase::PreMatchCountdown);
	}

	bTour = FParse::Param(FCommandLine::Get(), TEXT("NFMissionTour"));
	bAutoPlay = FParse::Param(FCommandLine::Get(), TEXT("NFMissionPlay"));
	if (bTour || bAutoPlay)
	{
		UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), TEXT("DisableAllScreenMessages"));
	}

	UE_LOG(LogTemp, Log, TEXT("[Mission] %d zones, %d guard spawns, atmosphere %d, route points %d"),
		Zones.Num(), GuardSpawns.Num(), Atmosphere ? 1 : 0, Route ? Route->Points.Num() : 0);

	int32 StartZone = 0;
	FParse::Value(FCommandLine::Get(), TEXT("NFMissionZone="), StartZone);
	EnterZone(FMath::Clamp(StartZone, 0, FMath::Max(0, Zones.Num() - 1)));
	if (StartZone > 0)
	{
		if (AFPSCharacter* Player = GetPlayer())
		{
			if (const AActor* Start = ChoosePlayerStart(Player->GetController()))
			{
				Player->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
				Player->GetController()->SetControlRotation(Start->GetActorRotation());
			}
		}
	}
}

void AFPSMissionGameMode::ApplyLaptopBaseline()
{
	// Integrated graphics: the full-screen effects cost about 95 ms a frame on an Intel HD 520 whatever is in view, and this
	// level is lit to do without them (contact shade is painted into the ground, the lights cast no shadows). 10 -> 55 fps.
	// Not r.EyeAdaptationQuality 0: the engine then ignores the exposure too, and with it the moods and night vision.
	if (UFPSGraphicsOptions::GetSystem().bIntegrated && !FParse::Param(FCommandLine::Get(), TEXT("NFFullQuality")))
	{
		for (const TCHAR* Setting : { TEXT("r.AntiAliasingMethod 1"), TEXT("r.ScreenPercentage 70"), TEXT("r.AmbientOcclusionLevels 0"),
			TEXT("r.SSR.Quality 0"), TEXT("r.ReflectionMethod 0"), TEXT("r.SSGI.Enable 0"), TEXT("r.BloomQuality 1"), TEXT("r.LensFlareQuality 0"),
			TEXT("r.Tonemapper.Quality 2"), TEXT("r.ShadowQuality 0") })
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), Setting);
		}
		UE_LOG(LogTemp, Log, TEXT("[Mission] %s: lean screen effects (-NFFullQuality keeps them)"), *GRHIAdapterName);
	}
}

AFPSCharacter* AFPSMissionGameMode::GetPlayer() const
{
	return Cast<AFPSCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

AFPSMissionZone* AFPSMissionGameMode::FindZone(int32 Index) const
{
	for (AFPSMissionZone* Zone : Zones)
	{
		if (Zone && Zone->Index == Index)
		{
			return Zone;
		}
	}
	return nullptr;
}

AActor* AFPSMissionGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// The last checkpoint at or before the current zone.
	APlayerStart* Best = nullptr;
	int32 BestIndex = -1;
	for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
	{
		for (const FName& Tag : It->Tags)
		{
			const FString Text = Tag.ToString();
			if (Text.StartsWith(TEXT("Checkpoint")))
			{
				const int32 Index = FCString::Atoi(*Text.RightChop(10));
				if (Index <= FMath::Max(0, CurrentZone) && Index > BestIndex)
				{
					BestIndex = Index;
					Best = *It;
				}
			}
		}
	}
	return Best ? static_cast<AActor*>(Best) : Super::ChoosePlayerStart_Implementation(Player);
}

void AFPSMissionGameMode::FinishRestartPlayer(AController* NewPlayer, const FRotator& StartRotation)
{
	Super::FinishRestartPlayer(NewPlayer, StartRotation);

	AFPSCharacter* Player = NewPlayer ? Cast<AFPSCharacter>(NewPlayer->GetPawn()) : nullptr;
	if (!Player || !NewPlayer->IsLocalPlayerController())
	{
		return;
	}
	Player->SetOperatorCamo(1);  // woodland
	Player->UseLevelExposure();  // the moods and night vision set it
	UE_LOG(LogTemp, Log, TEXT("[Mission] player in at %s, zone %d, health %.0f, weapon %s"), *Player->GetActorLocation().ToCompactString(), CurrentZone,
		Player->GetHealthComponent()->GetCurrentHealth(), *GetNameSafe(Player->GetCurrentWeapon()));
	Player->InventoryComponent->UseLoadout(UFPSCampaignSave::Get().Loadout);
	View.bPlayerDead = false;
	LastHealth = 100.0f;
	HealDelay = 0.0f;

	// The light starts in front of the operator, so it doesn't light their own back.
	Flashlight = NewObject<USpotLightComponent>(Player, TEXT("MissionFlashlight"));
	Flashlight->SetupAttachment(Player->FollowCamera);
	Flashlight->RegisterComponent();
	Flashlight->SetRelativeLocation(FVector(Player->OperatorCamera->GetArmLength() + 40.0f, -20.0f, -15.0f));
	Flashlight->SetIntensityUnits(ELightUnits::Unitless);
	Flashlight->SetIntensity(9000.0f);
	Flashlight->SetAttenuationRadius(2600.0f);
	Flashlight->SetInnerConeAngle(10.0f);
	Flashlight->SetOuterConeAngle(24.0f);
	Flashlight->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
	Flashlight->SetCastShadows(UFPSGraphicsOptions::IsWanted(EFPSGraphicsOption::Shadows));
	Flashlight->SetVisibility(bFlashlightOn);

	if (Atmosphere)
	{
		Atmosphere->SnapNextFrame();
	}
	for (AFPSCharacter* Guard : Guards)
	{
		if (UFPSGuardBrainComponent* Brain = Guard ? Guard->FindComponentByClass<UFPSGuardBrainComponent>() : nullptr)
		{
			Brain->ResetToPost();
		}
	}
	if (APlayerController* PC = Cast<APlayerController>(NewPlayer))
	{
		if (!Widget)
		{
			Widget = CreateWidget<UFPSMissionWidget>(PC, UFPSMissionWidget::StaticClass());
			if (Widget)
			{
				Widget->AddToViewport(5);
			}
		}
		// A dead operator's input stays disabled on the controller's pawn only; make sure the new one listens.
		Player->EnableInput(PC);
	}
}

void AFPSMissionGameMode::RaiseEvent(FName Event)
{
	if (Event.IsNone())
	{
		return;
	}
	int32 Spawns = 0;
	for (const AFPSMissionGuardSpawn* Spawn : GuardSpawns)
	{
		if (Spawn && Spawn->SpawnEvent == Event)
		{
			FPendingSpawn& Pending = PendingSpawns.AddDefaulted_GetRef();
			Pending.Spawn = Spawn;
			Pending.Delay = Spawn->SpawnDelay;
			++Spawns;
		}
	}
	// Level pieces react through tags: "Remove:<Event>" (a gate opens) and "Show:<Event>" (a light comes on).
	const FName RemoveTag(*FString::Printf(TEXT("Remove:%s"), *Event.ToString()));
	const FName ShowTag(*FString::Printf(TEXT("Show:%s"), *Event.ToString()));
	int32 Removed = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(RemoveTag))
		{
			It->Destroy();
			++Removed;
		}
		else if (It->ActorHasTag(ShowTag))
		{
			It->SetActorHiddenInGame(false);
			It->SetActorEnableCollision(true);
		}
		if (AFPSMissionSetPiece* Piece = Cast<AFPSMissionSetPiece>(*It))
		{
			Piece->Hear(Event);
		}
	}
	if (Atmosphere)
	{
		Atmosphere->OnMissionEvent(Event);
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] event %s: %d guards on the way, %d level pieces removed"), *Event.ToString(), Spawns, Removed);
}

void AFPSMissionGameMode::SetObjective(const FString& Text)
{
	if (!Text.IsEmpty() && View.Objective != Text)
	{
		View.Objective = Text;
		View.ObjectiveAge = 0.0f;
	}
}

void AFPSMissionGameMode::ShowToast(const FString& Text)
{
	View.Toast = Text;
	View.ToastAge = 0.0f;
}

void AFPSMissionGameMode::EnterZone(int32 NewZone)
{
	const AFPSMissionZone* Zone = FindZone(NewZone);
	if (!Zone)
	{
		return;
	}
	// Skipped zones (a test start, or a player who found another way) still raise their events, so nothing is missing.
	for (int32 Index = CurrentZone + 1; Index < NewZone; ++Index)
	{
		if (const AFPSMissionZone* Skipped = FindZone(Index))
		{
			RaiseEvent(Skipped->DoneEvent);
		}
	}
	CurrentZone = NewZone;
	bGoalDone = Zone->Goal == EFPSMissionGoal::None;
	GoalTimer = 0.0f;
	View.AreaName = Zone->AreaName;
	View.AreaAge = 0.0f;
	SetObjective(Zone->Objective);
	if (NewZone > 0)
	{
		ShowToast(TEXT("CHECKPOINT  //  +1 FRAG  +1 FLASH"));
		if (AFPSCharacter* Player = GetPlayer())
		{
			Player->GetEquipmentComponent()->ResupplyEquipment(1, 1);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] entered zone %d (%s) at %.1fs"), NewZone, *Zone->AreaName, GetWorld()->GetTimeSeconds());
	RaiseEvent(FName(*FString::Printf(TEXT("Zone%d"), NewZone)));
}

void AFPSMissionGameMode::SpawnGuard(const AFPSMissionGuardSpawn* Spawn)
{
	UClass* GuardClass = BotPawnClass ? *BotPawnClass : AFPSCharacter::StaticClass();
	const FTransform Transform(FRotator(0.0f, Spawn->GetActorRotation().Yaw, 0.0f), Spawn->GetActorLocation());
	AFPSCharacter* Guard = GetWorld()->SpawnActorDeferred<AFPSCharacter>(GuardClass, Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Guard)
	{
		return;
	}
	if (Guard->HealthComponent)
	{
		Guard->HealthComponent->MaxShield = GuardShield;
	}
	if (Guard->WearableComponent)
	{
		Guard->WearableComponent->DefaultWearables.Reset();
		for (const FString& Name : Spawn->Outfit)
		{
			if (UFPSWearableDefinition* Item = UFPSWearableComponent::FindDefinition(Name))
			{
				Guard->WearableComponent->DefaultWearables.Add(Item);
			}
		}
	}
	Guard->FinishSpawning(Transform);
	Guard->SpawnDefaultController();
	Guard->InitializeAsTacticalBot(Guards.Num(), Spawn->Callsign, EFPSPlayerTeam::Bravo);
	Guard->SetExternalBotBrain(true);
	Guard->WearOutfit(EFPSOperatorOutfit::Militia);

	if (USkeletalMeshComponent* Body = Guard->GetMesh())
	{
		// Motion matching is the biggest CPU cost per guard: skip it when the guard isn't on screen.
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Body->bEnableUpdateRateOptimizations = true;
	}
	UFPSGuardBrainComponent* Brain = NewObject<UFPSGuardBrainComponent>(Guard, TEXT("GuardBrain"));
	Brain->RegisterComponent();
	Brain->Setup(Spawn);
	if (Guard->InventoryComponent)
	{
		for (AFPSWeaponBase* Weapon : { Guard->InventoryComponent->GetPrimaryWeapon(), Guard->InventoryComponent->GetSecondaryWeapon(), Guard->InventoryComponent->GetSidearmWeapon() })
		{
			if (Weapon)
			{
				Weapon->BaseDamage = GuardDamage;
				Weapon->bIsSuppressed = false;
			}
		}
	}
	Guards.Add(Guard);
	UE_LOG(LogTemp, Log, TEXT("[Mission] guard %s at %s (%d alive)"), *Spawn->Callsign, *Guard->GetActorLocation().ToCompactString(), Guards.Num());
}

void AFPSMissionGameMode::HandleBotKilled(AFPSCharacter* DeadBot, AActor* KillerActor)
{
	if (!DeadBot)
	{
		return;
	}
	Guards.Remove(DeadBot);
	for (AFPSCharacter* Guard : Guards)
	{
		// A silent kill is still heard by whoever stands next to it.
		if (Guard && FVector::Dist(Guard->GetActorLocation(), DeadBot->GetActorLocation()) < BodyHearing)
		{
			if (UFPSGuardBrainComponent* Brain = Guard->FindComponentByClass<UFPSGuardBrainComponent>())
			{
				Brain->Alert(DeadBot->GetActorLocation(), false);
			}
		}
	}
	++View.Kills;
	FCorpse& Corpse = Corpses.AddDefaulted_GetRef();
	Corpse.Body = DeadBot;
	const AFPSCharacter* Player = GetPlayer();
	const FString Weapon = Player && Player->GetCurrentWeapon() ? Player->GetCurrentWeapon()->GetWeaponName().ToUpper() : FString();
	OnKillfeedEvent.Broadcast(TEXT("YOU"), DeadBot->GetBotCallsign(), DeadBot->WasHitByBlast() ? FString(TEXT("M67 FRAG")) : Weapon, false);
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s down (%d kills, %d guards left)"), *DeadBot->GetBotCallsign(), View.Kills, Guards.Num());
}

void AFPSMissionGameMode::NotifyPlayerKilled(AController* Killer, AController* Victim, const FString& WeaponName, bool bIsHeadshot)
{
	++View.Deaths;
	View.bPlayerDead = true;
	GoalTimer = 0.0f;
	UE_LOG(LogTemp, Log, TEXT("[Mission] player died (%d), back to checkpoint %d"), View.Deaths, CurrentZone);
	Super::NotifyPlayerKilled(Killer, Victim, WeaponName, bIsHeadshot);
}

void AFPSMissionGameMode::Win()
{
	View.bWon = true;
	View.WonAge = 0.0f;
	View.HoldRemaining = -1.0f;
	UE_LOG(LogTemp, Log, TEXT("[Mission] MISSION COMPLETE in %.0fs, %d kills, %d deaths"), View.ElapsedSeconds, View.Kills, View.Deaths);
	if (const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld()))
	{
		UFPSCampaignSave::Get().RecordWin(Mission->Id, View.ElapsedSeconds, View.Deaths);
	}
	for (AFPSCharacter* Guard : Guards)
	{
		if (Guard)
		{
			Guard->StopFire();
			if (UFPSGuardBrainComponent* Brain = Guard->FindComponentByClass<UFPSGuardBrainComponent>())
			{
				Brain->SetComponentTickEnabled(false);
			}
		}
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->SetIgnoreMoveInput(true);
	}
}

void AFPSMissionGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	View.AreaAge += DeltaSeconds;
	View.ObjectiveAge += DeltaSeconds;
	View.ToastAge += DeltaSeconds;
	View.MissionAge += DeltaSeconds;
	if (View.bWon)
	{
		View.WonAge += DeltaSeconds;
	}
	else
	{
		View.ElapsedSeconds += DeltaSeconds;
	}

	UpdateGuards(DeltaSeconds);
	UpdatePlayer(DeltaSeconds);
	if (!View.bWon)
	{
		UpdateGoal(DeltaSeconds);
	}
	if (bTour)
	{
		TickTour(DeltaSeconds);
	}
	else if (bAutoPlay)
	{
		TickAutoPlay(DeltaSeconds);
	}
}

void AFPSMissionGameMode::UpdateGuards(float DeltaSeconds)
{
	// One guard at a time: spawning a full operator takes a while on a slow machine, and six at once is a long freeze.
	SpawnCooldown -= DeltaSeconds;
	for (int32 Index = 0; Index < PendingSpawns.Num(); ++Index)
	{
		PendingSpawns[Index].Delay -= DeltaSeconds;
	}
	if (SpawnCooldown <= 0.0f && !bTour)
	{
		for (int32 Index = 0; Index < PendingSpawns.Num(); ++Index)
		{
			if (PendingSpawns[Index].Delay <= 0.0f)
			{
				if (const AFPSMissionGuardSpawn* Spawn = PendingSpawns[Index].Spawn.Get())
				{
					SpawnGuard(Spawn);
				}
				PendingSpawns.RemoveAt(Index);
				SpawnCooldown = 0.25f;
				break;
			}
		}
	}

	float Detection = 0.0f;
	bool bFight = false;
	for (const AFPSCharacter* Guard : Guards)
	{
		if (const UFPSGuardBrainComponent* Brain = Guard ? Guard->FindComponentByClass<UFPSGuardBrainComponent>() : nullptr)
		{
			Detection = FMath::Max(Detection, Brain->GetDetection());
			bFight |= Brain->GetState() == EFPSGuardState::Combat;
		}
	}
	View.Detection = Detection;
	View.bInFight = bFight;
	if (Atmosphere)
	{
		Atmosphere->CombatLevel = bFight && !View.bWon ? 1.0f : Detection * 0.7f;
	}

	AFPSCharacter* Player = GetPlayer();
	for (int32 Index = Corpses.Num() - 1; Index >= 0; --Index)
	{
		FCorpse& Corpse = Corpses[Index];
		Corpse.Age += DeltaSeconds;
		AFPSCharacter* Body = Corpse.Body.Get();
		if (!Body)
		{
			Corpses.RemoveAt(Index);
			continue;
		}
		const FVector BodyLocation = Body->GetMesh() ? Body->GetMesh()->GetBoneLocation(TEXT("pelvis")) : Body->GetActorLocation();
		if (!Corpse.bLooted && Player && !Player->IsDead() && FVector::Dist(BodyLocation, Player->GetActorLocation()) < LootRange)
		{
			if (AFPSWeaponBase* Weapon = Player->GetCurrentWeapon(); Weapon && Weapon->AddReserveAmmo(LootAmmo))
			{
				Corpse.bLooted = true;
				FString Found = FString::Printf(TEXT("+%d ROUNDS"), LootAmmo);
				UFPSEquipmentComponent* Equipment = Player->GetEquipmentComponent();
				if (FMath::FRand() < LootGrenadeChance)
				{
					const bool bFrag = FMath::RandBool() ? Equipment->GetLethalCount() < MaxGrenades : Equipment->GetTacticalCount() >= MaxGrenades;
					if ((bFrag ? Equipment->GetLethalCount() : Equipment->GetTacticalCount()) < MaxGrenades)
					{
						Equipment->ResupplyEquipment(bFrag ? 1 : 0, bFrag ? 0 : 1);
						Found += bFrag ? TEXT("  +1 FRAG") : TEXT("  +1 FLASH");
					}
				}
				ShowToast(Found);
			}
		}
		if (Corpse.Age > CorpseSeconds || Index < Corpses.Num() - MaxBodies)
		{
			if (AFPSWeaponBase* Weapon = Body->GetCurrentWeapon())
			{
				Weapon->Destroy();
			}
			Body->Destroy();
			Corpses.RemoveAt(Index);
		}
	}
}

void AFPSMissionGameMode::UpdatePlayer(float DeltaSeconds)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AFPSCharacter* Player = GetPlayer();
	if (!PC || !Player || Player->IsDead())
	{
		return;
	}

	if (View.bWon)
	{
		if (PC->WasInputKeyJustPressed(EKeys::Enter))
		{
			FPSMissionTravel::Restart(this);
		}
		else if (PC->WasInputKeyJustPressed(EKeys::BackSpace))
		{
			FPSMissionTravel::OpenMenu(this);
		}
		return;
	}

	if (PC->WasInputKeyJustPressed(EKeys::F))
	{
		bFlashlightOn = !bFlashlightOn;
	}
	if (PC->WasInputKeyJustPressed(EKeys::N) && Atmosphere)
	{
		Atmosphere->SetNightVision(!Atmosphere->IsNightVisionOn());
	}
	if (Flashlight)
	{
		Flashlight->SetVisibility(bFlashlightOn);
		Flashlight->SetRelativeLocation(FVector(Player->OperatorCamera->GetArmLength() + 40.0f, -20.0f, -15.0f));
		if (Atmosphere)
		{
			Flashlight->SetIntensity(Atmosphere->FlashlightIntensity);
		}
	}
	UFPSGuardBrainComponent::bPlayerLightOn = bFlashlightOn;

	View.UsePrompt.Reset();
	if (View.GoalProgress < 0.0f)  // a goal in reach has the [E] key
	{
		if (AFPSMissionDoor* Door = AFPSMissionDoor::FindUsable(GetWorld(), Player->GetActorLocation(), PC->GetControlRotation().Vector()))
		{
			View.UsePrompt = Door->GetPrompt();
			if (PC->WasInputKeyJustPressed(EKeys::E))
			{
				Door->Use();
			}
		}
	}

	// The rifle is suppressed, so the jungle can be cleared quietly; the other weapons wake everyone up.
	if (AFPSWeaponBase* Rifle = Player->InventoryComponent ? Player->InventoryComponent->GetPrimaryWeapon() : nullptr)
	{
		Rifle->bIsSuppressed = true;
	}

	// Plates recharge by themselves; in a mission health does too, after a few quiet seconds.
	if (UFPSHealthComponent* Health = Player->GetHealthComponent())
	{
		const float Total = Health->GetCurrentHealth() + Health->GetCurrentShield();
		HealDelay = Total < LastHealth - 0.5f ? HealAfter : FMath::Max(0.0f, HealDelay - DeltaSeconds);
		if (HealDelay <= 0.0f && Health->GetCurrentHealth() < Health->MaxHealth)
		{
			Health->Heal(HealPerSecond * DeltaSeconds);
		}
		LastHealth = Health->GetCurrentHealth() + Health->GetCurrentShield();
	}

	// A fall out of the level ends at the checkpoint instead of nowhere.
	if (Player->GetActorLocation().Z < -900.0f)
	{
		if (const AActor* Start = ChoosePlayerStart(PC))
		{
			Player->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
		}
	}

	if (bGoalDone)
	{
		for (int32 Index = Zones.Num() - 1; Index > 0; --Index)
		{
			const AFPSMissionZone* Zone = Zones[Index];
			if (Zone && Zone->Index == CurrentZone + 1 && Zone->Contains(Player->GetActorLocation()))
			{
				EnterZone(Zone->Index);
				break;
			}
		}
	}
}

void AFPSMissionGameMode::UpdateGoal(float DeltaSeconds)
{
	const AFPSMissionZone* Zone = FindZone(CurrentZone);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const AFPSCharacter* Player = GetPlayer();
	View.GoalProgress = -1.0f;
	View.HoldRemaining = -1.0f;
	View.bHoldPaused = false;
	if (!Zone || !PC || !Player)
	{
		return;
	}

	if (!bGoalDone)
	{
		View.bHasMarker = true;
		View.bMarkerIsGoal = true;
		View.Marker = Zone->GoalPoint;
		const bool bAlive = !Player->IsDead();
		if (Zone->Goal == EFPSMissionGoal::Interact)
		{
			if (bAlive && FVector::Dist(Player->GetActorLocation(), Zone->GoalPoint) < InteractRange)
			{
				const bool bHolding = PC->IsInputKeyDown(EKeys::E) || bAutoPlay;
				GoalTimer = bHolding ? GoalTimer + DeltaSeconds : 0.0f;
				View.GoalPrompt = Zone->GoalPrompt;
				View.GoalProgress = FMath::Clamp(GoalTimer / FMath::Max(0.1f, Zone->GoalSeconds), 0.0f, 1.0f);
			}
			else
			{
				GoalTimer = 0.0f;
			}
		}
		else if (Zone->Goal == EFPSMissionGoal::HoldOut)
		{
			const bool bInside = bAlive && Zone->Contains(Player->GetActorLocation(), 1.25f);
			GoalTimer += bInside ? DeltaSeconds : 0.0f;
			View.bHoldPaused = !bInside;
			View.GoalPrompt = Zone->GoalPrompt;
			View.StayText = Zone->StayText;
			View.HoldRemaining = FMath::Max(0.0f, Zone->GoalSeconds - GoalTimer);
		}
		if (GoalTimer >= Zone->GoalSeconds)
		{
			bGoalDone = true;
			UE_LOG(LogTemp, Log, TEXT("[Mission] goal of zone %d done"), Zone->Index);
			SetObjective(Zone->ObjectiveAfterGoal);
			RaiseEvent(Zone->DoneEvent);
			if (!FindZone(Zone->Index + 1))
			{
				Win();
			}
		}
		return;
	}

	const AFPSMissionZone* Next = FindZone(CurrentZone + 1);
	View.bHasMarker = Next != nullptr;
	View.bMarkerIsGoal = false;
	if (Next)
	{
		View.Marker = Next->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f);
	}
}

// ------------------------------------------------------------------------------------------------------------------
// Tests
// ------------------------------------------------------------------------------------------------------------------

namespace
{
	FString MissionShotDir()
	{
		const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("Mission"));
		FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir);
		return Dir;
	}
}

void AFPSMissionGameMode::TickTour(float DeltaSeconds)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}
	if (TourCameras.Num() == 0)
	{
		if (++TestFrames < 30)
		{
			return;
		}
		for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
		{
			// The level's own cameras only; the sample operator brings a camera rig actor of its own.
			if (It->ActorHasTag(TEXT("Tour")))
			{
				TourCameras.Add(*It);
			}
		}
		auto TourOrder = [](const AActor& Camera)
		{
			for (const FName& Tag : Camera.Tags)
			{
				const FString Text = Tag.ToString();
				if (Text.StartsWith(TEXT("Shot")))
				{
					return Text;
				}
			}
			return Camera.GetName();
		};
		TourCameras.Sort([TourOrder](const AActor& A, const AActor& B) { return TourOrder(A) < TourOrder(B); });
		TestFrames = 0;
		if (TourCameras.Num() == 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("[MissionTour] no cameras tagged Tour"));
			FGenericPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (TestStep >= TourCameras.Num())
	{
		if (++TestFrames > 20)
		{
			UE_LOG(LogTemp, Log, TEXT("[MissionTour] done, %d pictures"), TourCameras.Num());
			FGenericPlatformMisc::RequestExit(false);
			TestStep = 0;
		}
		return;
	}

	// The operator's camera code takes the view back every tick, so hide the operator from it and follow the tour camera.
	AActor* Camera = TourCameras[TestStep];
	if (APawn* Pawn = PC->GetPawn())
	{
		Pawn->SetActorTickEnabled(false);
		Pawn->SetActorHiddenInGame(true);
	}
	if (PC->GetViewTarget() != Camera)
	{
		PC->SetViewTarget(Camera);
		if (Atmosphere)
		{
			Atmosphere->SnapNextFrame();
		}
		TestTimer = 0.0f;
		TestFrames = 0;
		// "Raise:<Event>" and "Wait:<seconds>" on a camera: what has to happen before the picture. "Late:<Event>" comes just before it.
		TestLate = NAME_None;
		TestWait = 0.0f;
		bTestShot = false;
		for (const FName& Tag : Camera->Tags)
		{
			FString Kind, Value;
			if (Tag.ToString().Split(TEXT(":"), &Kind, &Value))
			{
				if (Kind == TEXT("Raise"))
				{
					RaiseEvent(FName(*Value));
				}
				else if (Kind == TEXT("Late"))
				{
					TestLate = FName(*Value);
				}
				else if (Kind == TEXT("Wait"))
				{
					TestWait = FCString::Atof(*Value);
				}
			}
		}
	}
	if (Atmosphere && FParse::Param(FCommandLine::Get(), TEXT("NFMissionNight")) && !Atmosphere->IsNightVisionOn())
	{
		Atmosphere->SetNightVision(true);
	}
	++TestFrames;
	TestTimer += FApp::GetDeltaTime();
	if (TestFrames == 35 && !TestLate.IsNone())
	{
		RaiseEvent(TestLate);
		TestLate = NAME_None;
	}
	if (!bTestShot && TestFrames >= 45 && TestTimer >= TestWait)
	{
		FString Name = Camera->GetName();
		for (const FName& Tag : Camera->Tags)
		{
			if (Tag.ToString().StartsWith(TEXT("Shot")))
			{
				Name = Tag.ToString();
			}
		}
		UE_LOG(LogTemp, Log, TEXT("[MissionTour] %s: %.1f fps at %s"), *Name, TestFrames / FMath::Max(0.001f, TestTimer), *Camera->GetActorLocation().ToCompactString());
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), Name + TEXT(".png")), false, false);
		bTestShot = true;
		TestFrames = 45;
	}
	else if (bTestShot && TestFrames > 50)
	{
		++TestStep;
		TestFrames = 0;
	}
}

void AFPSMissionGameMode::TickAutoPlay(float DeltaSeconds)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	AFPSCharacter* Player = GetPlayer();
	TestTimer += DeltaSeconds;
	ShotTimer -= DeltaSeconds;
	if (View.bWon)
	{
		if (View.WonAge > 6.0f)
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("NFMissionToMenu")))
			{
				FPSMissionTravel::OpenMenu(this);  // what Backspace does on the win screen
			}
			UE_LOG(LogTemp, Log, TEXT("[MissionPlay] done: won in %.0fs game time, %d kills, %d deaths"), View.ElapsedSeconds, View.Kills, View.Deaths);
			FGenericPlatformMisc::RequestExit(false);
			bAutoPlay = false;
		}
		else if (View.WonAge > 3.0f && TestStep < 1000)
		{
			TestStep = 1000;
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), TEXT("Play_Won.png")), true, false);
		}
		return;
	}
	if (TestTimer > 900.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MissionPlay] done: gave up after 900s in zone %d at route point %d"), CurrentZone, RouteIndex);
		FGenericPlatformMisc::RequestExit(false);
		bAutoPlay = false;
		return;
	}
	if (!PC || !Player || Player->IsDead() || !Route || Route->Points.Num() == 0 || !PC->PlayerCameraManager)
	{
		return;
	}

	// -NFMissionDie: die once in the first alley and once in the hold-out, to test the checkpoints.
	if (TestDeaths < 2 && CurrentZone >= (TestDeaths == 0 ? 2 : 5) && View.AreaAge > 5.0f && FParse::Param(FCommandLine::Get(), TEXT("NFMissionDie")))
	{
		++TestDeaths;
		Player->GetHealthComponent()->ApplyDamage(5000.0f, Guards.Num() > 0 ? Guards[0] : nullptr, FHitResult());
		return;
	}

	// Pictures with the HUD, every few seconds.
	if (TestTimer > 4.0f * (TestStep + 1) && TestStep < 60)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), FString::Printf(TEXT("Play_%02d.png"), TestStep)), true, false);
		UE_LOG(LogTemp, Log, TEXT("[MissionPlay] %.0fs zone %d route %d/%d at %s, health %.0f+%.0f, guards %d, %.1f fps (game %.0f, render %.0f, gpu %.0f ms)"), TestTimer, CurrentZone, RouteIndex,
			Route->Points.Num(), *Player->GetActorLocation().ToCompactString(), Player->GetHealthComponent()->GetCurrentHealth(),
			Player->GetHealthComponent()->GetCurrentShield(), Guards.Num(), 1.0f / FMath::Max(0.001f, (float)FApp::GetDeltaTime()),
				FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
		FString Sounds;
		for (TActorIterator<AFPSMissionSound> It(GetWorld()); It; ++It)
		{
			Sounds += It->GetLoudness() > 0.0f ? FString::Printf(TEXT("  %s %.2f"), *It->GetActorNameOrLabel(), It->GetLoudness()) : FString();
		}
		const AFPSMissionRoom* Room = AFPSMissionRoom::At(GetWorld(), PC->PlayerCameraManager->GetCameraLocation());
		const AFPSMissionSteam* Steam = AFPSMissionSteam::At(GetWorld(), Player->GetActorLocation());
		const FVector Feet = Player->GetActorLocation() - FVector(0.0f, 0.0f, 88.0f);
		UE_LOG(LogTemp, Log, TEXT("[MissionPlay]    in %s, steam %.2f, water %.0f cm (speed x%.2f), view rolled %.1f deg%s"), Room ? *Room->GetActorNameOrLabel() : TEXT("the open"),
			Steam ? Steam->GetDensity() : 0.0f, AFPSMissionWater::DepthAt(GetWorld(), Feet), AFPSMissionWater::WadeSpeed(GetWorld(), Feet),
			PC->PlayerCameraManager->GetCameraRotation().Roll, *Sounds);
		++TestStep;
		// One picture with night vision on, in the jungle.
		static const bool bNight = FParse::Param(FCommandLine::Get(), TEXT("NFMissionNight"));  // or all the way
		if (Atmosphere && bNight)
		{
			Atmosphere->SetNightVision(true);
		}
		else if (Atmosphere && (TestStep == 2 || TestStep == 3))
		{
			Atmosphere->SetNightVision(TestStep == 2);
		}
	}

	const FVector Here = Player->GetActorLocation();
	const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();

	// Fight whoever is in view.
	AFPSCharacter* Target = nullptr;
	float BestDistance = 4500.0f;
	for (AFPSCharacter* Guard : Guards)
	{
		const float Distance = Guard && !Guard->IsDead() ? FVector::Dist(Guard->GetActorLocation(), Here) : BestDistance;
		if (Distance < BestDistance)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MissionPlay), false, Player);
			Params.AddIgnoredActor(Player->GetCurrentWeapon());
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Guard->GetActorLocation() + FVector(0.0f, 0.0f, 25.0f), ECC_Visibility, Params) || Hit.GetActor() == Guard)
			{
				BestDistance = Distance;
				Target = Guard;
			}
		}
	}
	// -NFMissionNades: a flashbang, eyes away until it goes off, then a frag.
	static const bool bNades = FParse::Param(FCommandLine::Get(), TEXT("NFMissionNades"));
	if (bNades)
	{
		UFPSEquipmentComponent* Equipment = Player->GetEquipmentComponent();
		const float Before = TestNadeTimer;
		TestNadeTimer -= DeltaSeconds;
		auto Passes = [&](float Moment) { return Before > Moment && TestNadeTimer <= Moment; };
		if (Target && TestNadeTimer <= 0.0f && BestDistance > 600.0f && BestDistance < 1700.0f && Equipment->GetLethalCount() + Equipment->GetTacticalCount() > 0)
		{
			TestNadeTimer = 6.0f;
			bTestFlash = Equipment->GetTacticalCount() > 0 && (!bTestFlash || Equipment->GetLethalCount() == 0);
			TestNadeYaw = (Target->GetActorLocation() - Eye).Rotation().Yaw;
			PC->SetControlRotation((Target->GetActorLocation() + FVector(0.0f, 0.0f, 25.0f) - Eye).Rotation());
			bTestFlash ? Equipment->ThrowTactical() : Equipment->StartCookingLethal();
			UE_LOG(LogTemp, Log, TEXT("[MissionPlay] throws a %s at %s, %.0f m"), bTestFlash ? TEXT("flashbang") : TEXT("frag"), *Target->GetBotCallsign(), BestDistance * 0.01f);
			return;
		}
		if (TestNadeTimer > 3.2f)
		{
			Player->StopFire();
			if (bTestFlash && TestNadeTimer < 5.5f && TestNadeTimer > 4.1f)
			{
				PC->SetControlRotation(FRotator(-10.0f, TestNadeYaw + 160.0f, 0.0f));
			}
			else
			{
				PC->SetControlRotation(FRotator(0.0f, TestNadeYaw, 0.0f));
			}
			if (!bTestFlash && Passes(4.0f))
			{
				Equipment->ReleaseAndThrowLethal();  // 2 s cooked
			}
			if (Passes(4.7f) || Passes(3.6f))
			{
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), FString::Printf(TEXT("Nade_%02d.png"), TestNadeShots++)), true, false);
			}
			return;
		}
		if (!bTestFlash && (Passes(1.75f) || Passes(1.3f)))
		{
			FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), FString::Printf(TEXT("Nade_%02d.png"), TestNadeShots++)), true, false);
		}
	}
	if (Target)
	{
		PC->SetControlRotation((Target->GetActorLocation() + FVector(0.0f, 0.0f, 25.0f) - Eye).Rotation());
		Player->StartADS();
		if (ShotTimer <= -0.45f)
		{
			ShotTimer = 0.25f;
			Player->StartFire();
			if (++TestBursts % 4 == 1 && TestBursts < 60)
			{
				FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), FString::Printf(TEXT("Fire_%02d.png"), TestBursts)), true, false);
			}
		}
		else if (ShotTimer <= 0.0f)
		{
			Player->StopFire();
		}
		if (AFPSWeaponBase* Weapon = Player->GetCurrentWeapon(); Weapon && Weapon->GetCurrentAmmo() == 0 && !Weapon->IsReloading())
		{
			Player->Reload();
		}
		StuckTimer = 0.0f;
		return;
	}
	Player->StopFire();
	Player->StopADS();

	// Wait at a goal; otherwise walk the route, but never past the zone a goal holds us in.
	const AFPSMissionZone* Zone = FindZone(CurrentZone);
	FVector Goal;
	if (!bGoalDone && Zone && FVector::Dist2D(Here, Zone->GoalPoint) < 900.0f)
	{
		Goal = Zone->GoalPoint;
		if (FVector::Dist2D(Here, Goal) < 170.0f)
		{
			return;
		}
	}
	else
	{
		// Pick up the route again at the nearest point ahead (after a respawn).
		while (RouteIndex < Route->Points.Num() - 1 && FVector::Dist2D(Here, Route->Points[RouteIndex]) < 110.0f)
		{
			++RouteIndex;
		}
		if (FVector::Dist2D(Here, Route->Points[RouteIndex]) > 4000.0f)
		{
			for (int32 Index = 0; Index < Route->Points.Num(); ++Index)
			{
				if (FVector::Dist2D(Here, Route->Points[Index]) < FVector::Dist2D(Here, Route->Points[RouteIndex]))
				{
					RouteIndex = Index;
				}
			}
		}
		Goal = Route->Points[RouteIndex];
	}

	const FVector Direction = (Goal - Here).GetSafeNormal2D();
	if (AFPSMissionDoor* Door = AFPSMissionDoor::FindUsable(GetWorld(), Here, Direction); Door && !Door->IsOpen())
	{
		Door->Use();
	}
	PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), FRotator(-6.0f, Direction.Rotation().Yaw, 0.0f), DeltaSeconds, 5.0f));
	Player->AddMovementInput(Direction, 1.0f);

	StuckTimer += DeltaSeconds;
	if (FVector::Dist2D(Here, LastPosition) > 60.0f)
	{
		LastPosition = Here;
		StuckTimer = 0.0f;
	}
	if (StuckTimer > 6.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("[MissionPlay] STUCK at %s on the way to route point %d %s, skipping ahead"), *Here.ToCompactString(), RouteIndex, *Goal.ToCompactString());
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(MissionShotDir(), FString::Printf(TEXT("Stuck_%02d.png"), RouteIndex)), true, false);
		Player->TeleportTo(Goal + FVector(0.0f, 0.0f, 120.0f), Player->GetActorRotation());
		StuckTimer = 0.0f;
	}
}
