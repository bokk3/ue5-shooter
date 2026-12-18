#include "Mission/FPSCompanion.h"

#include "Character/FPSCharacter.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Mission/FPSMissionGameMode.h"
#include "Mission/FPSMissionPlayerComponent.h"
#include "Net/UnrealNetwork.h"

namespace Companion
{
	constexpr float CrumbEvery = 70.0f;
	constexpr int32 MaxCrumbs = 500;
	constexpr float StopAt = 230.0f;       // this close to the leader he stands still
	constexpr float GoAt = 340.0f;         // and from here he walks on
	constexpr float SprintAt = 620.0f;
	constexpr float ComesAnyway = 3800.0f; // told to wait, but you left him behind
	constexpr float FarBehind = 3200.0f;   // too far: he turns up nearer, when nobody is looking
	constexpr float StuckAfter = 1.6f;
	constexpr float DuckHearing = 1900.0f;
	constexpr float DuckSeconds = 2.4f;
	constexpr float HelpSeconds = 3.0f;
	constexpr float RecoverAfter = 4.0f;
	constexpr float RecoverPerSecond = 22.0f;
}

UFPSCompanionComponent::UFPSCompanionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UFPSCompanionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSCompanionComponent, State);
	DOREPLIFETIME(UFPSCompanionComponent, CompanionName);
	DOREPLIFETIME(UFPSCompanionComponent, SecondsLeft);
	DOREPLIFETIME(UFPSCompanionComponent, HelpStep);
}

UFPSCompanionComponent* UFPSCompanionComponent::Find(const UWorld* World)
{
	static TWeakObjectPtr<UFPSCompanionComponent> Last;
	static TWeakObjectPtr<const UWorld> SearchedIn;
	static double NextSearch = 0.0;
	if (UFPSCompanionComponent* Known = Last.Get(); Known && Known->GetWorld() == World)
	{
		return Known;
	}
	if (!World || (SearchedIn.Get() == World && World->GetRealTimeSeconds() < NextSearch))
	{
		return nullptr;  // asked for several times a frame, and most missions have nobody
	}
	SearchedIn = World;
	NextSearch = World->GetRealTimeSeconds() + 0.5;
	for (TActorIterator<AFPSCharacter> It(World); It; ++It)
	{
		if (UFPSCompanionComponent* Found = It->FindComponentByClass<UFPSCompanionComponent>())
		{
			Last = Found;
			return Found;
		}
	}
	return nullptr;
}

AFPSCharacter* UFPSCompanionComponent::GetPerson() const
{
	return Cast<AFPSCharacter>(GetOwner());
}

void UFPSCompanionComponent::Setup(const AFPSMissionCompanion& Place)
{
	CompanionName = Place.CompanionName;
	MaxStrength = Strength = Place.Strength;
	BleedSeconds = Place.BleedSeconds;
}

void UFPSCompanionComponent::BeginPlay()
{
	Super::BeginPlay();
	AFPSCharacter* Person = GetPerson();
	if (!Person)
	{
		return;
	}
	// Everybody walks through him; bullets do not.
	Person->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	if (!Person->HasAuthority())
	{
		return;
	}
	if (UFPSHealthComponent* Health = Person->GetHealthComponent())
	{
		Health->OnDamageTaken.AddDynamic(this, &UFPSCompanionComponent::HandleDamage);
	}
	if (UFPSRadarSubsystem* Radar = GetWorld()->GetSubsystem<UFPSRadarSubsystem>())
	{
		Radar->OnRadarPingAdded.AddDynamic(this, &UFPSCompanionComponent::HandlePing);
	}
}

void UFPSCompanionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UFPSRadarSubsystem* Radar = GetWorld() ? GetWorld()->GetSubsystem<UFPSRadarSubsystem>() : nullptr)
	{
		Radar->OnRadarPingAdded.RemoveDynamic(this, &UFPSCompanionComponent::HandlePing);
	}
	Super::EndPlay(Reason);
}

// ------------------------------------------------------------------------------------------------------------ state

void UFPSCompanionComponent::SetState(EFPSCompanionState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	OnRep_State();
	UE_LOG(LogTemp, Log, TEXT("[Mission] %s: %s at %s"), *CompanionName, *UEnum::GetValueAsString(State), *GetOwner()->GetActorLocation().ToCompactString());
}

void UFPSCompanionComponent::OnRep_State()
{
	AFPSCharacter* Person = GetPerson();
	if (!Person)
	{
		return;
	}
	if (IsDown() != bLying)
	{
		bLying = IsDown();
		if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Person))
		{
			if (bLying)
			{
				Anim->PlayDeath(FVector::ZeroVector);
			}
			else
			{
				Anim->StopAllMontages(0.6f);
			}
		}
	}
	if (State == EFPSCompanionState::Safe)
	{
		Person->SetActorHiddenInGame(true);
		Person->SetActorEnableCollision(false);
	}
}

void UFPSCompanionComponent::Join(AFPSCharacter* NewLeader)
{
	Leader = NewLeader;
	Crumbs.Reset();
	SetState(EFPSCompanionState::Following);
	if (NewLeader && !IsNear(NewLeader->GetActorLocation(), 1500.0f))
	{
		BringTo(NewLeader);  // a saved checkpoint further on
	}
}

void UFPSCompanionComponent::SetSafe()
{
	SetState(EFPSCompanionState::Safe);
}

void UFPSCompanionComponent::Call(AFPSCharacter* By)
{
	if (!By || (State != EFPSCompanionState::Following && State != EFPSCompanionState::Waiting))
	{
		return;
	}
	if (State == EFPSCompanionState::Following && Leader.Get() == By)
	{
		SetState(EFPSCompanionState::Waiting);
		return;
	}
	if (Leader.Get() != By)
	{
		Leader = By;
		Crumbs.Reset();
	}
	SetState(EFPSCompanionState::Following);
}

void UFPSCompanionComponent::BringTo(AFPSCharacter* Player)
{
	AFPSCharacter* Person = GetPerson();
	if (!Person || !Player || !IsAlong())
	{
		return;
	}
	Leader = Player;
	Crumbs.Reset();
	Strength = MaxStrength;
	Bleeding = Helped = DuckLeft = StuckTimer = 0.0f;
	SecondsLeft = HelpStep = 0;
	SetState(EFPSCompanionState::Following);
	const FRotator Facing(0.0f, Player->GetActorRotation().Yaw, 0.0f);
	for (const FVector& Beside : { FVector(-140.0f, 90.0f, 0.0f), FVector(-140.0f, -90.0f, 0.0f), FVector(-60.0f, 0.0f, 0.0f), FVector(0.0f, 0.0f, 0.0f) })
	{
		if (Person->TeleportTo(Player->GetActorLocation() + Facing.RotateVector(Beside), Facing))
		{
			break;
		}
	}
}

bool UFPSCompanionComponent::IsNear(const FVector& Point, float Radius) const
{
	return FVector::Dist(GetOwner()->GetActorLocation(), Point) < Radius;
}

bool UFPSCompanionComponent::CanBeHelpedBy(const AFPSCharacter* Player) const
{
	return IsDown() && Player && !Player->IsDead() && IsNear(Player->GetActorLocation(), HelpRange);
}

FString UFPSCompanionComponent::GetStatus() const
{
	switch (State)
	{
	case EFPSCompanionState::Down: return FString::Printf(TEXT("%s IS DOWN  //  %d"), *CompanionName, SecondsLeft);
	case EFPSCompanionState::Waiting: return CompanionName + TEXT("  //  WAITING");
	default: return CompanionName;
	}
}

FVector UFPSCompanionComponent::GetMarkerPoint() const
{
	return GetOwner()->GetActorLocation() + FVector(0.0f, 0.0f, IsDown() ? 10.0f : 125.0f);
}

// ------------------------------------------------------------------------------------------------------------- hurt

void UFPSCompanionComponent::HandleDamage(float Damage, AActor* Attacker, const FHitResult& HitResult, bool bIsHeadshot, bool bShieldBroken)
{
	const AFPSCharacter* Person = GetPerson();
	if (UFPSHealthComponent* Health = Person ? Person->GetHealthComponent() : nullptr)
	{
		Health->Heal(Health->MaxHealth);  // how he is doing is counted here; he cannot die
	}
	const AFPSCharacter* Shooter = Cast<AFPSCharacter>(Attacker);
	if (!IsAlong() || IsDown() || (Shooter && !Shooter->IsTacticalBot()))
	{
		return;  // your own bullets do nothing to him
	}
	Strength -= FMath::Min(Damage, MaxStrength * 0.5f);  // never from one hit
	SinceHit = 0.0f;
	DuckLeft = Companion::DuckSeconds;
	if (Strength <= 0.0f)
	{
		Bleeding = BleedSeconds;
		Helped = 0.0f;
		SetState(EFPSCompanionState::Down);
	}
}

void UFPSCompanionComponent::HandlePing(const FFPSRadarPing& Ping)
{
	if (Ping.bIsGunfire && Ping.SourceActor.Get() != Leader.Get() && IsNear(Ping.WorldLocation, Companion::DuckHearing))
	{
		DuckLeft = Companion::DuckSeconds;
	}
}

void UFPSCompanionComponent::LieDown(float DeltaTime)
{
	bool bHelp = false;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const AFPSCharacter* Player = It->IsValid() ? Cast<AFPSCharacter>((*It)->GetPawn()) : nullptr;
		const UFPSMissionPlayerComponent* Own = CanBeHelpedBy(Player) ? Player->FindComponentByClass<UFPSMissionPlayerComponent>() : nullptr;
		bHelp |= Own && Own->IsUsing();
	}
	if (bHelp)
	{
		Helped += DeltaTime;  // and the clock stands still
	}
	else
	{
		Helped = 0.0f;
		Bleeding -= DeltaTime;
	}
	HelpStep = (uint8)FMath::Clamp(FMath::RoundToInt(Helped / Companion::HelpSeconds * 100.0f), 0, 100);
	SecondsLeft = (uint8)FMath::Clamp(FMath::CeilToInt(Bleeding), 0, 255);
	if (Helped >= Companion::HelpSeconds)
	{
		Strength = MaxStrength;
		HelpStep = SecondsLeft = 0;
		Crumbs.Reset();
		SetState(EFPSCompanionState::Following);
	}
	else if (Bleeding <= 0.0f)
	{
		Bleeding = BleedSeconds;  // if there is nobody to go back
		if (AFPSMissionGameMode* Mode = GetWorld()->GetAuthGameMode<AFPSMissionGameMode>())
		{
			Mode->BackToCheckpoint(CompanionName + TEXT(" DID NOT MAKE IT"));
		}
	}
}

// ---------------------------------------------------------------------------------------------------------- walking

AFPSCharacter* UFPSCompanionComponent::FindLeader()
{
	AFPSCharacter* Now = Leader.Get();
	if (Now && !Now->IsDead())
	{
		return Now;
	}
	Now = nullptr;
	const FVector Here = GetOwner()->GetActorLocation();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		AFPSCharacter* Player = It->IsValid() ? Cast<AFPSCharacter>((*It)->GetPawn()) : nullptr;
		if (Player && !Player->IsDead() && (!Now || FVector::DistSquared(Player->GetActorLocation(), Here) < FVector::DistSquared(Now->GetActorLocation(), Here)))
		{
			Now = Player;
		}
	}
	if (Now)
	{
		Leader = Now;
		Crumbs.Reset();
	}
	return Now;
}

void UFPSCompanionComponent::DropCrumbs(const AFPSCharacter& Lead)
{
	const FVector Where = Lead.GetActorLocation();
	if (Crumbs.Num() == 0 || FVector::Dist(Crumbs.Last(), Where) > Companion::CrumbEvery)
	{
		Crumbs.Add(Where);
		if (Crumbs.Num() > Companion::MaxCrumbs)
		{
			Crumbs.RemoveAt(0, Crumbs.Num() - Companion::MaxCrumbs);
		}
	}
}

bool UFPSCompanionComponent::CanWalkStraight(const AFPSCharacter& Person, const FVector& To) const
{
	const FVector From = Person.GetActorLocation();
	const float Distance = FVector::Dist2D(From, To);
	if (Distance > 900.0f || FMath::Abs(From.Z - To.Z) > FMath::Max(30.0f, Distance * 0.7f))
	{
		return false;
	}
	FCollisionQueryParams Params(SCENE_QUERY_STAT(Companion), false, &Person);
	Params.AddIgnoredActor(Leader.Get());
	const FVector Up(0.0f, 0.0f, 12.0f);
	FHitResult Hit;
	if (GetWorld()->SweepSingleByChannel(Hit, From + Up, To + Up, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(36.0f), Params))
	{
		return false;
	}
	const int32 Steps = FMath::CeilToInt(Distance / 90.0f);  // and is there a floor all the way?
	for (int32 Step = 1; Step < Steps; ++Step)
	{
		const FVector Point = FMath::Lerp(From, To, (float)Step / Steps);
		if (!GetWorld()->LineTraceTestByChannel(Point, Point - FVector(0.0f, 0.0f, 150.0f), ECC_Pawn, Params))
		{
			return false;
		}
	}
	return true;
}

void UFPSCompanionComponent::TakeShortcut(const AFPSCharacter& Person, const FVector& LeaderAt)
{
	if (CanWalkStraight(Person, LeaderAt))
	{
		Crumbs.Reset();
		return;
	}
	const FVector Here = Person.GetActorLocation();
	// Already passed, or the leader came back this way.
	for (int32 Index = Crumbs.Num() - 1; Index >= 0; --Index)
	{
		if (FVector::Dist2D(Here, Crumbs[Index]) < 85.0f && FMath::Abs(Here.Z - Crumbs[Index].Z) < 110.0f)
		{
			Crumbs.RemoveAt(0, Index + 1);
			break;
		}
	}
	for (int32 Index = FMath::Min(Crumbs.Num() - 1, 8); Index > 0; Index -= 4)
	{
		if (CanWalkStraight(Person, Crumbs[Index]))
		{
			Crumbs.RemoveAt(0, Index);
			break;
		}
	}
}

bool UFPSCompanionComponent::IsSeen(const AFPSCharacter& Person) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			continue;
		}
		FVector Eye;
		FRotator Look;
		(*It)->GetPlayerViewPoint(Eye, Look);
		if (FVector::DotProduct((Person.GetActorLocation() - Eye).GetSafeNormal(), Look.Vector()) > 0.5f)
		{
			return true;
		}
	}
	return false;
}

void UFPSCompanionComponent::Follow(AFPSCharacter& Person, float DeltaTime)
{
	const AFPSCharacter* Lead = FindLeader();
	if (!Lead)
	{
		return;
	}
	const FVector Here = Person.GetActorLocation(), There = Lead->GetActorLocation();
	const float Distance = FVector::Dist(Here, There);
	DropCrumbs(*Lead);
	if (State == EFPSCompanionState::Waiting && Distance > Companion::ComesAnyway)
	{
		SetState(EFPSCompanionState::Following);
	}

	const bool bStays = State == EFPSCompanionState::Waiting;
	const bool bDuck = DuckLeft > 0.0f && Distance < 900.0f;
	const bool bLow = bDuck || (Lead->IsCrouched() && Distance < 900.0f);
	if (bLow && !Person.IsCrouched())
	{
		Person.Crouch();
	}
	else if (!bLow && Person.IsCrouched())
	{
		Person.UnCrouch();
	}

	bResting = bStays || (bDuck && Distance < 500.0f) || Distance < (bResting ? Companion::GoAt : Companion::StopAt);
	if (bResting)
	{
		StuckTimer = 0.0f;
		Person.StopSprint();
		if (!bStays && Distance < Companion::GoAt)
		{
			Crumbs.Reset();
		}
		const FRotator Facing(0.0f, Lead->GetActorRotation().Yaw, 0.0f);
		Person.SetBotAimRotation(FMath::RInterpTo(Person.GetBotAimRotation(), Facing, DeltaTime, 2.5f));
		return;
	}

	ShortcutTimer -= DeltaTime;
	if (ShortcutTimer <= 0.0f)
	{
		ShortcutTimer = 0.25f;
		TakeShortcut(Person, There);
	}
	const FVector Goal = Crumbs.Num() > 0 ? Crumbs[0] : There;
	if (Crumbs.Num() > 0 && FVector::Dist2D(Here, Goal) < 60.0f && FMath::Abs(Here.Z - Goal.Z) < 110.0f)
	{
		Crumbs.RemoveAt(0);
	}
	if (AFPSMissionDoor* Door = AFPSMissionDoor::FindUsable(GetWorld(), Here, Goal - Here); Door && !Door->IsOpen())
	{
		Door->Use();
	}
	const FVector Direction = (Goal - Here).GetSafeNormal2D();
	Person.AddMovementInput(Direction, 1.0f);
	if (Distance > Companion::SprintAt)
	{
		Person.StartSprint();
	}
	else
	{
		Person.StopSprint();
	}
	if (!Direction.IsNearlyZero())
	{
		Person.SetBotAimRotation(FMath::RInterpTo(Person.GetBotAimRotation(), FRotator(0.0f, Direction.Rotation().Yaw, 0.0f), DeltaTime, 7.0f));
	}

	// A climb, a jump, something in the way: he gets there when nobody is looking, or anyway after a while.
	StuckTimer = Person.GetVelocity().SizeSquared2D() < FMath::Square(30.0f) ? StuckTimer + DeltaTime : 0.0f;
	const bool bFar = Distance > Companion::FarBehind;
	if ((StuckTimer > Companion::StuckAfter || bFar) && (!IsSeen(Person) || StuckTimer > Companion::StuckAfter * 2.5f))
	{
		int32 To = 0;
		while (bFar && To < Crumbs.Num() - 1 && FVector::Dist(Crumbs[To], There) > 900.0f)
		{
			++To;
		}
		To = FMath::Max(To, FMath::Min(2, Crumbs.Num() - 1));
		if (Crumbs.IsValidIndex(To) && Person.TeleportTo(Crumbs[To], Person.GetActorRotation()))
		{
			Crumbs.RemoveAt(0, To + 1);
		}
		else if (Crumbs.Num() > 0)
		{
			Crumbs.RemoveAt(0);
		}
		StuckTimer = 0.0f;
	}
}

void UFPSCompanionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AFPSCharacter* Person = GetPerson();
	if (!Person || !Person->HasAuthority())
	{
		return;
	}
	DeltaTime = FMath::Min(DeltaTime, 0.1f);
	DuckLeft = FMath::Max(0.0f, DuckLeft - DeltaTime);
	SinceHit += DeltaTime;
	if (SinceHit > Companion::RecoverAfter && !IsDown())
	{
		Strength = FMath::Min(MaxStrength, Strength + Companion::RecoverPerSecond * DeltaTime);
	}
	if (IsDown())
	{
		LieDown(DeltaTime);
	}
	else if (IsAlong())
	{
		Follow(*Person, DeltaTime);
	}
}

// ---------------------------------------------------------------------------------------------------- in the level

AFPSMissionCompanion::AFPSMissionCompanion()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

UFPSCompanionComponent* AFPSMissionCompanion::Bring()
{
	if (!Person.IsValid())
	{
		AFPSMissionGameMode* Mode = GetWorld()->GetAuthGameMode<AFPSMissionGameMode>();
		Person = Mode ? Mode->SpawnCompanion(*this) : nullptr;
	}
	return Person.IsValid() ? Person->FindComponentByClass<UFPSCompanionComponent>() : nullptr;
}

void AFPSMissionCompanion::OnMissionEvent(FName Event)
{
	if (Event.IsNone() || !HasAuthority() || (Event != AppearEvent && Event != JoinEvent && Event != SafeEvent))
	{
		return;
	}
	UFPSCompanionComponent* Brain = Bring();
	if (!Brain)
	{
		return;
	}
	if (Event == JoinEvent)
	{
		AFPSCharacter* Nearest = nullptr;
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			AFPSCharacter* Player = It->IsValid() ? Cast<AFPSCharacter>((*It)->GetPawn()) : nullptr;
			if (Player && (!Nearest || FVector::DistSquared(Player->GetActorLocation(), GetActorLocation()) < FVector::DistSquared(Nearest->GetActorLocation(), GetActorLocation())))
			{
				Nearest = Player;
			}
		}
		Brain->Join(Nearest);
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It && EventAge < 2.0f; ++It)
		{
			const APawn* Player = It->IsValid() ? (*It)->GetPawn() : nullptr;
			if (UFPSMissionPlayerComponent* Own = Player ? Player->FindComponentByClass<UFPSMissionPlayerComponent>() : nullptr)
			{
				Own->ShowToast(CompanionName + TEXT(" FOLLOWS YOU  //  [H]  WAIT OR COME"));
			}
		}
	}
	else if (Event == SafeEvent)
	{
		Brain->SetSafe();
	}
}
