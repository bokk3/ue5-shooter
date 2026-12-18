#include "Mission/FPSMissionGameMode.h"
#include "Mission/FPSCampaignSave.h"
#include "Mission/FPSCompanion.h"
#include "Mission/FPSGuardBrainComponent.h"
#include "Mission/FPSGuardLampComponent.h"
#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionHelicopter.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Mission/FPSSniperLaserComponent.h"
#include "Mission/FPSMissionGameState.h"
#include "Mission/FPSMissionList.h"
#include "Mission/FPSMissionPlayerComponent.h"
#include "Mission/FPSMissionTravel.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSWearableComponent.h"
#include "Combat/FPSEquipmentComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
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
#include "UnrealClient.h"
#include "Weapons/FPSWeaponBase.h"

namespace
{
	constexpr float GuardDamage = 15.0f;     // per round; the operator takes 200 (health + plates)
	constexpr float RusherDamage = 55.0f;    // a shell, up close
	constexpr float SniperDamage = 90.0f;    // two in a row and you are nearly down
	constexpr float HeavyShield = 320.0f;
	constexpr float HeavyHead = 0.45f;
	constexpr float GuardShield = 30.0f;     // thin vests: a body burst or one headshot and a half
	constexpr float BodyHearing = 900.0f;
	constexpr float CorpseSeconds = 25.0f;
	constexpr int32 MaxBodies = 6;
	constexpr int32 LootAmmo = 30;
	constexpr int32 MaxGrenades = FFPSLoadout::MaxThrowables;  // of each kind; a checkpoint gives one of each back, a body sometimes one
	constexpr float LootGrenadeChance = 0.3f;
	constexpr float LootRange = 170.0f;
	constexpr float OverYourHead = 175.0f;   // water above your feet
	constexpr float DrownDamage = 15.0f;     // every half second
}

AFPSMissionGameMode::AFPSMissionGameMode()
{
	RespawnDelaySeconds = 3.5f;
	GameStateClass = AFPSMissionGameState::StaticClass();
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
	GetFacts()->Start();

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
	const bool bContinued = UGameplayStatics::HasOption(OptionsString, FPSMissionTravel::ContinueOption) && ContinueFromSave();
	if (!bContinued)
	{
		EnterZone(FMath::Clamp(StartZone, 0, FMath::Max(0, Zones.Num() - 1)));
	}
	if (StartZone > 0 || bContinued)
	{
		for (AFPSCharacter* Player : GetLivingPlayers())
		{
			if (const AActor* Start = ChoosePlayerStart(Player->GetController()))
			{
				Player->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
				Player->GetController()->SetControlRotation(Start->GetActorRotation());
			}
			if (UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld()))
			{
				Other->BringTo(Player);
			}
		}
	}
}

AFPSMissionGameState* AFPSMissionGameMode::GetFacts() const
{
	return GetGameState<AFPSMissionGameState>();
}

TArray<AFPSCharacter*> AFPSMissionGameMode::GetLivingPlayers() const
{
	TArray<AFPSCharacter*> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AFPSCharacter* Player = It->IsValid() ? Cast<AFPSCharacter>((*It)->GetPawn()) : nullptr;
		if (Player && !Player->IsDead())
		{
			Players.Add(Player);
		}
	}
	return Players;
}

AFPSCharacter* AFPSMissionGameMode::GetTestPlayer() const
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

	AFPSCharacter* Player = Cast<APlayerController>(NewPlayer) ? Cast<AFPSCharacter>(NewPlayer->GetPawn()) : nullptr;
	if (!Player)
	{
		return;
	}
	Player->SetOperatorCamo(1);  // woodland
	if (!Player->FindComponentByClass<UFPSMissionPlayerComponent>())
	{
		// The player's own keys, light, loadout and screen. Replicates, so the player's PC gets one too.
		UFPSMissionPlayerComponent* Own = NewObject<UFPSMissionPlayerComponent>(Player, TEXT("MissionPlayer"));
		Own->RegisterComponent();
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] player in at %s, zone %d, health %.0f, weapon %s"), *Player->GetActorLocation().ToCompactString(), CurrentZone,
		Player->GetHealthComponent()->GetCurrentHealth(), *GetNameSafe(Player->GetCurrentWeapon()));

	// Everybody was down: the guards calm down again. With someone still fighting they go on.
	const TArray<AFPSCharacter*> Living = GetLivingPlayers();
	if (Living.Num() == 0 || (Living.Num() == 1 && Living[0] == Player))
	{
		CalmGuards();
		if (UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld()))
		{
			Other->BringTo(Player);
		}
	}
}

void AFPSMissionGameMode::CalmGuards()
{
	for (AFPSCharacter* Guard : Guards)
	{
		if (UFPSGuardBrainComponent* Brain = Guard ? Guard->FindComponentByClass<UFPSGuardBrainComponent>() : nullptr)
		{
			Brain->ResetToPost();
		}
	}
}

void AFPSMissionGameMode::BackToCheckpoint(const FString& Why)
{
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s, back to checkpoint %d"), *Why, CurrentZone);
	GoalTimer = 0.0f;
	GetFacts()->SetGoalClock(0.0f, false);
	const TArray<AFPSCharacter*> Players = GetLivingPlayers();
	for (AFPSCharacter* Player : Players)
	{
		if (const AActor* Start = ChoosePlayerStart(Player->GetController()))
		{
			Player->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
			Player->GetController()->SetControlRotation(Start->GetActorRotation());
		}
		if (UFPSMissionPlayerComponent* Own = Player->FindComponentByClass<UFPSMissionPlayerComponent>())
		{
			Own->ShowToast(Why);
		}
	}
	CalmGuards();
	if (UFPSCompanionComponent* Other = Players.Num() > 0 ? UFPSCompanionComponent::Find(GetWorld()) : nullptr)
	{
		Other->BringTo(Players[0]);
	}
}

AFPSCharacter* AFPSMissionGameMode::SpawnCompanion(const AFPSMissionCompanion& Place)
{
	UClass* PersonClass = BotPawnClass ? *BotPawnClass : AFPSCharacter::StaticClass();
	const FTransform Transform(FRotator(0.0f, Place.GetActorRotation().Yaw, 0.0f), Place.GetActorLocation());
	AFPSCharacter* Person = GetWorld()->SpawnActorDeferred<AFPSCharacter>(PersonClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Person)
	{
		return nullptr;
	}
	if (Person->HealthComponent)
	{
		Person->HealthComponent->MaxHealth = 100000.0f;  // UFPSCompanionComponent counts what he can take
		Person->HealthComponent->MaxShield = 0.0f;
	}
	if (Person->WearableComponent)
	{
		Person->WearableComponent->DefaultWearables.Reset();
		for (const FString& Name : Place.Outfit)
		{
			if (UFPSWearableDefinition* Item = UFPSWearableComponent::FindDefinition(Name))
			{
				Person->WearableComponent->DefaultWearables.Add(Item);
			}
		}
	}
	Person->FinishSpawning(Transform);
	Person->SpawnDefaultController();
	Person->InitializeAsTacticalBot(0, Place.CompanionName, EFPSPlayerTeam::Alpha);
	Person->SetExternalBotBrain(true);
	Person->WearOutfit(EFPSOperatorOutfit::Civilian);
	Person->SetBotAimRotation(Transform.Rotator());
	if (Person->InventoryComponent)
	{
		Person->InventoryComponent->Disarm();
	}
	UFPSCompanionComponent* Brain = NewObject<UFPSCompanionComponent>(Person, TEXT("Companion"));
	Brain->RegisterComponent();
	Brain->Setup(Place);
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s is at %s"), *Place.CompanionName, *Person->GetActorLocation().ToCompactString());
	return Person;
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
		if (Spawn && Spawn->SpawnEvent == Event && (Spawn->IfEvent.IsNone() || GetFacts()->HasHappened(Spawn->IfEvent))
			&& (Spawn->UnlessEvent.IsNone() || !GetFacts()->HasHappened(Spawn->UnlessEvent)))
		{
			FPendingSpawn& Pending = PendingSpawns.AddDefaulted_GetRef();
			Pending.Spawn = Spawn;
			Pending.Delay = Spawn->SpawnDelay;
			++Spawns;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] event %s: %d guards on the way"), *Event.ToString(), Spawns);
	GetFacts()->RaiseEvent(Event);  // the rest happens on every PC
}

bool AFPSMissionGameMode::ContinueFromSave()
{
	const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld());
	const FFPSMissionCheckpoint* Saved = Mission ? UFPSCampaignSave::Get().FindCheckpoint(Mission->Id) : nullptr;
	if (!Saved || !FindZone(Saved->Zone))
	{
		return false;
	}
	const FFPSMissionCheckpoint From = *Saved;  // EnterZone writes the save again
	AFPSMissionGameState* Facts = GetFacts();
	Facts->Start(From.Seconds, From.Kills, From.Deaths);
	for (const FName Event : From.Events)
	{
		Facts->RaiseEvent(Event, 3600.0f);  // long ago, and without its guards: those were dealt with
	}
	CurrentZone = From.Zone - 1;
	UE_LOG(LogTemp, Log, TEXT("[Mission] goes on at zone %d after %.0fs"), From.Zone, From.Seconds);
	EnterZone(From.Zone);
	return true;
}

void AFPSMissionGameMode::SaveCheckpoint(const AFPSMissionZone& Zone) const
{
	const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld());
	if (!Mission || bTour || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const AFPSMissionGameState* Facts = GetFacts();
	FFPSMissionCheckpoint Checkpoint;
	Checkpoint.Mission = Mission->Id;
	Checkpoint.Zone = Zone.Index;
	Checkpoint.AreaName = Zone.AreaName;
	Checkpoint.Seconds = Facts->GetElapsed();
	Checkpoint.Kills = Facts->GetKills();
	Checkpoint.Deaths = Facts->GetDeaths();
	Checkpoint.Events = Facts->GetEventNames();
	UFPSCampaignSave::Get().SaveCheckpoint(Checkpoint);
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
	FoundBefore = -1;
	GetFacts()->EnterZone(NewZone);
	if (NewZone > 0)
	{
		for (AFPSCharacter* Player : GetLivingPlayers())
		{
			Player->GetEquipmentComponent()->ResupplyEquipment(1, 1);
		}
		SaveCheckpoint(*Zone);  // before this zone's own event, which comes again with it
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
		if (Spawn->bHeavy)
		{
			Guard->HealthComponent->MaxShield = HeavyShield;
			Guard->HealthComponent->ShieldRegenRate = 0.0f;
			Guard->HealthComponent->HeadshotScale = HeavyHead;
		}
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
	if (Spawn->bLamp)
	{
		UFPSGuardLampComponent* Lamp = NewObject<UFPSGuardLampComponent>(Guard, TEXT("GuardLamp_Component"));
		Lamp->RegisterComponent();
	}
	if (Spawn->bSniper)
	{
		UFPSSniperLaserComponent* Laser = NewObject<UFPSSniperLaserComponent>(Guard, TEXT("SniperLaser"));
		Laser->RegisterComponent();
	}
	if (Guard->InventoryComponent)
	{
		if (Spawn->bRusher || Spawn->bSniper || Spawn->bHeavy)
		{
			FFPSLoadout Own;
			Own.Items = { FName(Spawn->bSniper ? TEXT("W03_Falcon50") : Spawn->bHeavy ? TEXT("W02_VK74") : TEXT("W04_Breacher12")), NAME_None, NAME_None, NAME_None, NAME_None, NAME_None };
			Guard->InventoryComponent->UseLoadout(Own);
		}
		for (AFPSWeaponBase* Weapon : { Guard->InventoryComponent->GetPrimaryWeapon(), Guard->InventoryComponent->GetSecondaryWeapon(), Guard->InventoryComponent->GetSidearmWeapon() })
		{
			if (Weapon)
			{
				Weapon->BaseDamage = Spawn->bSniper ? SniperDamage : Spawn->bRusher ? RusherDamage : GuardDamage;
				Weapon->bIsSuppressed = false;
				if (Spawn->bSniper)
				{
					Weapon->BotSpread = 0.12f;
				}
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
	AFPSMissionGameState* Facts = GetFacts();
	Facts->AddKill();
	FCorpse& Corpse = Corpses.AddDefaulted_GetRef();
	Corpse.Body = DeadBot;
	const UFPSGuardBrainComponent* DeadBrain = DeadBot->FindComponentByClass<UFPSGuardBrainComponent>();
	Corpse.bSniper = DeadBrain && DeadBrain->IsSniper();
	const AFPSCharacter* Player = Cast<AFPSCharacter>(KillerActor);
	const FString Weapon = Player && Player->GetCurrentWeapon() ? Player->GetCurrentWeapon()->GetWeaponName().ToUpper() : FString();
	OnKillfeedEvent.Broadcast(TEXT("YOU"), DeadBot->GetBotCallsign(), DeadBot->WasHitByBlast() ? FString(TEXT("M67 FRAG")) : Weapon, false);
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s down (%d kills, %d guards left)"), *DeadBot->GetBotCallsign(), Facts->GetKills(), Guards.Num());
}

void AFPSMissionGameMode::NotifyPlayerKilled(AController* Killer, AController* Victim, const FString& WeaponName, bool bIsHeadshot)
{
	AFPSMissionGameState* Facts = GetFacts();
	Facts->AddDeath();
	if (GetLivingPlayers().Num() == 0)
	{
		GoalTimer = 0.0f;
		Facts->SetGoalClock(0.0f, false);
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] player died (%d), back to checkpoint %d"), Facts->GetDeaths(), CurrentZone);
	Super::NotifyPlayerKilled(Killer, Victim, WeaponName, bIsHeadshot);
}

void AFPSMissionGameMode::Win()
{
	AFPSMissionGameState* Facts = GetFacts();
	Facts->Win();
	UE_LOG(LogTemp, Log, TEXT("[Mission] MISSION COMPLETE in %.0fs, %d kills, %d deaths"), Facts->GetElapsed(), Facts->GetKills(), Facts->GetDeaths());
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
}

void AFPSMissionGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateGuards(DeltaSeconds);
	if (!GetFacts()->HasWon())
	{
		UpdatePlayers(DeltaSeconds);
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
	const float FromAbove = AFPSMissionHelicopter::GetDetection(GetWorld());
	GetFacts()->SetAlarm(FMath::Max(Detection, FromAbove), bFight || FromAbove >= 1.0f);

	const TArray<AFPSCharacter*> Players = GetLivingPlayers();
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
		for (AFPSCharacter* Player : Players)
		{
			if (Corpse.bLooted || FVector::Dist(BodyLocation, Player->GetActorLocation()) > LootRange)
			{
				continue;
			}
			if (Corpse.bSniper && Player->InventoryComponent && !GetFacts()->HasHappened(AFPSMissionGameState::SniperRifleEvent))
			{
				Corpse.bLooted = true;
				RaiseEvent(AFPSMissionGameState::SniperRifleEvent);
				Player->InventoryComponent->UseLoadout(GetFacts()->GetLoadout());
				if (UFPSMissionPlayerComponent* Own = Player->FindComponentByClass<UFPSMissionPlayerComponent>())
				{
					Own->ShowToast(TEXT("YOU TOOK HIS FALCON-50"));
				}
				continue;
			}
			const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld());
			if (Mission && Mission->FirstFind && Player->InventoryComponent && !Player->InventoryComponent->GetPrimaryWeapon())
			{
				// You started with a pistol: this is your rifle from now on, also after a checkpoint.
				Corpse.bLooted = true;
				if (!GetFacts()->HasHappened(AFPSMissionGameState::ArmedEvent))
				{
					RaiseEvent(AFPSMissionGameState::ArmedEvent);
				}
				Player->InventoryComponent->UseLoadout(GetFacts()->GetLoadout());
				if (UFPSMissionPlayerComponent* Own = Player->FindComponentByClass<UFPSMissionPlayerComponent>())
				{
					Own->ShowToast(TEXT("YOU TOOK HIS RIFLE  //  IT IS LOUD"));
				}
				continue;
			}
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
				if (UFPSMissionPlayerComponent* Own = Player->FindComponentByClass<UFPSMissionPlayerComponent>())
				{
					Own->ShowToast(Found);
				}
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

void AFPSMissionGameMode::UpdatePlayers(float DeltaSeconds)
{
	const double Time = GetWorld()->GetTimeSeconds();
	const bool bHalfSecond = FMath::FloorToInt(Time * 2.0) != FMath::FloorToInt((Time - DeltaSeconds) * 2.0);
	for (AFPSCharacter* Player : GetLivingPlayers())
	{
		const FVector Feet = Player->GetActorLocation() - FVector(0.0f, 0.0f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (bHalfSecond && AFPSMissionWater::DepthAt(GetWorld(), Feet) > OverYourHead)
		{
			Player->GetHealthComponent()->ApplyDamage(DrownDamage, nullptr, FHitResult());
			if (Player->IsDead())
			{
				continue;
			}
		}
		// A fall out of the level ends at the checkpoint instead of nowhere.
		if (Player->GetActorLocation().Z < -900.0f)
		{
			if (const AActor* Start = ChoosePlayerStart(Player->GetController()))
			{
				Player->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
			}
		}
		if (!bGoalDone)
		{
			continue;
		}
		// The first one to arrive starts the next leg, for everybody.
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
	if (!Zone || bGoalDone)
	{
		return;
	}
	AFPSMissionGameState* Facts = GetFacts();
	bool bWorking = false;
	bool bCollected = false;
	if (Zone->Goal == EFPSMissionGoal::Collect)
	{
		int32 Found = 0;
		const int32 Total = AFPSMissionFind::Count(GetWorld(), Zone->Index, Found);
		bCollected = Found == Total;
		if (FoundBefore >= 0 && Found > FoundBefore)
		{
			for (TActorIterator<AFPSMissionFind> It(GetWorld()); It; ++It)
			{
				if (It->Zone != Zone->Index || !It->IsTarget() || !It->IsFound() || AnnouncedTargets.Contains(*It))
				{
					continue;
				}
				AnnouncedTargets.Add(*It);
				for (const AFPSCharacter* Player : GetLivingPlayers())
				{
					if (UFPSMissionPlayerComponent* Own = Player->FindComponentByClass<UFPSMissionPlayerComponent>())
					{
						Own->ShowToast(FString::Printf(TEXT("%s  //  %d/%d"), *It->Label, Found, Total));
					}
				}
			}
			if (!bCollected)
			{
				SaveCheckpoint(*Zone);
			}
		}
		FoundBefore = Found;
	}
	for (const AFPSCharacter* Player : GetLivingPlayers())
	{
		if (Zone->Goal == EFPSMissionGoal::HoldOut)
		{
			bWorking |= Zone->Contains(Player->GetActorLocation(), 1.25f);
		}
		else if (Facts->IsGoalInReach(Player))
		{
			UFPSMissionPlayerComponent* Own = Player->FindComponentByClass<UFPSMissionPlayerComponent>();
			bWorking |= Own && Own->IsUsing();
		}
	}
	if (bWorking)
	{
		GoalTimer += DeltaSeconds;
	}
	else if (Zone->Goal == EFPSMissionGoal::Interact)
	{
		GoalTimer = 0.0f;  // let go: start again. A hold-out only waits.
	}
	if (Zone->Goal == EFPSMissionGoal::Collect ? !bCollected : GoalTimer < Zone->GoalSeconds)
	{
		Facts->SetGoalClock(GoalTimer, bWorking);
		return;
	}
	bGoalDone = true;
	Facts->FinishGoal();
	UE_LOG(LogTemp, Log, TEXT("[Mission] goal of zone %d done"), Zone->Index);
	RaiseEvent(Zone->DoneEvent);
	if (!FindZone(Zone->Index + 1))
	{
		Win();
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
	AFPSCharacter* Player = GetTestPlayer();
	const FFPSMissionView View = GetFacts()->GetView(PC);
	if (UFPSMissionPlayerComponent* Own = Player ? Player->FindComponentByClass<UFPSMissionPlayerComponent>() : nullptr)
	{
		AFPSMissionFind* Find = Player->IsDead() ? nullptr : AFPSMissionFind::FindUsable(GetWorld(), Player->GetActorLocation(), FVector::ZeroVector);
		const bool bTarget = Find && Find->IsTarget();
		const UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld());
		Own->bAutoUse = GetFacts()->IsGoalInReach(Player) || bTarget || (Other && Other->CanBeHelpedBy(Player));
		if (Find && !bTarget)
		{
			Own->Take(*Find);
		}
	}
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
		if (BestDistance > 500.0f && GetFacts()->AllowsDecoy() && !Player->IsFermiDecoyActive() && Player->GetFermiDecoyCooldownRemaining() <= 0.0f)
		{
			Player->TriggerFermiEchoOrQuantumSwap();
			UE_LOG(LogTemp, Log, TEXT("[MissionPlay] sends the decoy at %s, %.0f m"), *Target->GetBotCallsign(), BestDistance * 0.01f);
		}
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
	bool bGoalInSight = !bGoalDone && Zone && Zone->Goal != EFPSMissionGoal::Collect && FVector::Dist2D(Here, Zone->GoalPoint) < 900.0f;
	if (bGoalInSight)
	{
		// Not straight at a wall when it is inside a house: follow the route around to the door first.
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MissionPlayGoal), false, Player);
		bGoalInSight = !GetWorld()->LineTraceSingleByChannel(Hit, Here, Zone->GoalPoint, ECC_Visibility, Params) || FVector::Dist(Hit.ImpactPoint, Zone->GoalPoint) < 200.0f
			|| Zone->Goal == EFPSMissionGoal::HoldOut;
	}
	if (const UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld()); Other && Other->IsDown())
	{
		Goal = Other->GetPerson()->GetActorLocation();
		if (FVector::Dist(Here, Goal) < 120.0f)
		{
			StuckTimer = 0.0f;
			return;  // getting him up
		}
	}
	else if (bGoalInSight)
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
		// A part that we still need and can see comes first.
		float Nearest = !bGoalDone && Zone && Zone->Goal == EFPSMissionGoal::Collect ? 700.0f : 0.0f;
		for (TActorIterator<AFPSMissionFind> It(GetWorld()); It && Nearest > 0.0f; ++It)
		{
			if (It->Zone == Zone->Index && It->IsStaying())
			{
				Goal = It->GetActorLocation();
				if (FVector::Dist2D(Here, Goal) < 200.0f)
				{
					StuckTimer = 0.0f;
					return;  // wait here until it is done
				}
				break;
			}
			const float Distance = FVector::Dist(It->GetMiddle(), Here);
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MissionPlayFind), false, Player);
			Params.AddIgnoredActor(*It);
			if (It->Zone == Zone->Index && !It->IsFound() && Distance < Nearest && !GetWorld()->LineTraceTestByChannel(Here, It->GetMiddle(), ECC_Visibility, Params))
			{
				Nearest = Distance;
				Goal = It->GetMiddle();
				if (It->IsTarget() && Distance < 190.0f)
				{
					StuckTimer = 0.0f;
					return;  // hands on it
				}
			}
		}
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
		if (!Player->TeleportTo(Goal + FVector(0.0f, 0.0f, 120.0f), Player->GetActorRotation()) && Route && RouteIndex < Route->Points.Num() - 1)
		{
			++RouteIndex;  // something stands on that point: go for the next one
		}
		StuckTimer = 0.0f;
	}
}
