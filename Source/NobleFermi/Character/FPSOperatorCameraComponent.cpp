#include "Character/FPSOperatorCameraComponent.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSDiveComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Weapons/FPSWeaponBase.h"

namespace
{
	constexpr float ProbeRadius = 15.0f;  // also keeps the near plane out of the wall
	constexpr float Skin = 3.0f;          // stops short of the wall, or the next sweep starts inside it and finds no room at all
	constexpr float MaxStepLag = 35.0f;

	FCollisionQueryParams IgnoringOperator(const AFPSCharacter& Char)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(OperatorCamera), false, &Char);
		TArray<AActor*> Carried;
		Char.GetAttachedActors(Carried);
		Params.AddIgnoredActors(Carried);
		return Params;
	}

	/** The part of the way from A to B that a camera-sized ball can travel. */
	float FreePart(const UWorld& World, const FVector& A, const FVector& B, const FCollisionQueryParams& Params, const AActor** OutBlocker = nullptr)
	{
		FHitResult Hit;
		if (!World.SweepSingleByChannel(Hit, A, B, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(ProbeRadius), Params))
		{
			return 1.0f;
		}
		if (OutBlocker)
		{
			*OutBlocker = Hit.GetActor();
		}
		return FMath::Clamp(Hit.Time - Skin / FMath::Max(1.0f, FVector::Dist(A, B)), 0.0f, 1.0f);
	}
}

UFPSOperatorCameraComponent::UFPSOperatorCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = false;  // the operator calls UpdateCamera, after its movement
}

void UFPSOperatorCameraComponent::BeginPlay()
{
	Super::BeginPlay();

	FString Value;
	if (!FParse::Value(FCommandLine::Get(), TEXT("NFCam="), Value, /*bShouldStopOnSeparator=*/ false))
	{
		return;
	}
	const TMap<FString, FFPSCameraFraming*> Framings = { { TEXT("Standing"), &Standing }, { TEXT("Sprinting"), &Sprinting },
		{ TEXT("Crouching"), &Crouching }, { TEXT("Aiming"), &Aiming }, { TEXT("CrouchAiming"), &CrouchAiming } };
	TArray<FString> Entries;
	Value.ParseIntoArray(Entries, TEXT(";"));
	for (const FString& Entry : Entries)
	{
		FString Name, Numbers;
		TArray<FString> Parts;
		if (!Entry.Split(TEXT(":"), &Name, &Numbers) || Numbers.ParseIntoArray(Parts, TEXT(",")) < 2)
		{
			continue;
		}
		if (FFPSCameraFraming* const* Framing = Framings.Find(Name); Framing && Parts.Num() >= 3)
		{
			**Framing = FFPSCameraFraming(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
		}
		else if (Name == TEXT("Narrow"))
		{
			NarrowArmLength = FCString::Atof(*Parts[0]);
			NarrowSide = FCString::Atof(*Parts[1]);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Camera] framings from the command line: %s"), *Value);
}

void UFPSOperatorCameraComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveKeys();
	Super::EndPlay(EndPlayReason);
}

void UFPSOperatorCameraComponent::BindInput(UInputComponent* Input)
{
	const AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	const APlayerController* PC = Char ? Cast<APlayerController>(Char->GetController()) : nullptr;
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(Input);
	if (!Subsystem || !Enhanced)
	{
		return;
	}
	RemoveKeys();
	// Made here and not as assets: there is nothing in them but these two keys.
	ShoulderAction = NewObject<UInputAction>(this);
	ShoulderAction->ValueType = EInputActionValueType::Boolean;
	ShoulderKeys = NewObject<UInputMappingContext>(this);
	ShoulderKeys->MapKey(ShoulderAction, EKeys::V);
	ShoulderKeys->MapKey(ShoulderAction, EKeys::ThumbMouseButton);
	Subsystem->AddMappingContext(ShoulderKeys, 1);
	Enhanced->BindAction(ShoulderAction, ETriggerEvent::Started, this, &UFPSOperatorCameraComponent::SwapShoulder);
}

void UFPSOperatorCameraComponent::RemoveKeys()
{
	if (!ShoulderKeys)
	{
		return;
	}
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;  // keys are always the local player's
	const ULocalPlayer* LocalPlayer = PC ? PC->GetLocalPlayer() : nullptr;
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr)
	{
		Subsystem->RemoveMappingContext(ShoulderKeys);
	}
	ShoulderKeys = nullptr;
}

void UFPSOperatorCameraComponent::SwapShoulder()
{
	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	if (!Char || Char->IsDead())
	{
		return;
	}
	if (bAvoidingWall)
	{
		bAvoidingWall = false;  // back to the player's own side, wall or not
	}
	else
	{
		Char->bIsRightShoulder = !Char->bIsRightShoulder;
	}
	SwapTimer = -1.5f;
}

float UFPSOperatorCameraComponent::GetArmLength() const
{
	const AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	return Char && Char->CameraBoom ? Char->CameraBoom->TargetArmLength : Standing.ArmLength;
}

void UFPSOperatorCameraComponent::FollowBody()
{
	RemoveKeys();  // the next operator brings its own
	const AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	if (USpringArmComponent* Boom = Char ? Char->CameraBoom.Get() : nullptr)
	{
		// The height goes into the target offset, which stays upright: a relative location would turn with the body
		// and end up in the floor.
		Boom->SetRelativeLocation(FVector::ZeroVector);
		Boom->TargetOffset = FVector(0.0f, 0.0f, 45.0f);
		Boom->SocketOffset = FVector::ZeroVector;
	}
}

FFPSCameraFraming UFPSOperatorCameraComponent::WantedFraming(const AFPSCharacter& Char, bool bAiming, float& OutSprint) const
{
	OutSprint = 0.0f;
	if (Char.bIsCrouched || (Char.DiveComponent && Char.DiveComponent->IsDiving()))
	{
		return bAiming ? CrouchAiming : Crouching;
	}
	if (bAiming)
	{
		return Aiming;
	}
	// The sample runs at 500 and sprints at 700 cm/s. By speed and not by key: sprinting into a wall is standing still.
	OutSprint = FMath::GetMappedRangeValueClamped(FVector2D(540.0f, 680.0f), FVector2D(0.0f, 1.0f), Char.GetVelocity().Size2D());
	return FFPSCameraFraming(FMath::Lerp(Standing.ArmLength, Sprinting.ArmLength, OutSprint),
		FMath::Lerp(Standing.Side, Sprinting.Side, OutSprint), FMath::Lerp(Standing.Height, Sprinting.Height, OutSprint));
}

float UFPSOperatorCameraComponent::MeasureNarrow(const AFPSCharacter& Char, const FVector& Chest, const FVector& Right) const
{
	const FCollisionQueryParams Params = IgnoringOperator(Char);
	float Width = 0.0f;
	for (const float Side : { -1.0f, 1.0f })
	{
		FHitResult Hit;
		const bool bWall = GetWorld()->LineTraceSingleByChannel(Hit, Chest, Chest + Right * Side * 300.0f, ECC_Camera, Params);
		Width += bWall ? Hit.Distance : 300.0f;
	}
	return FMath::GetMappedRangeValueClamped(FVector2D(220.0f, 340.0f), FVector2D(1.0f, 0.0f), Width);
}

float UFPSOperatorCameraComponent::ScoreSide(const FVector& Chest, const FVector& Above, const FVector& Side, const FVector& Back,
	const FCollisionQueryParams& Params, float& OutPart) const
{
	// Beside a wall that does not run exactly along the view, the way back ends in that wall at once. Closer behind the
	// operator there is room: take the spot with the longest free arm, and the full shoulder when it makes little difference.
	float Best = -1.0f;
	for (const float Part : { 1.0f, 0.6f, 0.25f })
	{
		const FVector Spot = Above + Side * Part;
		const FVector From = FMath::Lerp(Chest, Spot, FreePart(*GetWorld(), Chest, Spot, Params));
		const float Score = FreePart(*GetWorld(), From, From + Back, Params) + 0.4f * Part;
		if (Score > Best)
		{
			Best = Score;
			OutPart = Part;
		}
	}
	return Best;
}

void UFPSOperatorCameraComponent::UpdateCamera(float DeltaTime, bool bAiming)
{
	AFPSCharacter* Char = Cast<AFPSCharacter>(GetOwner());
	if (!Char || !Char->CameraBoom || !Char->FollowCamera || !GetWorld())
	{
		return;
	}

	const float HalfHeight = Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Centre = Char->GetActorLocation();
	const float FeetZ = Centre.Z - HalfHeight;
	const FRotator View = Char->GetControlRotation();
	const FVector Right = FRotationMatrix(FRotator(0.0f, View.Yaw, 0.0f)).GetUnitAxis(EAxis::Y);
	const FVector Chest = Centre + FVector(0.0f, 0.0f, HalfHeight * 0.45f);

	const float Rise = FeetZ - LastFeetZ;
	if (FMath::Abs(Rise) > 150.0f)
	{
		bSnap = true;  // teleported
	}
	else if (Char->GetCharacterMovement()->IsMovingOnGround())
	{
		// One step is smoothed away. On a staircase the steps would add up and leave the camera far too high or too low,
		// so it also moves along with the average speed of the climb.
		ClimbSpeed = FMath::FInterpTo(ClimbSpeed, Rise / FMath::Max(DeltaTime, KINDA_SMALL_NUMBER), DeltaTime, 8.0f);
		StepLag = FMath::Clamp(StepLag - Rise + ClimbSpeed * DeltaTime, -MaxStepLag, MaxStepLag);
	}
	else
	{
		ClimbSpeed = 0.0f;
	}
	LastFeetZ = FeetZ;

	float Sprint = 0.0f;
	const FFPSCameraFraming Wanted = WantedFraming(*Char, bAiming, Sprint);
	const float WantedNarrow = MeasureNarrow(*Char, Chest, Right);
	const float WantedFOV = bAiming ? Char->ADSFOV : Char->DefaultFOV + SprintFOV * Sprint;
	if (bSnap)
	{
		Current = Wanted;
		Narrow = WantedNarrow;
		StepLag = 0.0f;
		ClimbSpeed = 0.0f;
		Char->FollowCamera->SetFieldOfView(WantedFOV);
	}
	else
	{
		const float Speed = bAiming ? 14.0f : 8.0f;
		Current.ArmLength = FMath::FInterpTo(Current.ArmLength, Wanted.ArmLength, DeltaTime, Speed);
		Current.Side = FMath::FInterpTo(Current.Side, Wanted.Side, DeltaTime, Speed);
		Current.Height = FMath::FInterpTo(Current.Height, Wanted.Height, DeltaTime, Speed);
		Narrow = FMath::FInterpTo(Narrow, WantedNarrow, DeltaTime, 4.0f);  // slow: a doorway is not a corridor
		StepLag = FMath::FInterpTo(StepLag, 0.0f, DeltaTime, 12.0f);
		Char->FollowCamera->SetFieldOfView(FMath::FInterpTo(Char->FollowCamera->FieldOfView, WantedFOV, DeltaTime, Speed));
	}
	const AFPSWeaponBase* Weapon = Char->GetCurrentWeapon();
	const float Push = Weapon ? FMath::Clamp(-float(Weapon->GetRecoilOffsetLoc().X) * ShotPush, -2.0f, 8.0f) : 0.0f;
	const float Arm = FMath::Lerp(Current.ArmLength, FMath::Min(Current.ArmLength, NarrowArmLength), Narrow) + Push;
	const float Side = FMath::Lerp(Current.Side, FMath::Min(Current.Side, NarrowSide), Narrow);

	// Out of the walls in two moves: from the chest to beside the head, then back. So a wall on the right brings the camera
	// closer to the shoulder instead of all the way into the helmet.
	const FCollisionQueryParams Params = IgnoringOperator(*Char);
	const FVector Above(Centre.X, Centre.Y, FeetZ + Current.Height + StepLag);
	const FVector Back = -View.Vector() * Arm;

	// The player's own shoulder, or the other one while a wall is in the way there and not on the other side. Never while
	// aiming: the target would jump behind the operator's head.
	const float Chosen = Char->bIsRightShoulder ? 1.0f : -1.0f;
	float WantedPart = 1.0f;
	const float ChosenScore = ScoreSide(Chest, Above, Right * Side * Chosen, Back, Params, WantedPart);
	bool bWantsChange = false;
	float OtherPart = 1.0f;
	if (bAvoidingWall || ChosenScore < 0.75f)
	{
		const float OtherScore = ScoreSide(Chest, Above, Right * Side * -Chosen, Back, Params, OtherPart);
		bWantsChange = bAvoidingWall ? ChosenScore > 1.1f || OtherScore < ChosenScore : OtherScore > ChosenScore + 0.35f;
	}
	SwapTimer += DeltaTime;
	if (!bWantsChange || bAiming)
	{
		SwapTimer = FMath::Min(SwapTimer, 0.0f);
	}
	if (SwapTimer > (bAvoidingWall ? 0.8f : 0.25f))
	{
		bAvoidingWall = !bAvoidingWall;
		SwapTimer = 0.0f;
	}
	if (bAvoidingWall)
	{
		WantedPart = OtherPart;
	}
	const float WantedWay = bAvoidingWall ? -Chosen : Chosen;
	ShoulderWay = bSnap ? WantedWay : FMath::FInterpTo(ShoulderWay, WantedWay, DeltaTime, 10.0f);
	Char->ShoulderSideMultiplier = ShoulderWay;
	SidePart = bSnap ? WantedPart : FMath::FInterpTo(SidePart, WantedPart, DeltaTime, 7.0f);

	const FVector Shoulder = Above + Right * Side * SidePart * ShoulderWay;
	const float ShoulderNow = FreePart(*GetWorld(), Chest, Shoulder, Params);
	ShoulderFree = bSnap || ShoulderNow < ShoulderFree ? ShoulderNow : FMath::FInterpTo(ShoulderFree, ShoulderNow, DeltaTime, 8.0f);
	const FVector Start = FMath::Lerp(Chest, Shoulder, ShoulderFree);
	const AActor* Blocker = nullptr;
	const float ArmNow = FreePart(*GetWorld(), Start, Start + Back, Params, &Blocker);
	if (ArmNow < 0.35f && LastBlocker != Blocker)
	{
		LastBlocker = Blocker;
		UE_LOG(LogTemp, Log, TEXT("[Camera] %s leaves %.0f cm behind the shoulder at %s, looking %s"), *GetNameSafe(Blocker), ArmNow * Arm,
			*Centre.ToCompactString(), *View.ToCompactString());
	}
	ArmFree = bSnap || ArmNow < ArmFree ? ArmNow : FMath::FInterpTo(ArmFree, ArmNow, DeltaTime, 5.0f);
	bSnap = false;

	USpringArmComponent* Boom = Char->CameraBoom;
	Boom->bDoCollisionTest = false;  // done above
	Boom->SetRelativeLocation(FVector(0.0f, 0.0f, Start.Z - Centre.Z));
	Boom->SocketOffset = FVector(0.0f, Side * SidePart * ShoulderFree * ShoulderWay, 0.0f);
	Boom->TargetArmLength = Arm * ArmFree;
}
