#include "Combat/FPSProjectileBase.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Character/FPSCharacter.h"
#include "Audio/FPSAudioSubsystem.h"
#include "Combat/FPSHealthComponent.h"
#include "Combat/FPSShotEffects.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Multiplayer/FPSPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Radar/FPSRadarSubsystem.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AFPSProjectileBase::AFPSProjectileBase()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetReplicateMovement(true);

	CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));
	CollisionSphere->InitSphereRadius(5.0f);
	CollisionSphere->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	// Bullets and lines of sight pass it, and nobody climbs on it.
	CollisionSphere->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	CollisionSphere->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	CollisionSphere->CanCharacterStepUpOn = ECB_No;
	CollisionSphere->SetCanEverAffectNavigation(false);
	RootComponent = CollisionSphere;

	ProjectileMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ProjectileMesh"));
	ProjectileMesh->SetupAttachment(CollisionSphere);
	ProjectileMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionSphere;
	ProjectileMovement->InitialSpeed = 1600.0f;
	ProjectileMovement->MaxSpeed = 2200.0f;
	ProjectileMovement->bRotationFollowsVelocity = false;
	ProjectileMovement->bShouldBounce = true;
	ProjectileMovement->Bounciness = 0.35f;
	ProjectileMovement->Friction = 0.45f;
	ProjectileMovement->BounceVelocityStopSimulatingThreshold = 35.0f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Frag(TEXT("/Game/NobleFermi/Generated/01_Weapons/Throwables/M67_FragGrenade/StaticMeshes/SM_M67_FragGrenade.SM_M67_FragGrenade"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Flash(TEXT("/Game/NobleFermi/Generated/01_Weapons/Throwables/Stun9_Flashbang/StaticMeshes/SM_Stun9_Flashbang.SM_Stun9_Flashbang"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Smoke(TEXT("/Game/NobleFermi/Generated/04_GameplayItems/Gadgets/SmokeGrenade/StaticMeshes/SM_SmokeGrenade.SM_SmokeGrenade"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Bounce(TEXT("/Game/NobleFermi/FX/S_Grenade_Bounce.S_Grenade_Bounce"));
	FragMesh = Frag.Object;
	FlashMesh = Flash.Object;
	SmokeMesh = Smoke.Object;
	BounceSound = Bounce.Object;
}

void AFPSProjectileBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSProjectileBase, ProjectileType);
}

void AFPSProjectileBase::SetProjectileType(EFPSProjectileType NewType)
{
	ProjectileType = NewType;
	OnRep_ProjectileType();
}

void AFPSProjectileBase::OnRep_ProjectileType()
{
	UStaticMesh* Mesh = ProjectileType == EFPSProjectileType::Flashbang ? FlashMesh : ProjectileType == EFPSProjectileType::SmokeGrenade ? SmokeMesh : FragMesh;
	if (!Mesh)
	{
		return;
	}
	// Whatever size the model was made in: 11 cm (frag) or 15 cm (canister) long, a touch bigger than real so you can follow it.
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const float Scale = (ProjectileType == EFPSProjectileType::FragGrenade || ProjectileType == EFPSProjectileType::Semtex ? 11.0f : 15.0f) / FMath::Max(1.0f, 2.0f * (float)Bounds.BoxExtent.GetMax());
	ProjectileMesh->SetStaticMesh(Mesh);
	ProjectileMesh->SetRelativeScale3D(FVector(Scale));
	ProjectileMesh->SetRelativeLocation(-Bounds.Origin * Scale);
	ProjectileMesh->SetCastShadow(false);
}

void AFPSProjectileBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (HasAuthority() && !Spin.IsNearlyZero())
	{
		AddActorLocalRotation(Spin * DeltaTime);
	}
}

void AFPSProjectileBase::OnBounce(const FHitResult& ImpactResult, const FVector& ImpactVelocity)
{
	Spin *= 0.55f;
	const float Speed = ImpactVelocity.Size();
	if (BounceSound && Speed > 90.0f)
	{
		UFPSAudioSubsystem::PlaySpatialSoundWithFalloff(this, BounceSound, GetActorLocation(), FMath::Clamp(Speed / 900.0f, 0.15f, 0.8f), 200.0f, 2600.0f, FMath::FRandRange(0.9f, 1.15f), EFPSAudioChannel::SFX);
	}
}

void AFPSProjectileBase::OnStopped(const FHitResult& ImpactResult)
{
	Spin = FRotator::ZeroRotator;
	CollisionSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);  // don't trip over it
}

void AFPSProjectileBase::BeginPlay()
{
	Super::BeginPlay();

	CollisionSphere->OnComponentHit.AddDynamic(this, &AFPSProjectileBase::OnProjectileHit);
	ProjectileMovement->OnProjectileBounce.AddDynamic(this, &AFPSProjectileBase::OnBounce);
	ProjectileMovement->OnProjectileStop.AddDynamic(this, &AFPSProjectileBase::OnStopped);
	Spin = FRotator(FMath::FRandRange(-700.0f, -400.0f), FMath::FRandRange(-120.0f, 120.0f), FMath::FRandRange(-200.0f, 200.0f));
	if (AActor* Thrower = GetInstigator())
	{
		CollisionSphere->IgnoreActorWhenMoving(Thrower, true);
		TArray<AActor*> Carried;
		Thrower->GetAttachedActors(Carried);
		for (AActor* Item : Carried)
		{
			CollisionSphere->IgnoreActorWhenMoving(Item, true);
		}
	}
	OnRep_ProjectileType();

	if (HasAuthority() && FuseTimeRemaining > 0.0f)
	{
		GetWorldTimerManager().SetTimer(FuseTimerHandle, this, &AFPSProjectileBase::Detonate, FuseTimeRemaining, false);
	}
}

void AFPSProjectileBase::InitializeFuse(float CustomFuseTime, AController* InstigatingController)
{
	SetInstigator(InstigatingController ? InstigatingController->GetPawn() : nullptr);
	FuseTimeRemaining = CustomFuseTime;

	if (HasAuthority())
	{
		GetWorldTimerManager().ClearTimer(FuseTimerHandle);
		GetWorldTimerManager().SetTimer(FuseTimerHandle, this, &AFPSProjectileBase::Detonate, FuseTimeRemaining, false);

		if (ProjectileType == EFPSProjectileType::Semtex)
		{
			GetWorldTimerManager().SetTimer(SemtexBeepTimerHandle, this, &AFPSProjectileBase::PlaySemtexBeep, 0.4f, true);
		}
	}
}

void AFPSProjectileBase::OnProjectileHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (ProjectileType == EFPSProjectileType::Semtex && !bHasStuck)
	{
		bHasStuck = true;
		ProjectileMovement->StopMovementImmediately();
		ProjectileMovement->ProjectileGravityScale = 0.0f;
		ProjectileMovement->Deactivate();

		if (OtherComp)
		{
			AttachToComponent(OtherComp, FAttachmentTransformRules::KeepWorldTransform);
		}
	}
	else if (ProjectileType == EFPSProjectileType::ThrowingKnife)
	{
		if (OtherActor && OtherActor != GetInstigator())
		{
			UFPSHealthComponent* HealthComp = OtherActor->FindComponentByClass<UFPSHealthComponent>();
			if (HealthComp)
			{
				HealthComp->ApplyDamage(200.0f, GetInstigator(), Hit);
			}
		}
		Detonate();
	}
}

void AFPSProjectileBase::PlaySemtexBeep()
{
	if (SemtexBeepSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, SemtexBeepSound, GetActorLocation(), 1.0f, 1.2f);
	}
}

void AFPSProjectileBase::BlindEveryone(const FVector& Where)
{
	const UWorld* World = GetWorld();
	for (TActorIterator<AFPSCharacter> It(World); It; ++It)
	{
		AFPSCharacter* Victim = *It;
		const FVector Eyes = Victim->GetActorLocation() + FVector(0.0f, 0.0f, Victim->IsCrouched() ? 30.0f : 60.0f);
		const FVector ToFlash = Where - Eyes;
		const float Distance = ToFlash.Size();
		if (Victim->IsDead() || Distance > FlashOuterRadius)
		{
			continue;
		}
		FCollisionQueryParams Params(SCENE_QUERY_STAT(Flashbang), false, this);
		Params.AddIgnoredActor(Victim);
		TArray<AActor*> Carried;
		Victim->GetAttachedActors(Carried);
		Params.AddIgnoredActors(Carried);
		FHitResult Wall;
		if (World->LineTraceSingleByChannel(Wall, Where, Eyes, ECC_Visibility, Params) && !Cast<APawn>(Wall.GetActor()))
		{
			continue;  // cover works
		}
		// Looking at it: the full time. Turned away: the bang still costs you a moment.
		const FVector Look = Victim->IsTacticalBot() ? Victim->GetBotAimRotation().Vector() : Victim->GetBaseAimRotation().Vector();
		const float Facing = FMath::GetMappedRangeValueClamped(FVector2D(-0.2f, 0.55f), FVector2D(0.28f, 1.0f), (float)FVector::DotProduct(Look, ToFlash.GetSafeNormal()));
		const float Near = FMath::GetMappedRangeValueClamped(FVector2D(FlashInnerRadius, FlashOuterRadius), FVector2D(1.0f, 0.2f), Distance);
		const float Seconds = (Victim->IsTacticalBot() ? BotFlashSeconds : FlashSeconds) * Facing * Near;
		Victim->Flash(Seconds);
		UE_LOG(LogTemp, Log, TEXT("[Flashbang] %s blind for %.1fs (%.1f m away, facing %.2f)"), *Victim->GetName(), Seconds, Distance * 0.01f, Facing);
	}
}

void AFPSProjectileBase::Detonate()
{
	if (bHasDetonated || !HasAuthority())
	{
		return;
	}
	bHasDetonated = true;
	GetWorldTimerManager().ClearTimer(FuseTimerHandle);
	GetWorldTimerManager().ClearTimer(SemtexBeepTimerHandle);

	// A little off the ground, so that a kerb does not shield everyone from it.
	const FVector Where = GetActorLocation() + FVector(0.0f, 0.0f, 14.0f);
	CollisionSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ProjectileMovement->Deactivate();

	if (ProjectileType == EFPSProjectileType::Flashbang)
	{
		BlindEveryone(Where);
	}
	else if (ProjectileType == EFPSProjectileType::FragGrenade || ProjectileType == EFPSProjectileType::Semtex)
	{
		UGameplayStatics::ApplyRadialDamageWithFalloff(this, BaseExplosionDamage, MinimumDamage, Where, InnerDamageRadius, OuterDamageRadius, 1.0f,
			nullptr, { this }, this, GetInstigatorController(), ECC_Visibility);
	}

	// Everyone hears it, and bots go and look where it went off, not where it came from.
	if (ProjectileType != EFPSProjectileType::ThrowingKnife)
	{
		if (UFPSRadarSubsystem* Radar = GetWorld()->GetSubsystem<UFPSRadarSubsystem>())
		{
			const AFPSPlayerState* State = GetInstigator() ? GetInstigator()->GetPlayerState<AFPSPlayerState>() : nullptr;
			Radar->ReportGunfire(GetInstigator(), Where, State ? State->GetPlayerTeam() : EFPSPlayerTeam::Alpha, false);
		}
	}
	OnDetonated.Broadcast(Where);
	MulticastDetonated(Where);
	SetLifeSpan(0.5f);  // time for the multicast to get out
}

void AFPSProjectileBase::MulticastDetonated_Implementation(FVector_NetQuantize Where)
{
	SetActorHiddenInGame(true);
	if (DetonationSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, DetonationSound, Where);
	}
	if (UFPSShotEffects* Effects = UFPSShotEffects::Get(this))
	{
		switch (ProjectileType)
		{
		case EFPSProjectileType::FragGrenade:
		case EFPSProjectileType::Semtex:
			Effects->Explosion(Where);
			break;
		case EFPSProjectileType::Flashbang:
			Effects->FlashBang(Where);
			break;
		default:
			break;
		}
	}
}
