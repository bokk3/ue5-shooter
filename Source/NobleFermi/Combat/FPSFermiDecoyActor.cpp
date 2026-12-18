#include "Combat/FPSFermiDecoyActor.h"
#include "Combat/FPSFermiTimeBubble.h"
#include "Combat/FPSBallisticTracer.h"
#include "Radar/FPSRadarSubsystem.h"
#include "Character/FPSCharacter.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Weapons/FPSWeaponBase.h"
#include "UI/FPSHUDWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"
#include "EngineUtils.h"

AFPSFermiDecoyActor::AFPSFermiDecoyActor()
{
	PrimaryActorTick.bCanEverTick = true;

	DecoyCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("DecoyCapsule"));
	DecoyCapsule->InitCapsuleSize(42.0f, 96.0f);
	DecoyCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	DecoyCapsule->SetCollisionResponseToAllChannels(ECR_Ignore);
	DecoyCapsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	DecoyCapsule->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	DecoyCapsule->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	RootComponent = DecoyCapsule;

	DecoyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("DecoyRoot"));
	DecoyRoot->SetupAttachment(DecoyCapsule);

	HologramMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("HologramMesh"));
	HologramMesh->SetupAttachment(DecoyRoot);
	HologramMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -96.0f));
	HologramMesh->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	HologramMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HologramMesh->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> HologramFinder(TEXT("/Game/NobleFermi/Mission/Materials/MI_Mis_Hologram.MI_Mis_Hologram"));
	HologramMaterial = HologramFinder.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BaseMatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	BaseEmitterRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseEmitterRing"));
	BaseEmitterRing->SetupAttachment(DecoyRoot);
	BaseEmitterRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BaseEmitterRing->SetCastShadow(false);
	if (CylinderFinder.Succeeded())
	{
		BaseEmitterRing->SetStaticMesh(CylinderFinder.Object);
	}
	if (BaseMatFinder.Succeeded())
	{
		BaseEmitterRing->SetMaterial(0, BaseMatFinder.Object);
	}
	BaseEmitterRing->SetRelativeLocation(FVector(0.0f, 0.0f, -94.0f));
	BaseEmitterRing->SetRelativeScale3D(FVector(0.85f, 0.85f, 0.02f));
}

void AFPSFermiDecoyActor::BeginPlay()
{
	Super::BeginPlay();

	if (AFPSCharacter* Model = Cast<AFPSCharacter>(GetOwner()))
	{
		CopyLook(*Model);
	}

	if (BaseEmitterRing)
	{
		if (UMaterialInstanceDynamic* RingMID = BaseEmitterRing->CreateDynamicMaterialInstance(0))
		{
			RingMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.0f, 1.2f, 0.95f, 1.0f));
		}
	}
}

void AFPSFermiDecoyActor::CopyLook(AFPSCharacter& Model)
{
	USkeletalMeshComponent* Body = Model.GetMesh();
	if (!Body || !Body->GetSkeletalMeshAsset())
	{
		return;
	}
	// The gear and the gun are static meshes. MI_Mis_Hologram drew them in the engine's grey stand-in in the game (a copy of it
	// made only for static meshes too), while the body glowed and the ring, BasicShapeMaterial, showed fine. Until that is solved
	// the gear is solid light in the ring's material.
	UMaterialInstanceDynamic* GearLight = nullptr;
	if (UMaterialInterface* Ring = BaseEmitterRing ? BaseEmitterRing->GetMaterial(0) : nullptr)
	{
		GearLight = UMaterialInstanceDynamic::Create(Ring->GetBaseMaterial(), this);
		GearLight->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.0f, 1.2f, 0.95f, 1.0f));
	}
	auto MakeOfLight = [](UMeshComponent& Mesh, UMaterialInterface* Light)
	{
		for (int32 Slot = 0; Light && Slot < Mesh.GetNumMaterials(); ++Slot)
		{
			Mesh.SetMaterial(Slot, Light);
		}
	};

	HologramMesh->SetSkeletalMesh(Body->GetSkeletalMeshAsset());
	HologramMesh->SetRelativeScale3D(Body->GetComponentScale());
	MakeOfLight(*HologramMesh, HologramMaterial);

	// The same gear and the same gun, at the same place on the same bone. The relative transform carries the scale too, whatever
	// scale the bones of this body have.
	auto CopyPart = [&](const UStaticMeshComponent& Part, const FName Bone)
	{
		if (!Part.GetStaticMesh() || !Part.IsVisible())
		{
			return;
		}
		UStaticMeshComponent* Copy = NewObject<UStaticMeshComponent>(this);
		Copy->SetStaticMesh(Part.GetStaticMesh());
		Copy->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Copy->SetCastShadow(false);
		Copy->SetupAttachment(HologramMesh, Bone);
		Copy->SetRelativeTransform(Part.GetComponentTransform().GetRelativeTransform(Body->GetSocketTransform(Bone)));
		MakeOfLight(*Copy, GearLight ? GearLight : HologramMaterial.Get());  // before it is registered: the render side must not prepare it with the old materials first
		Copy->RegisterComponent();
	};
	TInlineComponentArray<UStaticMeshComponent*> Parts(&Model);
	for (const UStaticMeshComponent* Part : Parts)
	{
		if (Part->GetAttachParent() == Body && !Part->GetAttachSocketName().IsNone())
		{
			CopyPart(*Part, Part->GetAttachSocketName());
		}
	}
	AFPSWeaponBase* Gun = Model.InventoryComponent ? Model.InventoryComponent->GetActiveWeapon() : nullptr;
	if (Gun)
	{
		TInlineComponentArray<UStaticMeshComponent*> GunParts(Gun);
		for (const UStaticMeshComponent* Part : GunParts)
		{
			CopyPart(*Part, TEXT("hand_r"));
		}
	}

	if (UAnimSequence* Run = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Characters/UEFN_Mannequin/Animations/Lyra/Locomotion/Rifle/MM_Rifle_Jog_Fwd.MM_Rifle_Jog_Fwd")))
	{
		HologramMesh->PlayAnimation(Run, true);
		HologramMesh->Stop();
		HologramMesh->SetComponentTickEnabled(false);  // RunInPlace does it
		RunInPlace();
	}
}

void AFPSFermiDecoyActor::RunInPlace()
{
	// In this animation the hips cover the distance and the root stays behind, so the body would run away from its actor.
	// We set the time ourselves and move the mesh back by exactly the distance covered, also at the moment the loop starts again.
	constexpr float Covers = 990.0f;
	UAnimSingleNodeInstance* Player = HologramMesh->GetSingleNodeInstance();
	const float Length = Player ? Player->GetLength() : 0.0f;
	if (Length > 0.0f)
	{
		const float Covered = FMath::Fmod(ElapsedTime * DecoySprintSpeed, Covers);
		HologramMesh->SetPosition(Covered / Covers * Length, false);
		HologramMesh->SetRelativeLocation(FVector(-Covered * HologramMesh->GetRelativeScale3D().X, 0.0f, -96.0f));
		// Work the pose out now: a frame later it would no longer fit the place of the mesh.
		HologramMesh->TickAnimation(0.0f, false);
		HologramMesh->RefreshBoneTransforms();
	}
}

void AFPSFermiDecoyActor::InitializeDecoy(const FVector& MoveDirection, EFPSPlayerTeam InSourceTeam)
{
	SprintDirection = MoveDirection.GetSafeNormal2D();
	if (SprintDirection.IsNearlyZero())
	{
		SprintDirection = GetActorForwardVector().GetSafeNormal2D();
	}
	SetActorRotation(SprintDirection.Rotation());
	SourceTeam = InSourceTeam;

	// Immediately emit an initial acoustic bait burst upon deployment
	FireAcousticBurst();
}

void AFPSFermiDecoyActor::SpawnSecondaryTimeBubble()
{
	UWorld* World = GetWorld();
	if (!World) return;

	if (SecondaryBubble && IsValid(SecondaryBubble))
	{
		SecondaryBubble->Destroy();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = GetOwner();
	SecondaryBubble = World->SpawnActor<AFPSFermiTimeBubble>(AFPSFermiTimeBubble::StaticClass(), GetActorLocation(), FRotator::ZeroRotator, SpawnParams);
	if (SecondaryBubble)
	{
		SecondaryBubble->AttachToActor(this, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	}
}

void AFPSFermiDecoyActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	ElapsedTime += DeltaTime;
	if (ElapsedTime >= DecoyDuration)
	{
		Destroy();
		return;
	}

	RunInPlace();

	UWorld* World = GetWorld();
	if (!World) return;

	// 1. Forward obstacle avoidance / wall deflection so decoy keeps sprinting down lanes
	const FVector CurrentLoc = GetActorLocation();
	FVector StepOffset = SprintDirection * (DecoySprintSpeed * DeltaTime);
	FHitResult WallHit;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if (GetOwner()) QueryParams.AddIgnoredActor(GetOwner());

	if (World->LineTraceSingleByChannel(WallHit, CurrentLoc, CurrentLoc + SprintDirection * 75.0f, ECC_Visibility, QueryParams))
	{
		// Deflect along wall surface tangent
		SprintDirection = FVector::VectorPlaneProject(SprintDirection, WallHit.ImpactNormal).GetSafeNormal2D();
		if (SprintDirection.IsNearlyZero())
		{
			SprintDirection = (-WallHit.ImpactNormal).GetSafeNormal2D();
		}
		SetActorRotation(SprintDirection.Rotation());
		StepOffset = SprintDirection * (DecoySprintSpeed * DeltaTime);
	}

	FVector NextLoc = CurrentLoc + StepOffset;

	// 2. Ground height snap trace so hologram stays planted on ramps/catwalks/terrain
	FHitResult GroundHit;
	if (World->LineTraceSingleByChannel(GroundHit, NextLoc + FVector(0.0f, 0.0f, 80.0f), NextLoc - FVector(0.0f, 0.0f, 220.0f), ECC_Visibility, QueryParams))
	{
		NextLoc.Z = GroundHit.ImpactPoint.Z + 96.0f;

		// Surface-aware acoustic footstep radar pings (wooden pier or shallow water)
		if (GroundHit.Component.IsValid())
		{
			const bool bIsPierWood = GroundHit.Component->ComponentTags.Contains(FName("Surface_Pier_Wood")) ||
			                         GroundHit.Component->ComponentTags.Contains(FName("Pier_Deck")) ||
			                         GroundHit.Component->ComponentTags.Contains(FName("Pier_THead"));
			const bool bIsShallowWater = GroundHit.Component->ComponentTags.Contains(FName("Surface_Shallow_Water"));
			const bool bIsSandDune = GroundHit.Component->ComponentTags.Contains(FName("Surface_Sand_Dune")) ||
			                         GroundHit.Component->ComponentTags.Contains(FName("Dune_SlipFace"));

			if (!bIsSandDune && (bIsPierWood || bIsShallowWater))
			{
				DecoyFootstepTimer += DeltaTime;
				if (DecoyFootstepTimer >= 0.32f)
				{
					DecoyFootstepTimer = 0.0f;
					if (UFPSRadarSubsystem* Radar = World->GetSubsystem<UFPSRadarSubsystem>())
					{
						Radar->ReportAcousticPing(this, GroundHit.ImpactPoint, SourceTeam, 1500.0f, 1.8f);
					}
				}
			}
			else
			{
				DecoyFootstepTimer = 0.0f;
			}
		}
	}

	SetActorLocation(NextLoc);

	// 3. Periodic Acoustic Gunfire Bursts (pings UFPSRadarSubsystem + spawns holographic tracer)
	FireBurstTimer += DeltaTime;
	if (FireBurstTimer >= SimulatedFireInterval)
	{
		FireBurstTimer = 0.0f;
		FireAcousticBurst();
	}
}

void AFPSFermiDecoyActor::FireAcousticBurst()
{
	UWorld* World = GetWorld();
	if (!World) return;

	if (UFPSRadarSubsystem* Radar = World->GetSubsystem<UFPSRadarSubsystem>())
	{
		// Report unsuppressed gunfire on Bravo/Enemy channel as well so both enemy teams and local HUD radar show the decoy's acoustic signature
		Radar->ReportGunfire(this, GetActorLocation(), EFPSPlayerTeam::Bravo, false);
		if (SourceTeam != EFPSPlayerTeam::Bravo)
		{
			Radar->ReportGunfire(this, GetActorLocation(), SourceTeam, false);
		}
	}

	// Spawn a visible holographic tracer streak downrange
	const FVector MuzzleStart = GetActorLocation() + SprintDirection * 55.0f + FVector(0.0f, 0.0f, 38.0f);
	const FVector SpreadDir = FMath::VRandCone(SprintDirection, FMath::DegreesToRadians(2.5f));
	const FVector TraceEnd = MuzzleStart + SpreadDir * 2400.0f;

	AFPSBallisticTracer* Tracer = World->SpawnActor<AFPSBallisticTracer>(AFPSBallisticTracer::StaticClass(), MuzzleStart, SpreadDir.Rotation());
	if (Tracer)
	{
		const bool bDilated = AFPSFermiTimeBubble::IsLocationInsideAnyBubble(World, MuzzleStart);
		Tracer->InitializeTracer(MuzzleStart, TraceEnd, bDilated, true);
	}

	// Acoustic Decoy Baiting: Nearby enemy bots within 2,500 cm with line-of-sight prioritize turning and firing at the decoy for 2.5s
	const FVector DecoyTargetChest = GetActorLocation() + FVector(0.0f, 0.0f, 45.0f);
	for (TActorIterator<AFPSCharacter> It(World); It; ++It)
	{
		AFPSCharacter* BotChar = *It;
		if (!BotChar || BotChar == GetOwner() || BotChar->IsDead() || !BotChar->IsTacticalBot())
		{
			continue;
		}

		const float DistToDecoy = FVector::Dist(BotChar->GetActorLocation(), GetActorLocation());
		if (DistToDecoy <= 2500.0f)
		{
			FHitResult LOSHit;
			FCollisionQueryParams LOSParams;
			LOSParams.AddIgnoredActor(this);
			LOSParams.AddIgnoredActor(BotChar);
			if (GetOwner())
			{
				LOSParams.AddIgnoredActor(GetOwner());
			}

			const FVector BotEye = BotChar->GetBotEyeLocation();
			const bool bBlocked = World->LineTraceSingleByChannel(LOSHit, BotEye, DecoyTargetChest, ECC_Visibility, LOSParams);
			if (!bBlocked || LOSHit.GetActor() == this || DistToDecoy <= 900.0f)
			{
				BotChar->NotifyBaitedByDecoy(this, 2.5f);
			}
		}
	}
}

void AFPSFermiDecoyActor::SetSprintDirection(const FVector& NewDir)
{
	SprintDirection = NewDir.GetSafeNormal2D();
	if (SprintDirection.IsNearlyZero())
	{
		SprintDirection = FVector::ForwardVector;
	}
	SetActorRotation(SprintDirection.Rotation());
}

float AFPSFermiDecoyActor::TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser)
{
	AActor* Attacker = DamageCauser ? DamageCauser : (EventInstigator ? EventInstigator->GetPawn() : nullptr);
	OnDecoyHit(Attacker, GetActorLocation());
	return DamageAmount;
}

void AFPSFermiDecoyActor::OnDecoyHit(AActor* AttackerActor, const FVector& HitLocation)
{
	if (bHasShattered)
	{
		return;
	}
	bHasShattered = true;

	UWorld* World = GetWorld();
	if (!World)
	{
		Destroy();
		return;
	}

	// 1. Decoy Hit Triangulation: Mark shooter's position on radar for 3.0s
	if (AttackerActor && AttackerActor != GetOwner())
	{
		if (UFPSRadarSubsystem* Radar = World->GetSubsystem<UFPSRadarSubsystem>())
		{
			// Force hostile gunfire acoustic signature on enemy channel
			Radar->ReportGunfire(AttackerActor, AttackerActor->GetActorLocation(), EFPSPlayerTeam::Bravo, false);
		}

		if (AFPSCharacter* OwnerChar = Cast<AFPSCharacter>(GetOwner()))
		{
			if (UFPSHUDWidget* HUD = OwnerChar->GetActiveHUDWidget())
			{
				// Directional hit blip toward the baited enemy shooter
				HUD->AddDirectionalIndicator(AttackerActor->GetActorLocation(), 2.8f, EThreatIndicatorType::Gunfire);
			}
			OwnerChar->AwardCombatAccolade(TEXT("🎯 DECOY TRIANGULATION (+50 GOLD)"), 50, FLinearColor(0.0f, 0.90f, 1.0f));
		}
	}

	// 2. Bright Cyan Hologram Shatter Flash
	if (BaseEmitterRing && BaseEmitterRing->GetMaterial(0))
	{
		if (UMaterialInstanceDynamic* RingMID = Cast<UMaterialInstanceDynamic>(BaseEmitterRing->GetMaterial(0)))
		{
			RingMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.0f, 10.0f, 10.0f, 1.0f));
		}
	}

	Destroy();
}

void AFPSFermiDecoyActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SecondaryBubble && IsValid(SecondaryBubble))
	{
		SecondaryBubble->Destroy();
		SecondaryBubble = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
