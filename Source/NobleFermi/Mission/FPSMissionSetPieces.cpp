#include "Mission/FPSMissionSetPieces.h"
#include "Mission/FPSMissionGameMode.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/FPSCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Settings/FPSGraphicsOptions.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Asked for by every moving character, so kept in a list instead of searched for.
	TArray<TWeakObjectPtr<AFPSMissionWater>> Waters;
	TArray<TWeakObjectPtr<AFPSMissionSteam>> Steams;
	TWeakObjectPtr<AFPSMissionShipMotion> Ship;
	TArray<TWeakObjectPtr<AFPSMissionDoor>> Doors;

	bool GetViewer(const UObject* Context, FVector& OutLocation)
	{
		const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(Context, 0);
		if (Camera)
		{
			OutLocation = Camera->GetCameraLocation();
		}
		return Camera != nullptr;
	}

	float Ease(float T)
	{
		return FMath::SmoothStep(0.0f, 1.0f, T);
	}
}

void AFPSMissionSetPiece::Hear(FName Event)
{
	if (bStarted)
	{
		OnMissionEvent(Event);
	}
	else
	{
		Early.Add(Event);
	}
}

void AFPSMissionSetPiece::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bStarted)
	{
		bStarted = true;
		for (const FName Event : Early)
		{
			OnMissionEvent(Event);
		}
		Early.Empty();
	}
}

void AFPSMissionSetPiece::Raise(const UObject* Context, FName Event)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	if (AFPSMissionGameMode* Mission = World ? World->GetAuthGameMode<AFPSMissionGameMode>() : nullptr)
	{
		Mission->RaiseEvent(Event);
	}
}

// ------------------------------------------------------------------------------------------------------------ rooms

AFPSMissionRoom::AFPSMissionRoom()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AFPSMissionRoom::BeginPlay()
{
	Super::BeginPlay();
	Live = Mood;
}

bool AFPSMissionRoom::Contains(const FVector& WorldPoint) const
{
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(WorldPoint).GetAbs();
	return Local.X <= Extent.X && Local.Y <= Extent.Y && Local.Z <= Extent.Z;
}

AFPSMissionRoom* AFPSMissionRoom::At(const UWorld* World, const FVector& WorldPoint)
{
	AFPSMissionRoom* Best = nullptr;
	for (TActorIterator<AFPSMissionRoom> It(World); It; ++It)
	{
		if ((!Best || It->Priority > Best->Priority) && It->Contains(WorldPoint))
		{
			Best = *It;
		}
	}
	return Best;
}

void AFPSMissionRoom::OnMissionEvent(FName Event)
{
	for (const FFPSMissionRoomChange& Change : Changes)
	{
		if (Change.Event == Event)
		{
			From = Live;
			To = Change.Mood;
			ChangeSeconds = ChangeLeft = FMath::Max(0.01f, Change.Seconds);
		}
	}
}

void AFPSMissionRoom::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ChangeLeft > 0.0f)
	{
		ChangeLeft = FMath::Max(0.0f, ChangeLeft - DeltaSeconds);
		Live = FFPSMissionMood::Blend(From, To, 1.0f - ChangeLeft / ChangeSeconds);
	}
	if (!Loop)
	{
		return;
	}
	Heard = FMath::FInterpTo(Heard, bHeard ? LoopVolume : 0.0f, DeltaSeconds, 2.5f);
	if (!Audio && bHeard)
	{
		Audio = UGameplayStatics::SpawnSound2D(this, Loop, 0.01f, 1.0f, FMath::FRandRange(0.0f, 4.0f), nullptr, false, false);
	}
	if (Audio)
	{
		Audio->SetVolumeMultiplier(FMath::Max(Heard, 0.001f));
	}
}

// ------------------------------------------------------------------------------------------------------------ doors

AFPSMissionDoor::AFPSMissionDoor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(RootComponent);
	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetMobility(EComponentMobility::Movable);
	Leaf->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Leaf->SetCastShadow(false);
	Leaf->ComponentTags.Add(TEXT("Metal"));
}

void AFPSMissionDoor::SetLeaf(UStaticMesh* Mesh, const FTransform& RelativeToHinge, UMaterialInterface* Material)
{
	Modify();
	Leaf->Modify();
	Leaf->SetStaticMesh(Mesh);
	Leaf->SetRelativeTransform(RelativeToHinge);
	if (Material)
	{
		Leaf->SetMaterial(0, Material);
	}
}

void AFPSMissionDoor::BeginPlay()
{
	Super::BeginPlay();
	Doors.Add(this);
	Center = Leaf->Bounds.Origin;
	bOpen = bStartsOpen;
	Alpha = bOpen ? 1.0f : 0.0f;
	ApplyPose();
}

void AFPSMissionDoor::EndPlay(const EEndPlayReason::Type Reason)
{
	Doors.Remove(this);
	Super::EndPlay(Reason);
}

void AFPSMissionDoor::FindSides()
{
	// Not in BeginPlay: the rooms may come later.
	if (!bSidesKnown)
	{
		bSidesKnown = true;
		const FVector Through = GetActorForwardVector() * 150.0f;
		Front = AFPSMissionRoom::At(GetWorld(), Center + Through);
		Back = AFPSMissionRoom::At(GetWorld(), Center - Through);
		bLeadsOut = !Front.IsValid() || !Back.IsValid();
	}
}

FVector AFPSMissionDoor::WayTo(const UWorld* World, const FVector& From, const FVector& Goal)
{
	if (Doors.Num() == 0)
	{
		return Goal;
	}
	const AFPSMissionRoom* Here = AFPSMissionRoom::At(World, From);
	const AFPSMissionRoom* There = AFPSMissionRoom::At(World, Goal);
	if (Here == There)
	{
		return Goal;
	}
	// From the goal back, room by room, until a door turns up that opens into the room we are in.
	TArray<const AFPSMissionRoom*, TInlineAllocator<16>> Reached = { There };
	for (int32 Index = 0; Index < Reached.Num(); ++Index)
	{
		for (const TWeakObjectPtr<AFPSMissionDoor>& Weak : Doors)
		{
			AFPSMissionDoor* Door = Weak.Get();
			if (!Door || Door->GetWorld() != World || (!Door->bOpen && (Door->bLocked || !Door->bGuardsOpen)))
			{
				continue;
			}
			Door->FindSides();
			const AFPSMissionRoom* Sides[2] = { Door->Front.Get(), Door->Back.Get() };
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const AFPSMissionRoom* Other = Sides[1 - Side];
				if (Sides[Side] != Reached[Index] || Reached.Contains(Other))
				{
					continue;
				}
				if (Other != Here)
				{
					Reached.Add(Other);
					continue;
				}
				const FVector Through = Door->GetActorForwardVector() * (Side == 0 ? 1.0f : -1.0f);
				const FVector Offset = From - Door->Center;
				const float Before = -FVector::DotProduct(Offset, Through);
				const float Aside = FMath::Abs(FVector::DotProduct(Offset, Door->GetActorRightVector()));
				if (!Door->bOpen && Offset.Size2D() < 220.0f)
				{
					Door->SetOpen(true);
				}
				// First in line with the opening, then straight through.
				const FVector Next = Door->Center + Through * (Aside > 16.0f && Before > 20.0f ? -FMath::Min(Before, 110.0f) : 130.0f);
				return FVector(Next.X, Next.Y, From.Z);
			}
		}
	}
	return Goal;
}

void AFPSMissionDoor::ApplyPose()
{
	const float Eased = Ease(Alpha);
	// Rotator interpolation would take the short way round; a door opens the way it is told.
	Hinge->SetRelativeLocationAndRotation(OpenOffset * Eased, OpenRotation * Eased);
}

void AFPSMissionDoor::SetOpen(bool bInOpen)
{
	if (bOpen == bInOpen)
	{
		return;
	}
	bOpen = bInOpen;
	OpenAge = 0.0f;
	if (USoundBase* Sound = bOpen ? OpenSound : CloseSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, Sound, Center, 1.0f, 250.0f, 3500.0f, FMath::FRandRange(0.95f, 1.05f));
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s %s"), *GetActorNameOrLabel(), bOpen ? TEXT("opens") : TEXT("shuts"));
	if (bOpen && !bRaised && !RaiseWhenOpened.IsNone())
	{
		bRaised = true;
		Raise(this, RaiseWhenOpened);
	}
}

void AFPSMissionDoor::Use()
{
	if (!bLocked)
	{
		SetOpen(!bOpen);
	}
}

FString AFPSMissionDoor::GetPrompt() const
{
	return bLocked ? FString::Printf(TEXT("%s  //  LOCKED"), *DoorName) : FString::Printf(TEXT("[E]  %s %s"), bOpen ? TEXT("SHUT") : TEXT("OPEN"), *DoorName);
}

void AFPSMissionDoor::OnMissionEvent(FName Event)
{
	if (Event == UnlockEvent || Event == OpenEvent)
	{
		bLocked = false;
	}
	if (Event == OpenEvent)
	{
		SetOpen(true);
	}
	if (Event == CloseEvent)
	{
		SetOpen(false);
		bLocked = true;
	}
}

void AFPSMissionDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FindSides();
	OpenAge += DeltaSeconds;
	if (bOpen && CloseAfter > 0.0f && OpenAge > CloseAfter)
	{
		bool bSomeoneNear = false;
		for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
		{
			bSomeoneNear |= !It->IsDead() && FVector::DistSquared(Center, It->GetActorLocation()) < FMath::Square(230.0f);
		}
		if (!bSomeoneNear)
		{
			SetOpen(false);
		}
	}

	const float Goal = bOpen ? 1.0f : 0.0f;
	const bool bMoving = !FMath::IsNearlyEqual(Alpha, Goal, 0.0001f);
	if (bMoving)
	{
		Alpha = FMath::FInterpConstantTo(Alpha, Goal, DeltaSeconds, 1.0f / FMath::Max(0.05f, MoveSeconds));
		ApplyPose();
	}
	// A moving door doesn't push or squash anyone, and it only turns solid again once nobody is in it.
	if (bMoving != bPassable)
	{
		const FBoxSphereBounds Box = Leaf->Bounds;
		if (bMoving || !GetWorld()->OverlapAnyTestByObjectType(Box.Origin, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Box.BoxExtent)))
		{
			bPassable = bMoving;
			Leaf->SetCollisionResponseToChannel(ECC_Pawn, bPassable ? ECR_Ignore : ECR_Block);
		}
	}
}

AFPSMissionDoor* AFPSMissionDoor::FindUsable(const UWorld* World, const FVector& From, const FVector& Facing)
{
	AFPSMissionDoor* Best = nullptr;
	float BestDistance = 230.0f;
	for (TActorIterator<AFPSMissionDoor> It(World); It; ++It)
	{
		const FVector ToDoor = It->Center - From;
		const float Distance = ToDoor.Size();
		if (Distance < BestDistance && (Distance < 90.0f || FVector::DotProduct(ToDoor.GetSafeNormal2D(), Facing.GetSafeNormal2D()) > 0.45f))
		{
			BestDistance = Distance;
			Best = *It;
		}
	}
	return Best;
}

float AFPSMissionDoor::OpenNear(const UWorld* World, const FVector& Point, bool bOutside)
{
	float Most = 0.0f;
	for (TActorIterator<AFPSMissionDoor> It(World); It; ++It)
	{
		if (!bOutside || It->bLeadsOut)
		{
			Most = FMath::Max(Most, It->Alpha * (1.0f - FMath::Clamp(FVector::Dist(It->Center, Point) / 1100.0f, 0.0f, 1.0f)));
		}
	}
	return Most;
}

// ------------------------------------------------------------------------------------------------------------ steam

AFPSMissionSteam::AFPSMissionSteam()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Puffs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Puffs"));
	Puffs->SetupAttachment(RootComponent);
	Puffs->SetMobility(EComponentMobility::Movable);
	Puffs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Puffs->SetCastShadow(false);
	Puffs->SetNumCustomDataFloats(5);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Steam(TEXT("/Game/NobleFermi/FX/M_FX_Steam.M_FX_Steam"));
	Puffs->SetStaticMesh(Plane.Object);
	Puffs->SetMaterial(0, Steam.Object);
}

void AFPSMissionSteam::BeginPlay()
{
	Super::BeginPlay();
	Steams.Add(this);
	bOn = StartEvent.IsNone();
	Density = bOn ? MaxDensity : 0.0f;
	Flying.SetNum(NumPuffs);
	TArray<FTransform> Hidden;
	Hidden.Init(FTransform(FQuat::Identity, GetActorLocation(), FVector::ZeroVector), NumPuffs);
	Puffs->AddInstances(Hidden, false, true);
	Puffs->SetVisibility(bOn);
	for (FPuff& Puff : Flying)
	{
		StartPuff(Puff, true);
	}
}

void AFPSMissionSteam::EndPlay(const EEndPlayReason::Type Reason)
{
	Steams.Remove(this);
	Super::EndPlay(Reason);
}

void AFPSMissionSteam::OnMissionEvent(FName Event)
{
	if (Event == StartEvent)
	{
		bOn = true;
	}
	else if (Event == StopEvent)
	{
		bOn = false;
	}
}

void AFPSMissionSteam::StartPuff(FPuff& Puff, bool bAnyAge) const
{
	const float Width = FMath::Min(Extent.X, Extent.Y);
	if (Leaks.Num() > 0 && FMath::FRand() < 0.6f)
	{
		Puff.Position = Leaks[FMath::RandRange(0, Leaks.Num() - 1)];
		Puff.Velocity = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(0.1f, 0.9f)) * FMath::FRandRange(120.0f, 320.0f);
	}
	else
	{
		const FVector Local(FMath::FRandRange(-Extent.X, Extent.X), FMath::FRandRange(-Extent.Y, Extent.Y), FMath::FRandRange(-Extent.Z, Extent.Z * 0.6f));
		Puff.Position = GetActorTransform().TransformPositionNoScale(Local);
		Puff.Velocity = FVector(FMath::FRandRange(-1.0f, 1.0f), FMath::FRandRange(-1.0f, 1.0f), 0.3f) * FMath::FRandRange(8.0f, 35.0f);
	}
	Puff.Life = FMath::FRandRange(4.0f, 8.0f);
	Puff.Age = bAnyAge ? FMath::FRandRange(0.0f, Puff.Life) : 0.0f;
	Puff.Size = FMath::Clamp(Width * FMath::FRandRange(0.45f, 0.85f), 140.0f, 420.0f);
	Puff.Seed = FMath::FRand();
}

void AFPSMissionSteam::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Density = FMath::FInterpConstantTo(Density, bOn ? MaxDensity : 0.0f, DeltaSeconds, MaxDensity / FMath::Max(0.1f, bOn ? FillSeconds : ClearSeconds));
	const bool bShow = Density > 0.01f;
	if (Puffs->IsVisible() != bShow)
	{
		Puffs->SetVisibility(bShow);
	}
	if (!bReported && Density >= MaxDensity)
	{
		bReported = true;
		const FVector From = GetActorLocation(), Along = GetActorForwardVector() * Extent.X * 0.5f;
		UE_LOG(LogTemp, Log, TEXT("[Mission] %s is full: blocks sight over 3 m %d, over %.0f m %d"), *GetActorNameOrLabel(), BlocksSight(GetWorld(), From, From + GetActorForwardVector() * 300.0f),
			Extent.X * 0.01f, BlocksSight(GetWorld(), From - Along, From + Along));
	}
	FVector Eye;
	if (!bShow || !GetViewer(this, Eye))
	{
		return;
	}
	const AFPSMissionRoom* Room = AFPSMissionRoom::At(GetWorld(), GetActorLocation());
	const FLinearColor Lit = Color * GetLight(Room ? Room->GetMood().SkyLight : 0.5f);
	for (int32 Index = 0; Index < Flying.Num(); ++Index)
	{
		FPuff& Puff = Flying[Index];
		Puff.Age += DeltaSeconds;
		if (Puff.Age > Puff.Life)
		{
			StartPuff(Puff, false);
		}
		Puff.Velocity *= FMath::Exp(-1.1f * DeltaSeconds);
		Puff.Position += (Puff.Velocity + FVector(0.0f, 0.0f, 14.0f)) * DeltaSeconds;
		const float T = Puff.Age / Puff.Life;
		const FVector ToEye = Eye - Puff.Position;
		// Not in your face: a puff against the camera would be a wall of dots. The fog does that part.
		const float Near = FMath::Clamp((ToEye.Size() - 70.0f) / 160.0f, 0.0f, 1.0f);
		const float Strength = FMath::Sin(T * PI) * FMath::Clamp(Density * 1.4f, 0.0f, 1.0f) * Near;
		const FQuat Facing = FQuat(ToEye.GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector), Puff.Seed * 6.28f + Puff.Age * 0.08f) * FRotationMatrix::MakeFromZ(ToEye).ToQuat();
		const float Scale = Puff.Size * (0.55f + 0.75f * T) * 0.01f;
		Puffs->UpdateInstanceTransform(Index, FTransform(Facing, Puff.Position, FVector(Strength > 0.02f ? Scale : 0.0f)), true, false, true);
		const float Bright = 1.2f + 1.5f * Puff.Seed;  // some catch more light than others, or they'd melt into one grey
		const float Data[5] = { Strength * 0.8f, Puff.Seed, Lit.R * Bright, Lit.G * Bright, Lit.B * Bright };
		Puffs->SetCustomData(Index, MakeArrayView(Data, 5), false);
	}
	Puffs->MarkRenderStateDirty();
}

const AFPSMissionSteam* AFPSMissionSteam::At(const UWorld* World, const FVector& Point)
{
	const AFPSMissionSteam* Best = nullptr;
	for (const TWeakObjectPtr<AFPSMissionSteam>& Weak : Steams)
	{
		const AFPSMissionSteam* Steam = Weak.Get();
		if (Steam && Steam->GetWorld() == World && Steam->Density > (Best ? Best->Density : 0.0f))
		{
			const FVector Local = Steam->GetActorTransform().InverseTransformPositionNoScale(Point).GetAbs();
			if (Local.X <= Steam->Extent.X && Local.Y <= Steam->Extent.Y && Local.Z <= Steam->Extent.Z)
			{
				Best = Steam;
			}
		}
	}
	return Best;
}

float AFPSMissionSteam::LengthInside(const FVector& A, const FVector& B) const
{
	const FVector From = GetActorTransform().InverseTransformPositionNoScale(A);
	const FVector Along = GetActorTransform().InverseTransformPositionNoScale(B) - From;
	double Enter = 0.0, Leave = 1.0;
	for (int32 Axis = 0; Axis < 3; ++Axis)
	{
		if (FMath::Abs(Along[Axis]) < 0.01)
		{
			if (FMath::Abs(From[Axis]) > Extent[Axis])
			{
				return 0.0f;
			}
			continue;
		}
		const double One = (-Extent[Axis] - From[Axis]) / Along[Axis], Two = (Extent[Axis] - From[Axis]) / Along[Axis];
		Enter = FMath::Max(Enter, FMath::Min(One, Two));
		Leave = FMath::Min(Leave, FMath::Max(One, Two));
	}
	return Leave > Enter ? (float)((Leave - Enter) * Along.Size()) : 0.0f;
}

bool AFPSMissionSteam::BlocksSight(const UWorld* World, const FVector& A, const FVector& B)
{
	constexpr float Opaque = 380.0f;  // cm of full steam
	float Total = 0.0f;
	for (const TWeakObjectPtr<AFPSMissionSteam>& Weak : Steams)
	{
		const AFPSMissionSteam* Steam = Weak.Get();
		if (Steam && Steam->GetWorld() == World && Steam->Density > 0.05f)
		{
			Total += Steam->LengthInside(A, B) * Steam->Density;
		}
	}
	return Total > Opaque;
}

// ------------------------------------------------------------------------------------------------------------ water

AFPSMissionWater::AFPSMissionWater()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Surface = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Surface"));
	Surface->SetupAttachment(RootComponent);
	Surface->SetMobility(EComponentMobility::Movable);
	Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Surface->SetCastShadow(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Flood(TEXT("/Game/NobleFermi/FX/M_FX_Flood.M_FX_Flood"));
	Surface->SetStaticMesh(Plane.Object);
	Surface->SetMaterial(0, Flood.Object);
}

void AFPSMissionWater::BeginPlay()
{
	Super::BeginPlay();
	Waters.Add(this);
	Surface->SetRelativeScale3D(FVector(Extent.X * 0.02f, Extent.Y * 0.02f, 1.0f));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(TEXT("Floats")) && It->GetRootComponent())
		{
			const FVector Local = GetActorTransform().InverseTransformPositionNoScale(It->GetActorLocation());
			if (FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) < 400.0f)
			{
				FFloater& Floater = Floaters.AddDefaulted_GetRef();
				Floater.Actor = *It;
				Floater.Rest = It->GetActorTransform();
				Floater.HalfHeight = It->GetComponentsBoundingBox(true).GetExtent().Z;
				Floater.Phase = FMath::FRandRange(0.0f, 10.0f);
				It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			}
		}
	}
}

void AFPSMissionWater::EndPlay(const EEndPlayReason::Type Reason)
{
	Waters.Remove(this);
	Super::EndPlay(Reason);
}

void AFPSMissionWater::OnMissionEvent(FName Event)
{
	for (const FFPSMissionWaterLevel& Level : Levels)
	{
		if (Level.Event == Event)
		{
			FromDepth = Depth;
			ToDepth = Level.Depth;
			ChangeSeconds = ChangeLeft = FMath::Max(0.1f, Level.Seconds);
		}
	}
}

float AFPSMissionWater::HeightAt(const FVector& Point) const
{
	const FVector Offset = Point - GetActorLocation();
	return GetActorLocation().Z + Depth + Offset.X * Slope.X + Offset.Y * Slope.Y;
}

void AFPSMissionWater::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (ChangeLeft > 0.0f)
	{
		ChangeLeft = FMath::Max(0.0f, ChangeLeft - DeltaSeconds);
		Depth = FMath::Lerp(FromDepth, ToDepth, 1.0f - ChangeLeft / ChangeSeconds);
	}
	const bool bShow = Depth > 0.5f;
	Surface->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	const FVector Up = Ship.IsValid() ? Ship->GetTrueUp() : FVector::UpVector;
	// A thin layer can't stand at an angle: it would lie on one side of the room only and show through the floor below.
	const float Share = LeanShare * FMath::Clamp(Depth / 90.0f, 0.0f, 1.0f);
	Slope = FVector2D(-Up.X / Up.Z, -Up.Y / Up.Z) * Share;
	const FVector Normal = FVector(-Slope.X, -Slope.Y, 1.0).GetSafeNormal();
	Surface->SetWorldLocationAndRotation(GetActorLocation() + FVector(0.0f, 0.0f, Depth), FQuat::FindBetweenNormals(FVector::UpVector, Normal) * GetActorQuat());

	const float Time = GetWorld()->GetTimeSeconds();
	for (const FFloater& Floater : Floaters)
	{
		if (AActor* Actor = Floater.Actor.Get())
		{
			const FVector Rest = Floater.Rest.GetLocation();
			const float Lift = HeightAt(Rest) - (Rest.Z + Floater.HalfHeight * 0.9f);
			if (Lift > 0.0f)
			{
				const float Loose = FMath::Clamp(Lift / 20.0f, 0.0f, 1.0f);
				const FVector Drift(FMath::Sin(Time * 0.21f + Floater.Phase) * 22.0f, FMath::Cos(Time * 0.17f + Floater.Phase * 2.0f) * 22.0f, FMath::Sin(Time * 1.3f + Floater.Phase) * 3.0f);
				const FRotator Bob(FMath::Sin(Time * 0.9f + Floater.Phase) * 6.0f, FMath::Sin(Time * 0.12f + Floater.Phase) * 35.0f, FMath::Cos(Time * 0.75f + Floater.Phase) * 7.0f);
				Actor->SetActorLocationAndRotation(Rest + FVector(0.0f, 0.0f, Lift) + Drift * Loose, (Bob * Loose).Quaternion() * Floater.Rest.GetRotation());
			}
		}
	}
}

float AFPSMissionWater::DepthAt(const UWorld* World, const FVector& Point)
{
	float Deepest = 0.0f;
	for (const TWeakObjectPtr<AFPSMissionWater>& Weak : Waters)
	{
		const AFPSMissionWater* Water = Weak.Get();
		if (!Water || Water->GetWorld() != World || Water->Depth < 0.5f)
		{
			continue;
		}
		const FVector Local = Water->GetActorTransform().InverseTransformPositionNoScale(Point);
		if (FMath::Abs(Local.X) <= Water->Extent.X && FMath::Abs(Local.Y) <= Water->Extent.Y && Local.Z > -60.0f)
		{
			Deepest = FMath::Max(Deepest, Water->HeightAt(Point) - (float)Point.Z);
		}
	}
	return Deepest;
}

float AFPSMissionWater::WadeSpeed(const UWorld* World, const FVector& Feet)
{
	if (Waters.Num() == 0)
	{
		return 1.0f;
	}
	return FMath::GetMappedRangeValueClamped(FVector2f(12.0f, 120.0f), FVector2f(1.0f, 0.45f), DepthAt(World, Feet));
}

// ------------------------------------------------------------------------------------------------------------ sound

AFPSMissionSound::AFPSMissionSound()
{
	PrimaryActorTick.bCanEverTick = true;
	Audio = CreateDefaultSubobject<UAudioComponent>(TEXT("Audio"));
	Audio->bAutoActivate = false;
	SetRootComponent(Audio);
}

void AFPSMissionSound::BeginPlay()
{
	Super::BeginPlay();
	if (!Sound)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Mission] %s has no sound"), *GetActorNameOrLabel());
		return;
	}
	Audio->SetSound(Sound);
	Audio->SetPitchMultiplier(Pitch);
	Audio->bAllowSpatialization = Radius > 0.0f;
	if (Radius > 0.0f)
	{
		FSoundAttenuationSettings Falloff;
		Falloff.bAttenuate = true;
		Falloff.bSpatialize = true;
		Falloff.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Falloff.AttenuationShapeExtents = FVector(Radius * 0.08f);
		Falloff.FalloffDistance = Radius;
		Audio->bOverrideAttenuation = true;
		Audio->SetAttenuationOverrides(Falloff);
	}
	Audio->SetLowPassFilterEnabled(true);
	Audio->SetLowPassFilterFrequency(20000.0f);
	if (StartEvent.IsNone())
	{
		Audio->FadeIn(FadeSeconds, 1.0f, FMath::FRandRange(0.0f, 3.0f));
	}
}

void AFPSMissionSound::OnMissionEvent(FName Event)
{
	if (!Sound || Event.IsNone())
	{
		return;
	}
	if (Event == StartEvent)
	{
		Audio->FadeIn(FadeSeconds, 1.0f);
	}
	else if (Event == StopEvent)
	{
		Audio->FadeOut(FMath::Max(0.05f, FadeSeconds), 0.0f);
	}
}

float AFPSMissionSound::GetLoudness() const
{
	return Audio->IsPlaying() ? Volume * (1.0f - Muffle) : 0.0f;
}

void AFPSMissionSound::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FVector Ear;
	if (!Audio->IsPlaying() || !GetViewer(this, Ear))
	{
		return;
	}
	float Through = 1.0f;
	if (!bIgnoreWalls)
	{
		const AFPSMissionRoom* Here = AFPSMissionRoom::At(GetWorld(), Ear);
		const AFPSMissionRoom* There = AFPSMissionRoom::At(GetWorld(), GetActorLocation());
		if (Here != There)
		{
			const float Walls = FMath::Min(Here ? Here->ThroughWalls : 1.0f, There ? There->ThroughWalls : 1.0f);
			Through = FMath::Lerp(Walls, 1.0f, 0.75f * AFPSMissionDoor::OpenNear(GetWorld(), Ear, false));
		}
	}
	const float Goal = 1.0f - Through;
	Muffle = bFirst ? Goal : FMath::FInterpTo(Muffle, Goal, DeltaSeconds, 4.0f);
	bFirst = false;
	Audio->SetVolumeMultiplier(Volume * (1.0f - Muffle));
	// Steel takes the treble out first.
	Audio->SetLowPassFilterFrequency(20000.0f * FMath::Pow(0.02f, FMath::Clamp(Muffle * 1.3f, 0.0f, 1.0f)));
}

// ------------------------------------------------------------------------------------------------------- rolling ship

AFPSMissionShipMotion::AFPSMissionShipMotion()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

const AFPSMissionShipMotion* AFPSMissionShipMotion::Get(const UWorld* World)
{
	return Ship.IsValid() && Ship->GetWorld() == World ? Ship.Get() : nullptr;
}

void AFPSMissionShipMotion::BeginPlay()
{
	Super::BeginPlay();
	Ship = this;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		const bool bSways = It->ActorHasTag(TEXT("Sway")), bSlides = It->ActorHasTag(TEXT("Slides")), bHorizon = It->ActorHasTag(TEXT("Horizon"));
		if ((!bSways && !bSlides && !bHorizon) || !It->GetRootComponent())
		{
			continue;
		}
		It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
		FLoose Loose;
		Loose.Actor = *It;
		Loose.Rest = It->GetActorTransform();
		Loose.Tempo = FMath::FRandRange(0.85f, 1.2f);
		if (bSways)
		{
			const FBox Box = It->GetComponentsBoundingBox(true);
			Loose.Pivot = FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z);
			Swaying.Add(Loose);
		}
		else if (bSlides)
		{
			Sliding.Add(Loose);
		}
		else
		{
			Loose.Pivot = GetActorLocation();
			Horizon.Add(Loose);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("[Mission] ship motion: %d things sway, %d slide, %d tilt with the horizon"), Swaying.Num(), Sliding.Num(), Horizon.Num());
}

void AFPSMissionShipMotion::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Ship == this)
	{
		Ship.Reset();
	}
	Super::EndPlay(Reason);
}

void AFPSMissionShipMotion::OnMissionEvent(FName Event)
{
	for (const FFPSMissionShipChange& Change : Changes)
	{
		if (Change.Event == Event)
		{
			ListFrom = List;
			ListTo = FVector2D(Change.ListRoll, Change.ListPitch);
			RollFrom = Roll;
			RollTo = Change.Roll;
			ChangeSeconds = ChangeLeft = FMath::Max(0.1f, Change.Seconds);
		}
	}
}

FQuat AFPSMissionShipMotion::Upright(const FVector2D& Degrees) const
{
	const FQuat Bow = FRotator(0.0f, GetActorRotation().Yaw, 0.0f).Quaternion();
	return Bow * FRotator(-Degrees.Y, 0.0f, Degrees.X).Quaternion().Inverse() * Bow.Inverse();
}

FVector AFPSMissionShipMotion::GetTrueUp() const
{
	return Upright(Lean).RotateVector(FVector::UpVector);
}

void AFPSMissionShipMotion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Time += DeltaSeconds;
	if (ChangeLeft > 0.0f)
	{
		ChangeLeft = FMath::Max(0.0f, ChangeLeft - DeltaSeconds);
		const float T = Ease(1.0f - ChangeLeft / ChangeSeconds);
		List = FMath::Lerp(ListFrom, ListTo, T);
		Roll = FMath::Lerp(RollFrom, RollTo, T);
	}
	// Two swells that don't line up, so it never quite repeats.
	const float Turn = 2.0f * PI * Time / FMath::Max(1.0f, Period);
	Lean.X = List.X + Roll * (0.78f * FMath::Sin(Turn) + 0.30f * FMath::Sin(Turn * 0.59f + 1.3f));
	Lean.Y = List.Y + Pitch * (0.80f * FMath::Sin(Turn * 1.31f + 0.7f) + 0.25f * FMath::Sin(Turn * 0.47f));

	if (!bCamera)
	{
		if (APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			Camera->AddNewCameraModifier(UFPSShipCameraModifier::StaticClass());
			bCamera = true;
		}
	}

	const float Step = FMath::Min(DeltaSeconds, 0.05f);
	for (FLoose& Loose : Swaying)
	{
		if (AActor* Actor = Loose.Actor.Get())
		{
			// A pendulum: it follows the ship late and swings on a little.
			const float Stiff = FMath::Square(2.6f * Loose.Tempo);
			Loose.Speed += ((Lean - Loose.Angle) * Stiff - Loose.Speed * 0.9f) * Step;
			Loose.Angle += Loose.Speed * Step;
			const FQuat Hang = Upright(Loose.Angle);
			Actor->SetActorLocationAndRotation(Loose.Pivot + Hang.RotateVector(Loose.Rest.GetLocation() - Loose.Pivot), Hang * Loose.Rest.GetRotation());
		}
	}
	const FVector Up = GetTrueUp();
	for (FLoose& Loose : Sliding)
	{
		if (AActor* Actor = Loose.Actor.Get())
		{
			constexpr float Reach = 14.0f, Grip = 0.035f;
			const FVector2D Down(-Up.X, -Up.Y);
			if (Down.Size() > Grip || !Loose.Speed.IsNearlyZero(1.0))
			{
				Loose.Speed += (Down * 700.0f - Loose.Speed * 2.5f) * Step;
				Loose.Angle += Loose.Speed * Step;
				if (Loose.Angle.Size() > Reach)
				{
					Loose.Angle = Loose.Angle.GetSafeNormal() * Reach;
					Loose.Speed = FVector2D::ZeroVector;
				}
				Actor->SetActorLocation(Loose.Rest.GetLocation() + FVector(Loose.Angle.X, Loose.Angle.Y, 0.0));
			}
		}
	}
	const FQuat Sea = Upright(Lean);
	for (const FLoose& Loose : Horizon)
	{
		if (AActor* Actor = Loose.Actor.Get())
		{
			Actor->SetActorLocationAndRotation(Loose.Pivot + Sea.RotateVector(Loose.Rest.GetLocation() - Loose.Pivot), Sea * Loose.Rest.GetRotation());
		}
	}

	// The steel complains where a roll turns round.
	const float RollSpeed = Lean.X - LastRoll;
	CreakCooldown -= DeltaSeconds;
	FVector Ear;
	if (RollSpeed * LastRollSpeed < 0.0f && CreakCooldown <= 0.0f && Creaks.Num() > 0 && GetViewer(this, Ear) && AFPSMissionRoom::At(GetWorld(), Ear))
	{
		CreakCooldown = FMath::FRandRange(2.0f, 7.0f);
		const FVector Around = FRotator(0.0f, FMath::FRandRange(0.0f, 360.0f), 0.0f).Vector() * 700.0f + FVector(0.0f, 0.0f, FMath::FRandRange(-100.0f, 300.0f));
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, Creaks[FMath::RandRange(0, Creaks.Num() - 1)], Ear + Around,
			FMath::FRandRange(0.35f, 0.7f), 400.0f, 4000.0f, FMath::FRandRange(0.8f, 1.1f));
	}
	LastRoll = Lean.X;
	LastRollSpeed = RollSpeed;
}

bool UFPSShipCameraModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	const AFPSMissionShipMotion* Motion = AFPSMissionShipMotion::Get(GetWorld());
	if (Motion && UFPSGraphicsOptions::IsWanted(EFPSGraphicsOption::ShipRoll))
	{
		const FVector Right = FRotationMatrix(FRotator(InOutPOV.Rotation.Pitch, InOutPOV.Rotation.Yaw, 0.0f)).GetUnitAxis(EAxis::Y);
		InOutPOV.Rotation.Roll += FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(FVector::DotProduct(Motion->GetTrueUp(), Right), -1.0, 1.0))) * Motion->CameraShare;
	}
	return false;
}
