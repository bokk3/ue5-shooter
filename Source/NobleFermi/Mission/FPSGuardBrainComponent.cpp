#include "Mission/FPSGuardBrainComponent.h"
#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Character/FPSCharacter.h"
#include "Combat/FPSHealthComponent.h"
#include "Weapons/FPSWeaponBase.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

int32 UFPSGuardBrainComponent::NumShooting = 0;
bool UFPSGuardBrainComponent::bPlayerLightOn = false;

namespace
{
	constexpr float SenseInterval = 0.16f;
	constexpr float SightConeCos = 0.42f;      // about 65 degrees to each side
	constexpr float GunshotHearing = 5200.0f;
	constexpr float GunshotFight = 2600.0f;    // a shot this close starts a fight, further away a search
	constexpr float FootstepHearing = 450.0f;
	constexpr float WarnRadius = 2400.0f;
	constexpr float WarnDelay = 0.6f;
	constexpr int32 MaxShooting = 3;
	constexpr float PatrolSpeed = 0.36f;
	constexpr float SearchSpeed = 0.5f;
	constexpr float FightSpeed = 0.85f;
}

UFPSGuardBrainComponent::UFPSGuardBrainComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UFPSGuardBrainComponent::Setup(const AFPSMissionGuardSpawn* Spawn)
{
	const AActor* Owner = GetOwner();
	Post = Owner->GetActorLocation();
	PostFacing = Owner->GetActorRotation();
	if (Spawn)
	{
		PatrolPoints = Spawn->PatrolPoints;
		SightRange = Spawn->SightRange;
		LeashRadius = Spawn->LeashRadius;
		bAssault = Spawn->bAssault;
	}
	SenseTimer = FMath::FRandRange(0.0f, SenseInterval);
	WaitTimer = FMath::FRandRange(0.0f, 2.0f);
}

void UFPSGuardBrainComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UFPSRadarSubsystem* Radar = GetWorld()->GetSubsystem<UFPSRadarSubsystem>())
	{
		Radar->OnRadarPingAdded.AddDynamic(this, &UFPSGuardBrainComponent::HandlePing);
	}
	if (const AFPSCharacter* Guard = GetGuard())
	{
		if (UFPSHealthComponent* Health = Guard->GetHealthComponent())
		{
			Health->OnDamageTaken.AddDynamic(this, &UFPSGuardBrainComponent::HandleDamage);
		}
	}
}

void UFPSGuardBrainComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bShooting)
	{
		bShooting = false;
		NumShooting = FMath::Max(0, NumShooting - 1);
	}
	if (const UWorld* World = GetWorld())
	{
		if (UFPSRadarSubsystem* Radar = World->GetSubsystem<UFPSRadarSubsystem>())
		{
			Radar->OnRadarPingAdded.RemoveDynamic(this, &UFPSGuardBrainComponent::HandlePing);
		}
	}
	Super::EndPlay(EndPlayReason);
}

AFPSCharacter* UFPSGuardBrainComponent::GetGuard() const
{
	return Cast<AFPSCharacter>(GetOwner());
}

AFPSCharacter* UFPSGuardBrainComponent::FindPlayer() const
{
	AFPSCharacter* Player = Cast<AFPSCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	return Player && !Player->IsDead() ? Player : nullptr;
}

void UFPSGuardBrainComponent::HandlePing(const FFPSRadarPing& Ping)
{
	const AFPSCharacter* Guard = GetGuard();
	const AFPSCharacter* Source = Cast<AFPSCharacter>(Ping.SourceActor.Get());
	if (!Guard || Guard->IsDead() || !Source || Source->IsTacticalBot())
	{
		return;
	}
	const float Distance = FVector::Dist(Guard->GetActorLocation(), Ping.WorldLocation);
	if (Ping.bIsGunfire && Distance < GunshotHearing)
	{
		Alert(Ping.WorldLocation, Distance < GunshotFight);
	}
	else if (!Ping.bIsGunfire && Distance < FootstepHearing && State == EFPSGuardState::Patrol && (!Source->IsCrouched() || Source->IsSliding()))
	{
		Alert(Ping.WorldLocation, false);  // footsteps right behind the guard
	}
}

void UFPSGuardBrainComponent::HandleDamage(float Damage, AActor* Attacker, const FHitResult& HitResult, bool bIsHeadshot, bool bShieldBroken)
{
	if (State != EFPSGuardState::Combat)
	{
		if (Attacker)
		{
			// A blast only tells where it went off, not who threw it.
			LastKnown = GetGuard() && GetGuard()->WasHitByBlast() ? FVector(HitResult.TraceStart) : Attacker->GetActorLocation();
		}
		EnterCombat(true);
	}
}

void UFPSGuardBrainComponent::Alert(const FVector& Where, bool bFight)
{
	if (State == EFPSGuardState::Combat)
	{
		return;
	}
	LastKnown = Where;
	TimeUnseen = 0.0f;
	if (bFight)
	{
		EnterCombat(false);
	}
	else
	{
		if (State == EFPSGuardState::Patrol)
		{
			WaitTimer = FMath::FRandRange(0.4f, 1.2f);
		}
		State = EFPSGuardState::Search;
		Detection = FMath::Max(Detection, 0.35f);
	}
}

void UFPSGuardBrainComponent::ResetToPost()
{
	AFPSCharacter* Guard = GetGuard();
	if (!Guard || Guard->IsDead())
	{
		return;
	}
	StopShooting(Guard);
	State = EFPSGuardState::Patrol;
	Detection = 0.0f;
	bSeesPlayer = false;
	TimeUnseen = 100.0f;
	PatrolIndex = 0;
	Guard->TeleportTo(Post, PostFacing, false, true);
	Guard->SetBotAimRotation(PostFacing);
}

void UFPSGuardBrainComponent::EnterCombat(bool bWarnOthers)
{
	if (State == EFPSGuardState::Combat)
	{
		return;
	}
	State = EFPSGuardState::Combat;
	Detection = 1.0f;
	ReactionTimer = FMath::FRandRange(0.45f, 0.9f);
	TimeSeen = 0.0f;
	TimeUnseen = 0.0f;
	if (bWarnOthers)
	{
		WarnTimer = WarnDelay;
	}
}

void UFPSGuardBrainComponent::WarnOthers()
{
	const FVector Here = GetOwner()->GetActorLocation();
	for (TActorIterator<AFPSCharacter> It(GetWorld()); It; ++It)
	{
		UFPSGuardBrainComponent* Other = It->FindComponentByClass<UFPSGuardBrainComponent>();
		if (Other && Other != this && !It->IsDead() && FVector::Dist(Here, It->GetActorLocation()) < WarnRadius)
		{
			Other->Alert(LastKnown, true);
		}
	}
}

bool UFPSGuardBrainComponent::CanSee(const AFPSCharacter* Guard, const AFPSCharacter* Player) const
{
	const FVector Eye = Guard->GetBotEyeLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GuardSight), false, Guard);
	Params.AddIgnoredActor(Player);
	if (const AFPSWeaponBase* Weapon = Guard->GetCurrentWeapon())
	{
		Params.AddIgnoredActor(Weapon);
	}
	const float HalfHeight = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Base = Player->GetActorLocation();
	if (AFPSMissionSteam::BlocksSight(GetWorld(), Eye, Base))
	{
		return false;
	}
	for (const float Height : { HalfHeight - 18.0f, 5.0f })
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Base + FVector(0.0f, 0.0f, Height), ECC_Visibility, Params))
		{
			return true;
		}
	}
	return false;
}

void UFPSGuardBrainComponent::UpdateSenses(AFPSCharacter* Guard, AFPSCharacter* Player, float DeltaTime)
{
	SenseTimer -= DeltaTime;
	if (SenseTimer <= 0.0f)
	{
		SenseTimer = SenseInterval;
		bSeesPlayer = false;
		if (Player)
		{
			const bool bFighting = State == EFPSGuardState::Combat;
			const FVector ToPlayer = Player->GetActorLocation() - Guard->GetActorLocation();
			const float Distance = ToPlayer.Size();
			const float Range = bFighting
				? FMath::Max(SightRange * 1.6f, 3500.0f)
				: SightRange * (Player->IsCrouched() ? 0.5f : 1.0f) * (bPlayerLightOn ? 1.5f : 1.0f);
			const FVector Facing = FRotator(0.0f, Guard->GetBotAimRotation().Yaw, 0.0f).Vector();
			const bool bInCone = bFighting || Distance < 170.0f || FVector::DotProduct(ToPlayer.GetSafeNormal2D(), Facing) > SightConeCos;
			if (Distance < Range && bInCone && CanSee(Guard, Player))
			{
				bSeesPlayer = true;
				if (!bFighting)
				{
					// About 1.5 s at the edge of sight, instantly up close.
					const float Closeness = 1.0f - Distance / FMath::Max(1.0f, Range);
					Detection += (0.10f + 0.6f * Closeness * Closeness + (Distance < 500.0f ? 0.35f : 0.0f))
						* (State == EFPSGuardState::Search ? 1.5f : 1.0f);
				}
			}
		}
		if (!bSeesPlayer && State != EFPSGuardState::Combat)
		{
			Detection = FMath::Max(0.0f, Detection - 0.035f);
		}
	}

	if (bSeesPlayer && Player)
	{
		LastKnown = Player->GetActorLocation();
		TimeSeen += DeltaTime;
		TimeUnseen = 0.0f;
		if (State != EFPSGuardState::Combat && Detection >= 1.0f)
		{
			EnterCombat(true);
		}
		else if (State == EFPSGuardState::Patrol && Detection > 0.45f)
		{
			Alert(LastKnown, false);
		}
	}
	else
	{
		TimeSeen = FMath::Max(0.0f, TimeSeen - DeltaTime * 2.0f);
		TimeUnseen += DeltaTime;
	}
}

void UFPSGuardBrainComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Guard = GetGuard();
	if (!Guard || !Guard->HasAuthority())
	{
		return;
	}
	if (Guard->IsDead())
	{
		StopShooting(Guard);
		SetComponentTickEnabled(false);
		return;
	}
	if (AFPSWeaponBase* Weapon = Guard->GetCurrentWeapon(); Weapon && Weapon->GetCurrentAmmo() <= 2)
	{
		Weapon->RefillBotAmmo();
	}

	DeltaTime = FMath::Min(DeltaTime, 0.1f);
	if (Guard->IsFlashed())
	{
		// Blind: no shooting, no shouting, head down and swaying. They start looking for you again when it wears off.
		StopShooting(Guard);
		bSeesPlayer = false;
		TimeSeen = 0.0f;
		TimeUnseen = FMath::Max(TimeUnseen, 2.0f);
		ReactionTimer = FMath::FRandRange(0.5f, 0.9f);
		if (State == EFPSGuardState::Patrol)
		{
			State = EFPSGuardState::Search;
			LastKnown = Guard->GetActorLocation();
		}
		const float Time = GetWorld()->GetTimeSeconds() + GetUniqueID();
		FRotator Aim = Guard->GetBotAimRotation();
		Aim.Yaw += FMath::Sin(Time * 2.3f) * 70.0f * DeltaTime;
		Aim.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(Aim.Pitch), -42.0f + FMath::Sin(Time * 3.1f) * 8.0f, DeltaTime, 6.0f);
		Guard->SetBotAimRotation(Aim);
		return;
	}
	if (WarnTimer > 0.0f)
	{
		WarnTimer -= DeltaTime;
		if (WarnTimer <= 0.0f)
		{
			WarnOthers();
		}
	}
	AFPSCharacter* Player = FindPlayer();
	UpdateSenses(Guard, Player, DeltaTime);

	switch (State)
	{
	case EFPSGuardState::Patrol: TickPatrol(Guard, DeltaTime); break;
	case EFPSGuardState::Search: TickSearch(Guard, DeltaTime); break;
	case EFPSGuardState::Combat: TickCombat(Guard, Player, DeltaTime); break;
	}
}

bool UFPSGuardBrainComponent::IsPathClear(const AFPSCharacter* Guard, const FVector& Direction, float Distance) const
{
	const UWorld* World = GetWorld();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(GuardSteer), false, Guard);
	if (const AFPSWeaponBase* Weapon = Guard->GetCurrentWeapon())
	{
		Params.AddIgnoredActor(Weapon);
	}
	const FVector From = Guard->GetActorLocation();
	const FVector To = From + Direction * Distance;
	FHitResult Hit;
	if (World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(32.0f), Params) && Hit.ImpactNormal.Z < 0.6f)
	{
		return false;
	}
	// No ledges: the ground ahead must be within a step or a stair flight.
	return World->LineTraceSingleByChannel(Hit, To, To - FVector(0.0f, 0.0f, 290.0f), ECC_Pawn, Params);
}

void UFPSGuardBrainComponent::MoveTowards(AFPSCharacter* Guard, const FVector& Goal, float Speed, float DeltaTime)
{
	const FVector Direction = (AFPSMissionDoor::WayTo(GetWorld(), Guard->GetActorLocation(), Goal) - Guard->GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return;
	}
	SteerTimer -= DeltaTime;
	if (SteerTimer <= 0.0f)
	{
		SteerTimer = 0.9f;
		SteerSign = FMath::RandBool() ? 1.0f : -1.0f;
	}
	for (const float Angle : { 0.0f, 40.0f, -40.0f, 80.0f, -80.0f })
	{
		const FVector Try = Direction.RotateAngleAxis(Angle * SteerSign, FVector::UpVector);
		if (IsPathClear(Guard, Try, 90.0f))
		{
			Guard->AddMovementInput(Try, Speed);
			break;
		}
	}
	StuckTimer = Guard->GetVelocity().SizeSquared2D() < FMath::Square(25.0f) ? StuckTimer + DeltaTime : 0.0f;
}

void UFPSGuardBrainComponent::FaceTowards(AFPSCharacter* Guard, const FVector& Point, float Speed, float DeltaTime)
{
	const FRotator Wanted = (Point - Guard->GetBotEyeLocation()).Rotation();
	Guard->SetBotAimRotation(FMath::RInterpTo(Guard->GetBotAimRotation(), Wanted, DeltaTime, Speed));
}

void UFPSGuardBrainComponent::TickPatrol(AFPSCharacter* Guard, float DeltaTime)
{
	StopShooting(Guard);
	if (bAssault)
	{
		if (const AFPSCharacter* Player = FindPlayer())
		{
			LastKnown = Player->GetActorLocation();
			EnterCombat(false);
		}
		return;
	}

	const bool bHasPatrol = PatrolPoints.Num() > 0;
	const FVector Goal = bHasPatrol ? PatrolPoints[PatrolIndex % PatrolPoints.Num()] : Post;
	if (FVector::Dist2D(Goal, Guard->GetActorLocation()) < 90.0f || StuckTimer > 3.0f)
	{
		StuckTimer = 0.0f;
		if (!bHasPatrol)
		{
			// Stand guard and look left and right.
			const float Sweep = FMath::Sin(GetWorld()->GetTimeSeconds() * 0.45f + GetUniqueID()) * 55.0f;
			FaceTowards(Guard, Guard->GetBotEyeLocation() + FRotator(0.0f, PostFacing.Yaw + Sweep, 0.0f).Vector() * 500.0f, 2.0f, DeltaTime);
			return;
		}
		WaitTimer -= DeltaTime;
		if (WaitTimer <= 0.0f)
		{
			WaitTimer = FMath::FRandRange(1.5f, 4.0f);
			PatrolIndex = (PatrolIndex + 1) % PatrolPoints.Num();
		}
		return;
	}
	MoveTowards(Guard, Goal, PatrolSpeed, DeltaTime);
	const FVector Velocity = Guard->GetVelocity();
	const FVector Ahead = Velocity.SizeSquared2D() > 400.0f ? Velocity.GetSafeNormal2D() : (Goal - Guard->GetActorLocation()).GetSafeNormal2D();
	FaceTowards(Guard, Guard->GetBotEyeLocation() + Ahead * 500.0f, 3.0f, DeltaTime);
}

void UFPSGuardBrainComponent::TickSearch(AFPSCharacter* Guard, float DeltaTime)
{
	StopShooting(Guard);
	if (WaitTimer > 0.0f)  // a moment of "what was that?" before walking over
	{
		WaitTimer -= DeltaTime;
		FaceTowards(Guard, LastKnown, 4.0f, DeltaTime);
		return;
	}
	const bool bInLeash = FVector::Dist2D(LastKnown, Post) < LeashRadius * 1.8f;
	if (bInLeash && FVector::Dist2D(LastKnown, Guard->GetActorLocation()) > 160.0f && StuckTimer < 2.0f && TimeUnseen < 14.0f)
	{
		MoveTowards(Guard, LastKnown, SearchSpeed, DeltaTime);
		FaceTowards(Guard, LastKnown, 4.0f, DeltaTime);
		return;
	}
	FaceTowards(Guard, Guard->GetBotEyeLocation() + FRotator(0.0f, GetWorld()->GetTimeSeconds() * 60.0f, 0.0f).Vector() * 500.0f, 1.6f, DeltaTime);
	if (TimeUnseen > 9.0f && Detection <= 0.05f)
	{
		State = EFPSGuardState::Patrol;
		StuckTimer = 0.0f;
	}
}

void UFPSGuardBrainComponent::StopShooting(AFPSCharacter* Guard)
{
	if (bShooting)
	{
		bShooting = false;
		NumShooting = FMath::Max(0, NumShooting - 1);
		Guard->StopFire();
	}
}

void UFPSGuardBrainComponent::TickCombat(AFPSCharacter* Guard, AFPSCharacter* Player, float DeltaTime)
{
	if (!Player)
	{
		StopShooting(Guard);
		return;
	}

	const FVector Here = Guard->GetActorLocation();
	const FVector ToPlayer = LastKnown - Here;
	const float Distance = ToPlayer.Size2D();
	const FVector Direction = ToPlayer.GetSafeNormal2D();

	// Aim: wide at first, tighter the longer the player stays in view. The error moves in steps, so bursts walk in.
	AimErrorTimer -= DeltaTime;
	if (AimErrorTimer <= 0.0f)
	{
		AimErrorTimer = FMath::FRandRange(0.25f, 0.5f);
		const float Size = FMath::GetMappedRangeValueClamped(FVector2D(0.0f, 3.0f), FVector2D(95.0f, 26.0f), TimeSeen)
			* FMath::Clamp(Distance / 1400.0f, 0.4f, 1.7f)
			* (Player->GetVelocity().Size2D() > 420.0f ? 1.5f : 1.0f);
		AimError = FMath::VRand() * Size;
	}
	const FVector Chest = (bSeesPlayer ? Player->GetActorLocation() : LastKnown) + FVector(0.0f, 0.0f, Player->IsCrouched() ? 5.0f : 28.0f);
	FaceTowards(Guard, Chest + AimError, 9.0f, DeltaTime);

	// Movement: strafe in view, push when the player is out of sight, stay near the post unless assaulting.
	StrafeTimer -= DeltaTime;
	if (StrafeTimer <= 0.0f)
	{
		StrafeTimer = FMath::FRandRange(0.9f, 2.2f);
		StrafeSign = static_cast<float>(FMath::RandRange(-1, 1));
	}
	auto MayStandAt = [this](const FVector& Point) { return bAssault || FVector::Dist2D(Point, Post) < LeashRadius; };
	if (bSeesPlayer)
	{
		FVector Move = FVector::CrossProduct(FVector::UpVector, Direction) * StrafeSign * 0.8f;
		if (Distance > (bAssault ? 1100.0f : 1700.0f))
		{
			Move += Direction * 0.7f;
		}
		else if (Distance < 450.0f)
		{
			Move -= Direction * 0.7f;
		}
		Move = Move.GetSafeNormal2D();
		if (!Move.IsNearlyZero() && MayStandAt(Here + Move * 100.0f) && IsPathClear(Guard, Move, 100.0f))
		{
			Guard->AddMovementInput(Move, FightSpeed * 0.7f);
		}
	}
	else if (TimeUnseen > 1.5f && Distance > 200.0f && MayStandAt(Here + Direction * 100.0f))
	{
		MoveTowards(Guard, LastKnown, FightSpeed, DeltaTime);
	}
	if (bAssault && TimeUnseen > 5.0f)
	{
		LastKnown = Player->GetActorLocation();  // reinforcements keep getting called in
	}
	else if (!bAssault && TimeUnseen > 16.0f)
	{
		State = EFPSGuardState::Search;
		Detection = 0.5f;
	}

	// Shooting: short bursts, at most MaxShooting guards at a time.
	ShootTimer -= DeltaTime;
	ReactionTimer -= DeltaTime;
	if (bShooting)
	{
		if (ShootTimer <= 0.0f || !bSeesPlayer)
		{
			StopShooting(Guard);
			ShootTimer = FMath::FRandRange(0.7f, 1.6f);
		}
	}
	else if (bSeesPlayer && ReactionTimer <= 0.0f && ShootTimer <= 0.0f && NumShooting < MaxShooting)
	{
		const FVector ToChest = (Chest - Guard->GetBotEyeLocation()).GetSafeNormal();
		if (FVector::DotProduct(Guard->GetBotAimRotation().Vector(), ToChest) > 0.97f)
		{
			bShooting = true;
			++NumShooting;
			ShootTimer = FMath::FRandRange(0.22f, 0.5f);
			Guard->StartFire();
		}
	}
}
