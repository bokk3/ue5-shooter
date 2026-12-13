#include "Multiplayer/FPSNetTestSubsystem.h"
#include "Multiplayer/FPSPlayerState.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSWearableComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformFileManager.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "UnrealClient.h"
#include "Weapons/FPSWeaponBase.h"

namespace
{
	// Reports, screenshots and exit, in game seconds after both players are in place. Game time (not wall time)
	// so the schedule stays in step with the game when frames take seconds, as they do with two instances here.
	struct FNetTestStep { float Time; const TCHAR* Report; const TCHAR* Shot; };
	const FNetTestStep NetTestSteps[] = {
		{ 0.5f,  TEXT("start"),                      TEXT("0_start") },
		{ 6.0f,  TEXT("after the host's 3 shots"),   TEXT("1_after_host_volley") },
		{ 10.0f, TEXT("after the client's 3 shots"), TEXT("2_after_client_volley") },
		{ 18.0f, TEXT("after the kill phase"),       TEXT("3_after_kill") },
		{ 22.0f, TEXT("final (after respawn)"),      TEXT("4_final") },
		{ 25.0f, nullptr,                            nullptr },  // exit (the host waits HostExitDelay longer)
	};
	// The client's clock starts a few seconds after the host's (replication, hitches); the host stays up this much
	// longer so the client can finish its reports before the connection closes.
	constexpr float HostExitDelay = 15.0f;

	// Shot times: the host's volley, the client's volley, then the host fires until the client is down.
	const float HostVolley[] = { 3.4f, 4.0f, 4.6f };
	const float ClientVolley[] = { 7.4f, 8.0f, 8.6f };
	constexpr float KillStart = 11.4f;
	constexpr float KillEnd = 17.0f;
	constexpr float KillInterval = 0.5f;
	constexpr float AimLead = 0.6f;  // start aiming this long before each shot, so the camera has turned

	constexpr float DuelHalfDistance = 700.0f;  // 14 m apart along the spawn line, between it and the 10 m target
	// Wall-clock waits: on this machine a map load alone can take five minutes, and the other process may still be
	// starting up. Counted from when this side's own character exists.
	constexpr double WaitForPlayersTimeout = 900.0;
	constexpr double WaitForOwnCharacterTimeout = 1800.0;
	// After the client has taken control of its character, give it time to finish its first-frame hitches.
	constexpr double ClientSettleSeconds = 20.0;
}

void UFPSNetTestSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	FString RoleArg;
	if (!FParse::Value(FCommandLine::Get(), TEXT("NFNetTest="), RoleArg))
	{
		return;
	}
	Role = RoleArg.Equals(TEXT("Host"), ESearchCase::IgnoreCase) ? ERole::Host
		: RoleArg.Equals(TEXT("Client"), ESearchCase::IgnoreCase) ? ERole::Client : ERole::None;
	if (Role == ERole::None)
	{
		UE_LOG(LogTemp, Warning, TEXT("[NetTest] unknown role '%s' (use -NFNetTest=Host or -NFNetTest=Client)"), *RoleArg);
		return;
	}

	ShotDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("NetTest"));
	FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*ShotDir);
	StartWallTime = FPlatformTime::Seconds();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UFPSNetTestSubsystem::Tick), 0.0f);
	UE_LOG(LogTemp, Log, TEXT("[NetTest] %s: waiting for both players (screenshots in %s)"), RoleName(), *ShotDir);
}

void UFPSNetTestSubsystem::Deinitialize()
{
	if (TickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle.Reset();
	}
	Super::Deinitialize();
}

UWorld* UFPSNetTestSubsystem::GetGameWorld() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetWorld() : nullptr;
}

AFPSCharacter* UFPSNetTestSubsystem::GetLocalCharacter() const
{
	UWorld* World = GetGameWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? Cast<AFPSCharacter>(PC->GetPawn()) : nullptr;
}

AFPSCharacter* UFPSNetTestSubsystem::GetRemoteCharacter() const
{
	UWorld* World = GetGameWorld();
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AFPSCharacter> It(World); It; ++It)
	{
		// The other human player: not ours, not a bot, and (on the server) driven by a remote player controller.
		if (!It->IsLocallyControlled() && !It->IsTacticalBot() && !It->IsDead())
		{
			if (World->GetNetMode() != NM_ListenServer || Cast<APlayerController>(It->GetController()))
			{
				return *It;
			}
		}
	}
	return nullptr;
}

void UFPSNetTestSubsystem::Fail(const FString& Why)
{
	UWorld* World = GetGameWorld();
	UE_LOG(LogTemp, Error, TEXT("[NetTest] %s FAIL: %s (%.0f s after start, net mode %d)"), RoleName(), *Why,
		FPlatformTime::Seconds() - StartWallTime, World ? (int32)World->GetNetMode() : -1);
	Phase = EPhase::Done;
	FGenericPlatformMisc::RequestExit(false);
}

bool UFPSNetTestSubsystem::Tick(float DeltaTime)
{
	if (Phase == EPhase::Done)
	{
		return true;
	}
	UWorld* World = GetGameWorld();
	const double Now = FPlatformTime::Seconds();
	AFPSCharacter* Local = GetLocalCharacter();
	if (Local && OwnCharacterTime <= 0.0)
	{
		OwnCharacterTime = Now;
		UE_LOG(LogTemp, Log, TEXT("[NetTest] %s: own character %s is in (%.0f s after start, net mode %d)"), RoleName(), *Local->GetName(),
			Now - StartWallTime, World ? (int32)World->GetNetMode() : -1);
	}
	// A client that was connected and is now standalone has lost the host.
	if (Role == ERole::Client && OwnCharacterTime > 0.0 && World && World->GetNetMode() == NM_Standalone)
	{
		Fail(TEXT("lost the connection to the host"));
		return true;
	}

	if (Phase == EPhase::WaitForPlayers)
	{
		const bool bTimedOut = OwnCharacterTime > 0.0 ? Now - OwnCharacterTime > WaitForPlayersTimeout : Now - StartWallTime > WaitForOwnCharacterTimeout;
		if (bTimedOut)
		{
			Fail(TEXT("the other player never showed up"));
			return true;
		}
		AFPSCharacter* Remote = GetRemoteCharacter();
		if (!World || !Local || !Remote || World->GetNetMode() == NM_Standalone)
		{
			return true;
		}

		if (Role == ERole::Host)
		{
			// Wait until the client has taken control of its character, then give it time to settle.
			APlayerController* ClientPC = Cast<APlayerController>(Remote->GetController());
			if (!ClientPC || ClientPC->AcknowledgedPawn != Remote)
			{
				return true;
			}
			if (ClientReadyTime <= 0.0)
			{
				ClientReadyTime = Now;
				UE_LOG(LogTemp, Log, TEXT("[NetTest] Host: the client controls %s; starting in %.0f s"), *Remote->GetName(), ClientSettleSeconds);
			}
			if (Now - ClientReadyTime < ClientSettleSeconds)
			{
				return true;
			}

			// Both players stand on the spawn line facing each other, 14 m apart.
			const FVector Mid = Local->GetActorLocation();
			HostSpot = Mid - FVector(0.0f, DuelHalfDistance, 0.0f);
			ClientSpot = Mid + FVector(0.0f, DuelHalfDistance, 0.0f);
			const FRotator HostFacing = (ClientSpot - HostSpot).Rotation();
			const FRotator ClientFacing = (HostSpot - ClientSpot).Rotation();
			Local->TeleportTo(HostSpot, HostFacing);
			Remote->TeleportTo(ClientSpot, ClientFacing);
			if (APlayerController* HostPC = Cast<APlayerController>(Local->GetController()))
			{
				HostPC->SetControlRotation(HostFacing);
			}
			ClientPC->ClientSetRotation(ClientFacing);
			UE_LOG(LogTemp, Log, TEXT("[NetTest] Host: %s at %s, %s at %s; clock starts"), *Local->GetName(),
				*HostSpot.ToCompactString(), *Remote->GetName(), *ClientSpot.ToCompactString());

			for (const float T : HostVolley) { ShotTimes.Add(T); }
			for (float T = KillStart; T <= KillEnd; T += KillInterval) { ShotTimes.Add(T); }
		}
		else
		{
			// The client starts its clock once the host's teleport has reached it.
			const float Apart = FVector::Dist2D(Local->GetActorLocation(), Remote->GetActorLocation());
			if (FMath::Abs(Apart - 2.0f * DuelHalfDistance) > 150.0f)
			{
				return true;
			}
			UE_LOG(LogTemp, Log, TEXT("[NetTest] Client: both players in place (%.0f cm apart); clock starts"), Apart);
			for (const float T : ClientVolley) { ShotTimes.Add(T); }
		}
		UKismetSystemLibrary::ExecuteConsoleCommand(World, TEXT("DisableAllScreenMessages"));
		LogCollision(Remote);
		Phase = EPhase::Running;
		ClockStart = World->GetTimeSeconds();
		NextStep = 0;
		NextShot = 0;
		return true;
	}

	if (!World)
	{
		return true;
	}
	const double Elapsed = World->GetTimeSeconds() - ClockStart;

	// Aim every frame from shortly before each shot, then fire on time.
	if (NextShot < ShotTimes.Num())
	{
		const float ShotTime = ShotTimes[NextShot];
		if (Elapsed >= ShotTime - AimLead)
		{
			AimAtRemote();
		}
		if (Elapsed >= ShotTime)
		{
			++NextShot;
			const bool bKillPhase = ShotTime >= KillStart;
			if (GetRemoteCharacter())
			{
				FireOnce(*FString::Printf(TEXT("%s shot %d"), bKillPhase ? TEXT("kill phase") : TEXT("volley"), NextShot));
			}
		}
	}

	constexpr int32 NumSteps = UE_ARRAY_COUNT(NetTestSteps);
	while (NextStep < NumSteps && Elapsed >= NetTestSteps[NextStep].Time + ((!NetTestSteps[NextStep].Report && Role == ERole::Host) ? HostExitDelay : 0.0f))
	{
		const FNetTestStep& Step = NetTestSteps[NextStep++];
		if (!Step.Report)
		{
			UE_LOG(LogTemp, Log, TEXT("[NetTest] %s: done, exiting"), RoleName());
			Phase = EPhase::Done;
			FGenericPlatformMisc::RequestExit(false);
			return true;
		}
		Report(Step.Report);
		Screenshot(Step.Shot);
	}
	return true;
}

void UFPSNetTestSubsystem::AimAtRemote()
{
	AFPSCharacter* Local = GetLocalCharacter();
	AFPSCharacter* Remote = GetRemoteCharacter();
	APlayerController* PC = Local ? Cast<APlayerController>(Local->GetController()) : nullptr;
	if (!PC || !Remote || !PC->PlayerCameraManager)
	{
		return;
	}
	Local->StartADS();
	const FVector Chest = Remote->GetActorLocation() + FVector(0.0f, 0.0f, 30.0f);
	PC->SetControlRotation((Chest - PC->PlayerCameraManager->GetCameraLocation()).Rotation());
}

void UFPSNetTestSubsystem::FireOnce(const FString& Label)
{
	AFPSCharacter* Local = GetLocalCharacter();
	AFPSCharacter* Remote = GetRemoteCharacter();
	UWorld* World = GetGameWorld();
	APlayerController* PC = Local ? Cast<APlayerController>(Local->GetController()) : nullptr;
	if (!Local || !World || !PC || !PC->PlayerCameraManager)
	{
		return;
	}

	// The same trace the weapon makes (camera, visibility channel, ignoring the shooter), without spread, so the
	// log shows what the shot should hit.
	const FVector From = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Dir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	FCollisionQueryParams Params(TEXT("NetTestShot"), /*bTraceComplex=*/ false, Local);
	if (const AFPSWeaponBase* Weapon = Local->InventoryComponent ? Local->InventoryComponent->GetActiveWeapon() : nullptr)
	{
		Params.AddIgnoredActor(Weapon);
	}
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, From, From + Dir * 10000.0f, ECC_Visibility, Params);
	const float AimError = Remote ? FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir,
		(Remote->GetActorLocation() + FVector(0.0f, 0.0f, 30.0f) - From).GetSafeNormal()), -1.0f, 1.0f))) : -1.0f;
	const AFPSWeaponBase* Weapon = Local->InventoryComponent ? Local->InventoryComponent->GetActiveWeapon() : nullptr;
	UE_LOG(LogTemp, Log, TEXT("[NetTest] %s: %s | weapon %s ammo %d | aim error %.1f deg | trace %s"), RoleName(), *Label,
		*GetNameSafe(Weapon), Weapon ? Weapon->GetCurrentAmmo() : -1, AimError,
		bHit ? *FString::Printf(TEXT("hits %s / %s (bone %s, profile %s) at %.0f cm"), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()),
			*Hit.BoneName.ToString(), Hit.GetComponent() ? *Hit.GetComponent()->GetCollisionProfileName().ToString() : TEXT("-"), Hit.Distance)
			: TEXT("hits nothing"));

	Local->StartFire();
	Local->StopFire();  // StartFire fires the first shot at once; this stops an automatic weapon after it
}

void UFPSNetTestSubsystem::LogCollision(const AFPSCharacter* Character) const
{
	if (!Character)
	{
		return;
	}
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const USkeletalMeshComponent* Mesh = Character->GetMesh();
	UE_LOG(LogTemp, Log, TEXT("[NetTest] %s: collision of %s: capsule %s (visibility %d), mesh %s (enabled %d, visibility %d, physics asset %s, anim ticks %d)"),
		RoleName(), *Character->GetName(),
		Capsule ? *Capsule->GetCollisionProfileName().ToString() : TEXT("-"), Capsule ? (int32)Capsule->GetCollisionResponseToChannel(ECC_Visibility) : -1,
		Mesh ? *Mesh->GetCollisionProfileName().ToString() : TEXT("-"), Mesh ? (int32)Mesh->GetCollisionEnabled() : -1,
		Mesh ? (int32)Mesh->GetCollisionResponseToChannel(ECC_Visibility) : -1, Mesh ? *GetNameSafe(Mesh->GetPhysicsAsset()) : TEXT("-"),
		Mesh ? (int32)Mesh->VisibilityBasedAnimTickOption : -1);
}

void UFPSNetTestSubsystem::Screenshot(const FString& Step) const
{
	FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotDir, FString::Printf(TEXT("%s_%s.png"), RoleName(), *Step).ToLower()), false, false);
}

void UFPSNetTestSubsystem::Report(const TCHAR* When) const
{
	UWorld* World = GetGameWorld();
	if (!World)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[NetTest] %s report, %s (net mode %d):"), RoleName(), When, (int32)World->GetNetMode());
	for (TActorIterator<AFPSCharacter> It(World); It; ++It)
	{
		const UFPSHealthComponent* Health = It->FindComponentByClass<UFPSHealthComponent>();
		const AFPSPlayerState* PS = It->GetPlayerState<AFPSPlayerState>();
		const UFPSWearableComponent* Wearables = It->FindComponentByClass<UFPSWearableComponent>();
		UE_LOG(LogTemp, Log, TEXT("[NetTest] %s   %s%s at %s | health %.0f shield %.0f%s | %s team %d kills %d deaths %d | wearing %d"),
			RoleName(), *It->GetName(), It->IsLocallyControlled() ? TEXT(" (local)") : TEXT(""),
			*It->GetActorLocation().ToCompactString(),
			Health ? Health->GetCurrentHealth() : -1.0f, Health ? Health->GetCurrentShield() : -1.0f,
			It->IsDead() ? TEXT(" DEAD") : TEXT(""),
			PS ? *PS->GetPlayerName() : TEXT("no player state"), PS ? (int32)PS->GetPlayerTeam() : -1,
			PS ? PS->GetKills() : -1, PS ? PS->GetDeaths() : -1,
			Wearables ? Wearables->GetNumAttached() : -1);
	}
}
