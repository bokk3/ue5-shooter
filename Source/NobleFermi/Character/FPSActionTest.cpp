#include "Character/FPSActionTest.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSHealthComponent.h"
#include "Weapons/FPSWeaponBase.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformFileManager.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	// L_Range (Scripts/create_range_map.py): open floor away from the lanes, the 220 cm block of the climbing course to stand
	// beside, and the run-up to the 100 cm vault. The floor's top is at z = 0.
	const FVector OpenSpot(-1000.0f, -800.0f, 0.0f);   // 20 m of nothing ahead, between the lane and the course
	const FVector WallSpot(2700.0f, -1695.0f, 0.0f);   // the block is on the right, where the camera hangs
	const FVector VaultSpot(-380.0f, -1500.0f, 0.0f);
	const float VaultFrontX = -20.0f;

	const UInputAction* LoadAction(const TCHAR* Name)
	{
		const UInputAction* Action = LoadObject<UInputAction>(nullptr, *FString::Printf(TEXT("/Game/Input/%s.%s"), Name, Name));
		UE_CLOG(!Action, LogTemp, Warning, TEXT("[ActionTest] input action %s not found"), Name);
		return Action;
	}
}

AFPSActionTest::AFPSActionTest()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;
	// Before the operator moves (the default group): a view target set later in the frame only shows a frame later.
	SetActorEnableCollision(false);
}

void AFPSActionTest::BeginPlay()
{
	Super::BeginPlay();

	FString Label = TEXT("latest");
	FParse::Value(FCommandLine::Get(), TEXT("NFActionLabel="), Label);
	ShotDir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("ActionTest"), Label);
	FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*ShotDir);

	FString OnlyList;
	if (FParse::Value(FCommandLine::Get(), TEXT("NFActionOnly="), OnlyList))
	{
		TArray<FString> Names;
		OnlyList.ParseIntoArray(Names, TEXT("+"));
		Only.Append(Names);
	}

	MoveAction = LoadAction(TEXT("IA_Move"));
	SprintAction = LoadAction(TEXT("IA_Sprint"));
	CrouchAction = LoadAction(TEXT("IA_Crouch"));
	JumpAction = LoadAction(TEXT("IA_Jump"));

	SideCamera = GetWorld()->SpawnActor<ACameraActor>();
	if (SideCamera)
	{
		SideCamera->GetCameraComponent()->SetFieldOfView(60.0f);
		SideCamera->GetCameraComponent()->SetConstraintAspectRatio(false);
		SideCamera->Tags.Add(AFPSCharacter::AllowedViewTag);  // the operator otherwise takes the view straight back
	}

	BuildActions();
	Settle = -StartDelay;
	UE_LOG(LogTemp, Log, TEXT("[ActionTest] %d actions, starting in %.1fs, pictures in %s"), Actions.Num(), StartDelay, *ShotDir);
}

AFPSCharacter* AFPSActionTest::Player() const
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	return PC ? Cast<AFPSCharacter>(PC->GetPawn()) : nullptr;
}

void AFPSActionTest::BuildActions()
{
	auto Spawn = [this](AFPSCharacter&) { return SpawnSpot; };
	auto At = [](const FVector& Where) { return [Where](AFPSCharacter&) { return FTransform(FRotator::ZeroRotator, Where); }; };
	auto Forward = FVector(0.0f, 1.0f, 0.0f);  // IA_Move: Y is forward, X is right
	const TArray<float> Even = { 0.2f, 0.6f, 1.0f, 1.4f, 1.8f };

	auto Look = [](AFPSCharacter& Char, float Pitch)
	{
		if (AController* Controller = Char.GetController())
		{
			Controller->SetControlRotation(FRotator(Pitch, Controller->GetControlRotation().Yaw, 0.0f));
		}
	};

	auto Turn = [](AFPSCharacter& Char, float Yaw)
	{
		if (AController* Controller = Char.GetController())
		{
			Controller->SetControlRotation(FRotator(-4.0f, Yaw, 0.0f));
		}
	};

	// From where you stand, damage from a point at that angle (degrees, 0 = in front) and height.
	auto HitFrom = [this](AFPSCharacter& Char, float Damage, float Angle)
	{
		UFPSHealthComponent* Health = Char.GetHealthComponent();
		if (!Health)
		{
			return;
		}
		const FVector Chest = Char.GetMesh()->GetSocketLocation(TEXT("spine_04"));
		const FVector Direction = Char.GetActorForwardVector().RotateAngleAxis(Angle, FVector::UpVector);
		const FVector Shooter = Chest + Direction * 1500.0f;
		SetActorLocation(Shooter);
		FHitResult Hit;
		Hit.TraceStart = Shooter;
		Hit.TraceEnd = Chest;
		Hit.Location = Hit.ImpactPoint = Chest;
		Hit.Normal = Hit.ImpactNormal = Direction;
		Hit.BoneName = TEXT("spine_04");
		Hit.HitObjectHandle = FActorInstanceHandle(&Char);
		Hit.Component = Char.GetMesh();
		Health->ApplyDamage(Damage, this, Hit);
	};

	Actions = {
		// Camera framing (A1) while doing nothing, moving, sprinting, crouching, aiming and beside a wall.
		{ TEXT("idle"), Spawn, {}, nullptr, Even, 2.0f },
		{ TEXT("move"), At(OpenSpot), { { 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } } }, nullptr, Even, 2.0f },
		{ TEXT("sprint"), At(OpenSpot), { { 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); Hold(SprintAction, FInputActionValue(true)); } } },
			nullptr, Even, 2.0f },
		{ TEXT("crouch"), At(OpenSpot), {
			{ 0.0f, [this](AFPSCharacter&) { Press(CrouchAction); } },
			{ 1.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } } },
			nullptr, { 0.4f, 0.8f, 1.2f, 1.6f, 2.0f }, 2.2f },
		{ TEXT("aim"), Spawn, { { 0.0f, [](AFPSCharacter& C) { C.StartADS(); } } }, nullptr, { 0.1f, 0.3f, 0.6f, 1.0f, 1.5f }, 1.8f },
		{ TEXT("wall"), At(WallSpot), { { 1.0f, [](AFPSCharacter& C) { C.StartADS(); } } }, nullptr, { 0.2f, 0.6f, 1.2f, 1.5f, 1.8f }, 2.0f },
		{ TEXT("crouchaim"), At(OpenSpot), { { 0.0f, [this](AFPSCharacter&) { Press(CrouchAction); } }, { 0.7f, [](AFPSCharacter& C) { C.StartADS(); } } },
			nullptr, { 0.6f, 0.8f, 1.0f, 1.4f, 1.8f }, 2.0f },
		{ TEXT("look"), At(OpenSpot), {
			{ 0.0f, [Look](AFPSCharacter& C) { Look(C, -35.0f); } }, { 0.6f, [Look](AFPSCharacter& C) { Look(C, -65.0f); } },
			{ 1.1f, [Look](AFPSCharacter& C) { Look(C, 20.0f); } }, { 1.6f, [Look](AFPSCharacter& C) { Look(C, 45.0f); } } },
			nullptr, { 0.4f, 0.9f, 1.4f, 1.9f, 2.2f }, 2.4f },
		{ TEXT("room"), [this](AFPSCharacter&) { BuildCorridor(OpenSpot); return FTransform(FRotator::ZeroRotator, OpenSpot); }, {
			{ 0.6f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } },
			{ 1.3f, [this, Turn](AFPSCharacter& C) { Release(MoveAction); Turn(C, -20.0f); } },  // along the wall, but not quite
			{ 1.9f, [Turn](AFPSCharacter& C) { Turn(C, 35.0f); } },
			{ 2.4f, [Turn](AFPSCharacter& C) { Turn(C, 0.0f); C.StartADS(); } } },
			nullptr, { 0.3f, 1.2f, 1.8f, 2.3f, 2.9f }, 3.1f },
		{ TEXT("stairs"), [this](AFPSCharacter&) { return FTransform(FRotator::ZeroRotator, BuildStairs(OpenSpot)); }, {
			{ 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } },
			{ 0.9f, [](AFPSCharacter& C) { C.StartADS(); } } },
			[this](AFPSCharacter& C, float) { Log(C, TEXT("step")); }, { 0.6f, 0.8f, 1.1f, 1.4f, 1.7f }, 2.4f },
		{ TEXT("climb"), [this](AFPSCharacter&) { BuildStairs(OpenSpot); return FTransform(FRotator(0.0f, 180.0f, 0.0f), OpenSpot + FVector(1100.0f, 0.0f, 0.0f)); }, {
			{ 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } },
			{ 1.2f, [](AFPSCharacter& C) { C.StartADS(); } } },
			[this](AFPSCharacter& C, float) { Log(C, TEXT("step")); }, { 0.6f, 0.9f, 1.1f, 1.4f, 1.8f }, 2.6f },

		// Hands and gun (A2 to A4).
		{ TEXT("fire"), Spawn, { { 0.0f, [](AFPSCharacter& C) { C.StartFire(); } }, { 0.75f, [](AFPSCharacter& C) { C.StopFire(); } } },
			nullptr, { 0.05f, 0.2f, 0.4f, 0.6f, 0.9f }, 1.2f },
		{ TEXT("reload"), Spawn, {
			{ 0.0f, [](AFPSCharacter& C) { C.StartFire(); } },
			{ 0.4f, [](AFPSCharacter& C) { C.StopFire(); } },
			{ 0.6f, [](AFPSCharacter& C) { C.Reload(); } } },
			nullptr, { 0.8f, 1.2f, 1.6f, 2.0f, 2.6f }, 3.0f },
		{ TEXT("switch"), Spawn, { { 0.0f, [](AFPSCharacter& C) { C.EquipSidearm(); } } }, nullptr, { 0.1f, 0.3f, 0.5f, 0.8f, 1.3f }, 1.6f },
		{ TEXT("throw"), Spawn, { { 0.0f, [](AFPSCharacter& C) { C.StartCookingLethal(); } }, { 0.9f, [](AFPSCharacter& C) { C.ReleaseLethal(); } } },
			nullptr, { 0.3f, 0.8f, 1.0f, 1.2f, 1.6f }, 2.2f },

		// X without a blade in the loadout: the butt of the gun.
		{ TEXT("butt"), Spawn, { { 0.2f, [this](AFPSCharacter&) { PressKey(EKeys::X); } } }, nullptr, { 0.25f, 0.4f, 0.55f, 0.75f, 1.0f }, 1.4f },

		// Moves (A5 to A7, A12).
		{ TEXT("dive"), At(OpenSpot), {
			{ 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } },
			{ 0.5f, [](AFPSCharacter& C) { C.TriggerBallisticDive(); } } },
			nullptr, { 0.55f, 0.75f, 0.95f, 1.2f, 1.6f }, 2.2f },
		{ TEXT("slide"), At(OpenSpot), {
			{ 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); Hold(SprintAction, FInputActionValue(true)); } },
			{ 0.9f, [this](AFPSCharacter&) { Press(CrouchAction); } } },
			nullptr, { 0.85f, 1.0f, 1.2f, 1.45f, 1.8f }, 2.2f },
		{ TEXT("shoulder"), Spawn, { { 0.3f, [this](AFPSCharacter&) { PressKey(EKeys::V); } } }, nullptr, { 0.1f, 0.5f, 0.9f, 1.3f, 1.7f }, 1.9f },
		{ TEXT("vault"), At(VaultSpot), { { 0.0f, [this, Forward](AFPSCharacter&) { Hold(MoveAction, FInputActionValue(FVector2D(Forward))); } } },
			[this, bJumped = false](AFPSCharacter& C, float) mutable
			{
				if (!bJumped && C.GetActorLocation().X > VaultFrontX - 150.0f)
				{
					bJumped = true;
					Press(JumpAction);
					Log(C, TEXT("vault: jump pressed"));
				}
			},
			{ 0.5f, 0.75f, 0.95f, 1.2f, 1.6f }, 2.0f },

		// Body (A13, A8). Death is last: there is no getting up from it.
		{ TEXT("hit"), Spawn, {
			{ 0.3f, [HitFrom](AFPSCharacter& C) { HitFrom(C, 12.0f, -50.0f); } },
			{ 1.0f, [HitFrom](AFPSCharacter& C) { HitFrom(C, 12.0f, 180.0f); } } },
			nullptr, { 0.35f, 0.5f, 0.7f, 1.05f, 1.25f }, 1.6f },
		// The game mode brings a new operator about two seconds after death: the pictures stop before that.
		{ TEXT("death"), Spawn, { { 0.3f, [HitFrom](AFPSCharacter& C) { HitFrom(C, 1000.0f, 0.0f); } } }, nullptr, { 0.35f, 0.6f, 0.9f, 1.3f, 1.8f }, 1.9f },
	};

	if (Only.Num() > 0)
	{
		Actions.RemoveAll([this](const FAction& Action) { return !Only.Contains(Action.Name); });
	}
}

void AFPSActionTest::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// World time: a Fermi bubble may slow this actor's own clock.
	const float Delta = GetWorld()->GetDeltaSeconds();
	// The dead operator may no longer be the player's pawn: keep filming the body.
	AFPSCharacter* Char = Player();
	if (Char)
	{
		LastChar = Char;
	}
	else
	{
		Char = LastChar.Get();
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Char)
	{
		return;
	}

	// A picture pair: the player's view this frame, the side view the next, then back.
	if (CaptureStep == 1)
	{
		// The operator still moves this frame, after this: aim where it will be.
		const FVector Lead = Char->GetVelocity() * Delta;
		const FVector Target = Char->GetMesh()->GetSocketLocation(TEXT("pelvis")) + Lead + FVector(0.0f, 0.0f, 10.0f);
		const FVector Eye = SideCameraLocation(*Char) + Lead;
		SideCamera->SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
		if (APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0))
		{
			Viewer->SetViewTarget(SideCamera);
			Viewer->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotDir, FString::Printf(TEXT("%s_%d_side.png"), *Actions[Current].Name, NextFrame)), false, false);
		CaptureStep = 2;
		Clock += Delta;
		return;
	}
	if (CaptureStep == 2)
	{
		if (APlayerController* Viewer = UGameplayStatics::GetPlayerController(this, 0))
		{
			Viewer->SetViewTarget(Viewer->GetPawn() ? Cast<AActor>(Viewer->GetPawn()) : Char);
			Viewer->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		CaptureStep = 0;
		++NextFrame;
	}

	if (Current < 0 || Settle < 0.0f)
	{
		Settle += Delta;
		if (Settle < 0.0f)
		{
			return;
		}
		if (Current < 0)
		{
			SpawnSpot = FTransform(FRotator(0.0f, Char->GetActorRotation().Yaw, 0.0f), Char->GetActorLocation());
			Current = 0;
			if (Actions.Num() == 0)
			{
				UE_LOG(LogTemp, Log, TEXT("[ActionTest] done, exiting"));
				FGenericPlatformMisc::RequestExit(false);
				SetActorTickEnabled(false);
				return;
			}
			ResetPlayer(*Char, Actions[Current].Start(*Char));
			return;
		}
		Clock = 0.0f;
		NextEvent = 0;
		NextFrame = 0;
		Log(*Char, TEXT("start"));
	}

	FAction& Action = Actions[Current];
	while (NextEvent < Action.Events.Num() && Clock >= Action.Events[NextEvent].Time)
	{
		Action.Events[NextEvent++].Do(*Char);
	}
	if (Action.Each)
	{
		Action.Each(*Char, Clock);
	}
	if (NextFrame < Action.Frames.Num() && Clock >= Action.Frames[NextFrame] && PC)
	{
		Log(*Char, *FString::Printf(TEXT("frame %d"), NextFrame));
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(ShotDir, FString::Printf(TEXT("%s_%d_player.png"), *Action.Name, NextFrame)), false, false);
		CaptureStep = 1;
	}
	Clock += Delta;

	if (CaptureStep == 0 && NextFrame >= Action.Frames.Num() && Clock >= Action.Duration)
	{
		FinishAction(*Char);
	}
}

void AFPSActionTest::FinishAction(AFPSCharacter& Char)
{
	Log(Char, TEXT("end"));
	ReleaseEverything(Char);
	if (++Current >= Actions.Num() || Char.IsDead())
	{
		UE_LOG(LogTemp, Log, TEXT("[ActionTest] done, exiting"));
		FGenericPlatformMisc::RequestExit(false);
		SetActorTickEnabled(false);
		return;
	}
	for (const TObjectPtr<AActor>& Wall : Corridor)
	{
		if (Wall)
		{
			Wall->Destroy();
		}
	}
	Corridor.Reset();
	ResetPlayer(Char, Actions[Current].Start(Char));
}

void AFPSActionTest::BuildCorridor(const FVector& Stand)
{
	// 160 cm wide and 240 cm high, like the passages below deck; closed 130 cm behind the operator.
	AddBlock(Stand + FVector(370.0f, 90.0f, 120.0f), FVector(1000.0f, 20.0f, 240.0f));
	AddBlock(Stand + FVector(370.0f, -90.0f, 120.0f), FVector(1000.0f, 20.0f, 240.0f));
	AddBlock(Stand + FVector(370.0f, 0.0f, 250.0f), FVector(1000.0f, 200.0f, 20.0f));
	AddBlock(Stand + FVector(-140.0f, 0.0f, 130.0f), FVector(20.0f, 200.0f, 260.0f));
}

FVector AFPSActionTest::BuildStairs(const FVector& Foot)
{
	constexpr int32 Steps = 24;
	constexpr float Rise = 18.0f;
	constexpr float Tread = 32.0f;
	const float Top = Steps * Rise;
	AddBlock(Foot + FVector(0.0f, 0.0f, Top * 0.5f), FVector(300.0f, 300.0f, Top));
	for (int32 Step = 1; Step < Steps; ++Step)
	{
		const float Height = Top - Step * Rise;
		AddBlock(Foot + FVector(150.0f + (Step - 0.5f) * Tread, 0.0f, Height * 0.5f), FVector(Tread, 300.0f, Height));
	}
	return Foot + FVector(0.0f, 0.0f, Top);
}

void AFPSActionTest::AddBlock(const FVector& Centre, const FVector& Size)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(Centre, FRotator::ZeroRotator);
	if (Actor && Cube)
	{
		Actor->SetMobility(EComponentMobility::Movable);
		Actor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Actor->SetActorScale3D(Size / 100.0f);
		Corridor.Add(Actor);
	}
}

void AFPSActionTest::ResetPlayer(AFPSCharacter& Char, const FTransform& Where)
{
	ReleaseEverything(Char);
	Char.StopFire();
	Char.StopADS();
	if (Char.GetCurrentWeapon() && Char.GetInventoryComponent() && Char.GetCurrentWeapon() != Char.GetInventoryComponent()->GetPrimaryWeapon())
	{
		Char.EquipPrimary();
	}
	if (Char.bIsCrouched)
	{
		// The sample toggles crouch on this key and keeps its own stance; uncrouching behind its back leaves the legs crouched.
		Press(CrouchAction);
	}
	if (UFPSHealthComponent* Health = Char.GetHealthComponent())
	{
		Health->Heal(1000.0f);
		Health->RechargeShield(1000.0f);
	}

	// Stand on the floor at that spot.
	FVector Location = Where.GetLocation();
	FHitResult Floor;
	FCollisionQueryParams Params(TEXT("ActionTestFloor"), false, &Char);
	if (GetWorld()->LineTraceSingleByChannel(Floor, Location + FVector(0.0f, 0.0f, 150.0f), Location - FVector(0.0f, 0.0f, 400.0f), ECC_Visibility, Params))
	{
		Location.Z = Floor.ImpactPoint.Z + Char.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0f;
	}
	const FRotator Facing(0.0f, Where.Rotator().Yaw, 0.0f);
	Char.SetActorLocationAndRotation(Location, Facing, false, nullptr, ETeleportType::TeleportPhysics);
	Char.GetCharacterMovement()->StopMovementImmediately();
	if (AController* Controller = Char.GetController())
	{
		Controller->SetControlRotation(FRotator(-4.0f, Facing.Yaw, 0.0f));
	}
	SideDirection = Facing.RotateVector(FVector::RightVector);

	Settle = -1.6f;  // the camera follows a teleport with some lag
	Clock = 0.0f;
	UE_LOG(LogTemp, Log, TEXT("[ActionTest] --- %s at %s"), *Actions[Current].Name, *Location.ToCompactString());
}

void AFPSActionTest::ReleaseEverything(AFPSCharacter& Char)
{
	for (const UInputAction* Action : TArray<const UInputAction*>(Held))
	{
		Release(Action);
	}
	Char.StopFire();
}

void AFPSActionTest::Hold(const UInputAction* Action, FInputActionValue Value)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UEnhancedInputLocalPlayerSubsystem* Input = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (Input && Action)
	{
		Input->StartContinuousInputInjectionForAction(Action, Value, {}, {});
		Held.AddUnique(Action);
	}
}

void AFPSActionTest::Release(const UInputAction* Action)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UEnhancedInputLocalPlayerSubsystem* Input = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (Input && Action)
	{
		Input->StopContinuousInputInjectionForAction(Action);
	}
	Held.Remove(Action);
}

void AFPSActionTest::Press(const UInputAction* Action)
{
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UEnhancedInputLocalPlayerSubsystem* Input = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (Input && Action)
	{
		Input->InjectInputForAction(Action, FInputActionValue(true), {}, {});
	}
}

void AFPSActionTest::PressKey(FKey Key)
{
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.0f));
		PC->InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.0f));
	}
}

FVector AFPSActionTest::SideCameraLocation(const AFPSCharacter& Char) const
{
	// From the right, the side of the gun; from the left when something stands in between (the wall test).
	const FVector Pelvis = Char.GetMesh()->GetSocketLocation(TEXT("pelvis"));
	const FVector Forward = FVector::CrossProduct(SideDirection, FVector::UpVector);  // right x up = forward
	FCollisionQueryParams Params(TEXT("ActionTestSide"), false, &Char);
	FVector Eye = Pelvis + SideDirection * 380.0f + Forward * 40.0f + FVector(0.0f, 0.0f, 30.0f);
	if (GetWorld()->LineTraceTestByChannel(Pelvis, Eye, ECC_Visibility, Params))
	{
		Eye = Pelvis - SideDirection * 380.0f + Forward * 40.0f + FVector(0.0f, 0.0f, 30.0f);
	}
	if (Corridor.Num() > 0)
	{
		Eye = Pelvis + Forward * 330.0f + FVector(0.0f, 0.0f, 60.0f);  // walls on both sides: from the front
	}
	return Eye;
}

void AFPSActionTest::Log(const AFPSCharacter& Char, const TCHAR* What) const
{
	const AFPSWeaponBase* Weapon = Char.GetCurrentWeapon();
	const UAnimInstance* Anim = Char.GetMesh() ? Char.GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* Montage = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	const UCharacterMovementComponent* Move = Char.GetCharacterMovement();
	const FVector Eye = Char.FollowCamera ? Char.FollowCamera->GetComponentLocation() : FVector::ZeroVector;  // not the view: that may be the side camera
	const float FeetZ = Char.GetActorLocation().Z - Char.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float ArmToCamera = FVector::Dist(Eye, Char.GetMesh()->GetSocketLocation(TEXT("pelvis")));
	UE_LOG(LogTemp, Log, TEXT("[ActionTest] %s %s t=%.2f: at %s, speed %.0f, %s%s%s, weapon %s ammo %d, montage %s, camera %.0f cm from the pelvis, above the feet: pelvis %.0f, head %.0f, camera %.0f"),
		Current >= 0 && Current < Actions.Num() ? *Actions[Current].Name : TEXT("-"), What, Clock, *Char.GetActorLocation().ToCompactString(),
		Char.GetVelocity().Size2D(), Move ? *Move->GetMovementName() : TEXT("?"), Char.bIsCrouched ? TEXT(", crouched") : TEXT(""),
		Char.IsDead() ? TEXT(", dead") : TEXT(""), Weapon ? *Weapon->GetName() : TEXT("none"), Weapon ? Weapon->GetCurrentAmmo() : -1,
		Montage ? *Montage->GetName() : TEXT("none"), ArmToCamera, Char.GetMesh()->GetSocketLocation(TEXT("pelvis")).Z - FeetZ, Char.GetMesh()->GetSocketLocation(TEXT("head")).Z - FeetZ, Eye.Z - FeetZ);
}
