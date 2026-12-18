#include "Mission/FPSMissionHelicopter.h"

#include "Audio/FPSAudioSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSBallisticTracer.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSShotEffects.h"
#include "Components/AudioComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Mission/FPSCompanion.h"
#include "Mission/FPSGuardBrainComponent.h"
#include "Mission/FPSMissionPlayerComponent.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"
#include "Weapons/FPSWeaponBase.h"

namespace Helicopter
{
	constexpr float LampAngle = 7.0f;       // half the width of the light
	constexpr float InTheOpen = 0.22f;      // how fast it finds you outside the light, next to 1 in it
	constexpr float Wander = 680.0f;        // how far next to you the light searches
	constexpr float LampSpeed = 620.0f;     // cm/s over the ground
	constexpr float Standoff = 1500.0f;     // it circles at this distance from what it looks at
	constexpr int32 BurstBullets = 11;
	constexpr float BulletEvery = 0.095f;
	constexpr float BurstRest = 2.6f;
	constexpr float Spread = 1.5f;          // degrees
	constexpr float CallRadius = 3000.0f;
	constexpr float NoiseRadius = 11000.0f;
	constexpr float Remembers = 7.0f;       // seconds around the place where it saw you last
}

AFPSMissionHelicopter::AFPSMissionHelicopter()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	RootComponent->SetMobility(EComponentMobility::Movable);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCastShadow(false);
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BeamLook(TEXT("/Game/NobleFermi/FX/M_FX_Beam.M_FX_Beam"));
	Rotor = CreateDefaultSubobject<USceneComponent>(TEXT("Rotor"));
	Rotor->SetupAttachment(RootComponent);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Blade = CreateDefaultSubobject<UStaticMeshComponent>(Index == 0 ? TEXT("Blade0") : TEXT("Blade1"));
		Blade->SetupAttachment(Rotor);
		Blade->SetMobility(EComponentMobility::Movable);
		Blade->SetStaticMesh(Cube.Object);
		Blade->SetRelativeScale3D(FVector(17.6f, 0.42f, 0.05f));
		Blade->SetRelativeRotation(FRotator(0.0f, 90.0f * Index, 0.0f));
		Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Blade->SetCastShadow(false);
	}

	Light = CreateDefaultSubobject<USpotLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetUsingAbsoluteRotation(true);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(9000.0f);
	Light->SetLightColor(FLinearColor(0.95f, 0.97f, 1.0f));
	Light->SetInnerConeAngle(Helicopter::LampAngle * 0.6f);
	Light->SetOuterConeAngle(Helicopter::LampAngle);
	Light->SetAttenuationRadius(6000.0f);
	Light->SetCastShadows(false);
	Light->SetVolumetricScatteringIntensity(4.0f);
	Light->SetVisibility(false);

	Beam = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	Beam->SetupAttachment(Light);
	Beam->SetMobility(EComponentMobility::Movable);
	Beam->SetStaticMesh(Cone.Object);
	Beam->SetMaterial(0, BeamLook.Object);
	Beam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beam->SetCastShadow(false);
	Beam->SetVisibility(false);

	Noise = CreateDefaultSubobject<UAudioComponent>(TEXT("Noise"));
	Noise->SetupAttachment(RootComponent);
	Noise->bAutoActivate = false;
}

void AFPSMissionHelicopter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSMissionHelicopter, LookAt);
	DOREPLIFETIME(AFPSMissionHelicopter, SureStep);
	DOREPLIFETIME(AFPSMissionHelicopter, bLampOn);
}

void AFPSMissionHelicopter::SetLook(UStaticMesh* Model, float Front, UMaterialInterface* BladeMaterial)
{
	Modify();
	USceneComponent* const Parts[] = { Body.Get(), Rotor.Get(), Light.Get() };
	for (USceneComponent* Part : Parts)
	{
		Part->Modify();
	}
	Body->SetStaticMesh(Model);
	const FRotator Turn(0.0f, -Front, 0.0f);
	Body->SetRelativeRotation(Turn);
	if (Model)
	{
		const FBox Box = Model->GetBoundingBox();
		Body->SetRelativeLocation(Turn.RotateVector(-Box.GetCenter()));
		Rotor->SetRelativeLocation(FVector(0.0, 0.0, Box.GetExtent().Z - 60.0));
		Light->SetRelativeLocation(FVector(Box.GetExtent().X * 0.55, 0.0, -Box.GetExtent().Z * 0.75));
	}
	TArray<USceneComponent*> Blades;
	Rotor->GetChildrenComponents(false, Blades);
	for (USceneComponent* Part : Blades)
	{
		if (UStaticMeshComponent* Blade = Cast<UStaticMeshComponent>(Part); Blade && BladeMaterial)
		{
			Blade->Modify();
			Blade->SetMaterial(0, BladeMaterial);
		}
	}
}

void AFPSMissionHelicopter::BeginPlay()
{
	Super::BeginPlay();
	SetActorHiddenInGame(true);  // until its first event
	SetActorEnableCollision(false);
	GunSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Weapons/Fire/A_Carbine_556_Single_Shot.A_Carbine_556_Single_Shot"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (RotorLoop)
	{
		FSoundAttenuationSettings Falloff;
		Falloff.bAttenuate = true;
		Falloff.bSpatialize = true;
		Falloff.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		Falloff.AttenuationShapeExtents = FVector(900.0f);
		Falloff.FalloffDistance = Helicopter::NoiseRadius;
		Noise->SetSound(RotorLoop);
		Noise->bOverrideAttenuation = true;
		Noise->SetAttenuationOverrides(Falloff);
	}
	if (UMaterialInstanceDynamic* BeamMaterial = Beam->GetMaterial(0) ? Beam->CreateDynamicMaterialInstance(0) : nullptr)
	{
		BeamMaterial->SetScalarParameterValue(TEXT("Ball"), 0.0f);
	}
}

float AFPSMissionHelicopter::GetDetection(const UWorld* World)
{
	float Most = 0.0f;
	for (TActorIterator<AFPSMissionHelicopter> It(World); It; ++It)
	{
		Most = FMath::Max(Most, It->SureStep / 100.0f);
	}
	return Most;
}

void AFPSMissionHelicopter::OnMissionEvent(FName Event)
{
	if (Event.IsNone())
	{
		return;
	}
	if (Event == LeaveEvent)
	{
		LeavingFor = EventAge;
	}
	for (int32 Index = 0; Index < Stations.Num(); ++Index)
	{
		if (Stations[Index].Event != Event || Stations[Index].Points.Num() == 0)
		{
			continue;
		}
		if (Station < 0)
		{
			SetActorHiddenInGame(false);
			SetActorEnableCollision(true);
			Noise->FadeIn(1.5f);
		}
		if (HasAuthority() && EventAge > 5.0f)
		{
			SetActorLocation(Stations[Index].Points[0]);  // a saved checkpoint: it is there already
		}
		Station = Index;
		Point = 0;
		PointTimer = 0.0f;
		UE_LOG(LogTemp, Log, TEXT("[Mission] %s: station %d"), *GetActorNameOrLabel(), Station);
	}
}

// ---------------------------------------------------------------------------------------------------------- server

AFPSCharacter* AFPSMissionHelicopter::PickTarget() const
{
	AFPSCharacter* Best = nullptr;
	float BestScore = Sight;
	auto Consider = [&](AFPSCharacter* Person, float Weight)
	{
		if (!Person || Person->IsDead())
		{
			return;
		}
		const float Score = FVector::Dist(Person->GetActorLocation(), GetActorLocation()) * Weight * (Person == Target.Get() ? 0.8f : 1.0f);
		if (Score < BestScore)
		{
			Best = Person;
			BestScore = Score;
		}
	};
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		Consider(It->IsValid() ? Cast<AFPSCharacter>((*It)->GetPawn()) : nullptr, 1.0f);
	}
	if (const UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld()); Other && Other->IsAlong() && !Other->IsDown())
	{
		Consider(Other->GetPerson(), 1.5f);  // it came for him, but whoever shoots goes first
	}
	return Best;
}

bool AFPSMissionHelicopter::CanSee(const AFPSCharacter& Person) const
{
	const FVector From = Light->GetComponentLocation(), Chest = Person.GetActorLocation() + FVector(0.0f, 0.0f, 20.0f);
	if (FVector::Dist(From, Chest) > Sight || AFPSMissionSteam::BlocksSight(GetWorld(), From, Chest))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HelicopterSight), false, this);
	Params.AddIgnoredActor(&Person);
	Params.AddIgnoredActor(Person.GetCurrentWeapon());
	return !GetWorld()->LineTraceTestByChannel(From, Chest, ECC_Visibility, Params);
}

void AFPSMissionHelicopter::Fly(float DeltaSeconds)
{
	const FFPSHelicopterStation& Now = Stations[Station];
	const FVector Here = GetActorLocation();
	FVector Goal = Now.Points[Point % Now.Points.Num()];
	const bool bBusy = Now.bHunts && Unseen < Helicopter::Remembers && !LastSeen.IsZero();
	if (LeavingFor >= 0.0f)
	{
		const FVector Away = Flight.Size2D() > 50.0 ? Flight.GetSafeNormal2D() : GetActorForwardVector().GetSafeNormal2D();
		Goal = Here + Away * 6000.0f + FVector(0.0f, 0.0f, 900.0f);
	}
	else if (bBusy)
	{
		// Circles around the place where it saw you, at the height of this station.
		FVector Out = (Here - LastSeen).GetSafeNormal2D();
		Out = Out.IsNearlyZero() ? FVector::ForwardVector : Out;
		Goal = LastSeen + Out.RotateAngleAxis(28.0f, FVector::UpVector) * Helicopter::Standoff;
		Goal.Z = Now.Points[0].Z;
	}
	else if (FVector::Dist2D(Goal, Here) < 350.0f)
	{
		PointTimer += DeltaSeconds;
		if (PointTimer > (Now.bHunts ? 3.0f : 0.0f))
		{
			PointTimer = 0.0f;
			++Point;
		}
	}
	const FVector Wanted = ((Goal - Here) * 0.7f).GetClampedToMaxSize(bBusy ? Speed * 0.6f : Speed);
	Flight = FMath::VInterpTo(Flight, Wanted, DeltaSeconds, 0.9f);

	// Nose where it goes, or where it looks; it leans into both.
	const FVector Nose = Now.bHunts && LeavingFor < 0.0f ? FVector(LookAt) - Here : Flight;
	const float Yaw = Nose.Size2D() > 60.0 ? Nose.Rotation().Yaw : GetActorRotation().Yaw;
	const FVector Local = FRotator(0.0f, GetActorRotation().Yaw, 0.0f).UnrotateVector(Flight);
	const FRotator Pose(FMath::Clamp(-Local.X * 0.010, -13.0, 10.0), Yaw, FMath::Clamp(Local.Y * 0.0115, -15.0, 15.0));
	SetActorLocationAndRotation(Here + Flight * DeltaSeconds, FMath::RInterpTo(GetActorRotation(), Pose, DeltaSeconds, 1.1f));
}

void AFPSMissionHelicopter::Spot(const AFPSCharacter& Person)
{
	bSpotted = true;
	BurstTimer = 0.9f;  // a moment to run
	BulletsLeft = 0;
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s has found %s"), *GetActorNameOrLabel(), *Person.GetName());
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		UFPSGuardBrainComponent* Brain = It->FindComponentByClass<UFPSGuardBrainComponent>();
		if (Brain && !It->IsDead() && FVector::Dist(It->GetActorLocation(), Person.GetActorLocation()) < Helicopter::CallRadius)
		{
			Brain->Alert(Person.GetActorLocation(), true);
		}
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Player = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (UFPSMissionPlayerComponent* Own = Player ? Player->FindComponentByClass<UFPSMissionPlayerComponent>() : nullptr)
		{
			Own->ShowToast(TEXT("THE HELICOPTER HAS YOU  //  GET OUT OF ITS SIGHT"));
		}
	}
}

void AFPSMissionHelicopter::Look(float DeltaSeconds)
{
	bLampOn = Stations[Station].bHunts && LeavingFor < 0.0f;
	if (!bLampOn)
	{
		Sure = 0.0f;
		SureStep = 0;
		bSpotted = bSees = false;
		return;
	}
	LookTimer -= DeltaSeconds;
	if (LookTimer <= 0.0f)
	{
		constexpr float Interval = 0.12f;
		LookTimer = Interval;
		Target = PickTarget();
		const AFPSCharacter* Person = Target.Get();
		bSees = Person && CanSee(*Person);
		float Found = -0.16f;
		if (bSees)
		{
			const FVector Lamp = Light->GetComponentLocation();
			const double Along = FVector::DotProduct((FVector(LookAt) - Lamp).GetSafeNormal(), (Person->GetActorLocation() - Lamp).GetSafeNormal());
			const bool bInLight = Along > FMath::Cos(FMath::DegreesToRadians(Helicopter::LampAngle));
			Found = (bInLight ? 1.0f : Helicopter::InTheOpen * (Person->IsCrouched() ? 0.4f : 1.0f)) / FMath::Max(0.1f, Patience);
		}
		Sure = FMath::Clamp(Sure + Found * Interval, 0.0f, 1.0f);
	}
	const AFPSCharacter* Person = Target.Get();
	if (Person && bSees && (bSpotted || Sure > 0.5f))
	{
		LastSeen = Person->GetActorLocation();
		Unseen = 0.0f;
	}
	else
	{
		Unseen += DeltaSeconds;
	}
	if (!bSpotted && Sure >= 1.0f && Person)
	{
		Spot(*Person);
	}
	else if (bSpotted && Unseen > LosesAfter)
	{
		bSpotted = false;
		Sure = 0.45f;
	}
	SureStep = (uint8)FMath::RoundToInt((bSpotted ? 1.0f : FMath::Min(Sure, 0.99f)) * 100.0f);

	// The light: on you, or feeling around somewhere near.
	const FVector Below = GetActorLocation() - FVector(0.0f, 0.0f, 1200.0f);
	const bool bRemembers = Unseen < Helicopter::Remembers && !LastSeen.IsZero();
	FVector Wanted = bRemembers ? LastSeen : Person ? Person->GetActorLocation() : Below;
	if (!bSpotted)
	{
		const float Time = GetWorld()->GetTimeSeconds();
		Wanted += FVector(FMath::Sin(Time * 0.53f) + 0.4f * FMath::Sin(Time * 1.31f), FMath::Cos(Time * 0.41f) + 0.4f * FMath::Cos(Time * 1.13f), 0.0f) * Helicopter::Wander;
	}
	LookAt = LookAt.IsZero() ? Below : FMath::VInterpConstantTo(FVector(LookAt), Wanted, DeltaSeconds, Helicopter::LampSpeed * (bSpotted ? 2.5f : 1.0f));
}

void AFPSMissionHelicopter::Shoot(float DeltaSeconds)
{
	const AFPSCharacter* Person = Target.Get();
	if (!bSpotted || !Person || Person->IsDead())
	{
		BulletsLeft = 0;
		return;
	}
	BurstTimer -= DeltaSeconds;
	if (BurstTimer > 0.0f)
	{
		return;
	}
	if (BulletsLeft <= 0)
	{
		if (!bSees)
		{
			return;  // not through a roof
		}
		BulletsLeft = Helicopter::BurstBullets;
	}
	--BulletsLeft;
	BurstTimer = BulletsLeft > 0 ? Helicopter::BulletEvery : Helicopter::BurstRest * FMath::FRandRange(0.8f, 1.25f);

	// From the door on the side where you are.
	const FVector Chest = LastSeen + FVector(0.0f, 0.0f, 20.0f);
	const FVector Right = GetActorRightVector();
	const FVector From = GetActorLocation() + Right * (FVector::DotProduct(Chest - GetActorLocation(), Right) > 0.0 ? 190.0 : -190.0) - FVector(0.0f, 0.0f, 120.0f);
	const FVector End = From + FMath::VRandCone((Chest - From).GetSafeNormal(), FMath::DegreesToRadians(Helicopter::Spread)) * Sight * 1.5f;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HelicopterGun), false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, From, End, ECC_Visibility, Params);
	const AFPSCharacter* Struck = bHit ? Cast<AFPSCharacter>(Hit.GetActor()) : nullptr;
	if (Struck && !Struck->FindComponentByClass<UFPSGuardBrainComponent>())
	{
		Struck->GetHealthComponent()->ApplyDamage(Damage, this, Hit);
	}
	MulticastShot(From, bHit ? FVector(Hit.ImpactPoint) : End, Struck != nullptr);
}

// -------------------------------------------------------------------------------------------------------- every PC

void AFPSMissionHelicopter::MulticastShot_Implementation(FVector_NetQuantize From, FVector_NetQuantize To, bool bHitPerson)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FVector Start = From, End = To;
	if (AFPSBallisticTracer* Tracer = GetWorld()->SpawnActor<AFPSBallisticTracer>(AFPSBallisticTracer::StaticClass(), Start, (End - Start).Rotation()))
	{
		Tracer->InitializeTracer(Start, End, false, false);
	}
	if (UFPSShotEffects* Effects = bHitPerson ? nullptr : UFPSShotEffects::Get(this))
	{
		Effects->ImpactAt(Start, End, this);
	}
	if (GunSound)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, GunSound, Start, 0.95f, 900.0f, 12000.0f, FMath::FRandRange(0.78f, 0.84f));
	}
}

void AFPSMissionHelicopter::Show(float DeltaSeconds)
{
	Rotor->AddLocalRotation(FRotator(0.0f, FMath::Fmod(1130.0f * DeltaSeconds, 360.0f), 0.0f));
	if (Light->IsVisible() != bLampOn)
	{
		Light->SetVisibility(bLampOn);
		Beam->SetVisibility(bLampOn);
	}
	if (!bLampOn)
	{
		return;
	}
	ShownLookAt = HasAuthority() || ShownLookAt.IsZero() ? FVector(LookAt) : FMath::VInterpTo(ShownLookAt, FVector(LookAt), DeltaSeconds, 8.0f);
	const FVector Along = ShownLookAt - Light->GetComponentLocation();
	Light->SetWorldRotation(Along.Rotation());
	// The engine's cone is 100 cm high with its point up; that point goes to the lamp.
	const float Length = FMath::Clamp((float)Along.Size(), 400.0f, 4500.0f);
	const float Wide = 2.0f * Length * FMath::Tan(FMath::DegreesToRadians(Helicopter::LampAngle * 0.8f));
	Beam->SetRelativeScale3D(FVector(Wide, Wide, Length) * 0.01f);
	Beam->SetRelativeLocationAndRotation(FVector(Length * 0.5f, 0.0f, 0.0f), FRotator(90.0f, 0.0f, 0.0f));
}

void AFPSMissionHelicopter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Station < 0 || IsHidden())
	{
		return;
	}
	if (HasAuthority())
	{
		Look(DeltaSeconds);
		Fly(FMath::Min(DeltaSeconds, 0.1f));
		Shoot(DeltaSeconds);
	}
	Show(DeltaSeconds);
	if (LeavingFor >= 0.0f)
	{
		LeavingFor += DeltaSeconds;
		if (LeavingFor > 14.0f)
		{
			Noise->FadeOut(2.0f, 0.0f);
			SetActorHiddenInGame(true);
			SetActorEnableCollision(false);
		}
	}
}
