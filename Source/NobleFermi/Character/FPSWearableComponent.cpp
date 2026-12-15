#include "Character/FPSWearableComponent.h"
#include "Character/FPSCharacter.h"
#include "AnimationRuntime.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Containers/Ticker.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformFileManager.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	const TCHAR* WearablesPath = TEXT("/Game/NobleFermi/Wearables");
	constexpr int32 MaxWorn = 12;
	const FName WearableTag(TEXT("Wearable"));

	/** Parses "F,R,U,Yaw,Pitch,Roll[,Scale]" (the -NFHelmet format) into a placement. */
	bool ParsePlacement(const FString& Values, FTransform& Out)
	{
		TArray<FString> Parts;
		Values.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() < 6)
		{
			return false;
		}
		Out.SetLocation(FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])));
		Out.SetRotation(FRotator(FCString::Atof(*Parts[4]), FCString::Atof(*Parts[3]), FCString::Atof(*Parts[5])).Quaternion());
		Out.SetScale3D(FVector(Parts.Num() >= 7 ? FCString::Atof(*Parts[6]) : 1.0f));
		return true;
	}
}

UFPSWearableComponent::UFPSWearableComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UFPSWearableComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UFPSWearableComponent, Worn);
}

UFPSWearableDefinition* UFPSWearableComponent::FindDefinition(const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("DA_Wear_%s"), *Name.TrimStartAndEnd());
	return LoadObject<UFPSWearableDefinition>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), WearablesPath, *Asset, *Asset));
}

void UFPSWearableComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		TArray<UFPSWearableDefinition*> Defaults;
		for (const TSoftObjectPtr<UFPSWearableDefinition>& Item : DefaultWearables)
		{
			if (UFPSWearableDefinition* Loaded = Item.LoadSynchronous())
			{
				Defaults.Add(Loaded);
			}
		}
		SetWorn(Defaults);
	}

	// The pawn is possessed after BeginPlay, on a client often many seconds later; check once a second and apply the
	// local player's choice when this pawn is theirs. Bots and other players' pawns stop checking after 3 minutes.
	GetWorld()->GetTimerManager().SetTimer(LocalSetupTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const APawn* Pawn = Cast<APawn>(GetOwner());
		if (++LocalSetupChecks > 180 || !Pawn)
		{
			GetWorld()->GetTimerManager().ClearTimer(LocalSetupTimer);
			return;
		}
		if (!Pawn->IsLocallyControlled())
		{
			return;
		}
		GetWorld()->GetTimerManager().ClearTimer(LocalSetupTimer);
		FString SetArg;
		if (FParse::Value(FCommandLine::Get(), TEXT("NFWearSet="), SetArg, /*bShouldStopOnSeparator=*/ false))
		{
			TArray<FString> Names;
			SetArg.ParseIntoArray(Names, TEXT(","));
			TArray<UFPSWearableDefinition*> Items;
			for (const FString& Name : Names)
			{
				if (UFPSWearableDefinition* Item = FindDefinition(Name))
				{
					Items.Add(Item);
				}
				else
				{
					UE_LOG(LogTemp, Warning, TEXT("[Wear] no wearable named %s (looked for %s/DA_Wear_%s)"), *Name, WearablesPath, *Name);
				}
			}
			if (Pawn->HasAuthority())
			{
				SetWorn(Items);
			}
			else
			{
				ServerSetWorn(Items);
			}
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("NFWearShots")) || FCString::Strifind(FCommandLine::Get(), TEXT("NFWearShots=")))
		{
			RunFittingShots();
		}
	}), 1.0f, true);
}

void UFPSWearableComponent::ServerSetWorn_Implementation(const TArray<UFPSWearableDefinition*>& Items)
{
	// SanitizeSet enforces the slot rules and the item count, so a client can't put on more than one item per slot.
	SetWorn(Items);
}

void UFPSWearableComponent::SetWorn(const TArray<UFPSWearableDefinition*>& Items)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	const TArray<UFPSWearableDefinition*> Clean = SanitizeSet(Items);
	Worn.Reset();
	for (UFPSWearableDefinition* Item : Clean)
	{
		Worn.Add(Item);
	}
	RefreshAttachments();
}

void UFPSWearableComponent::OnRep_Worn()
{
	RefreshAttachments();
}

TArray<UFPSWearableDefinition*> UFPSWearableComponent::SanitizeSet(const TArray<UFPSWearableDefinition*>& Items)
{
	TArray<UFPSWearableDefinition*> Kept;
	TSet<EFPSWearableSlot> Used;
	TSet<EFPSWearableSlot> Excluded;
	for (UFPSWearableDefinition* Item : Items)
	{
		if (!Item || Kept.Num() >= MaxWorn || Used.Contains(Item->Slot) || Excluded.Contains(Item->Slot))
		{
			continue;
		}
		bool bConflict = false;
		for (EFPSWearableSlot Slot : Item->Excludes)
		{
			bConflict |= Used.Contains(Slot);
		}
		if (bConflict)
		{
			continue;
		}
		Kept.Add(Item);
		Used.Add(Item->Slot);
		Excluded.Append(Item->Excludes);
	}
	Kept.RemoveAll([&Used](const UFPSWearableDefinition* Item) { return Item->bRequiresSlot && !Used.Contains(Item->RequiredSlot); });
	return Kept;
}

bool UFPSWearableComponent::IsSlotWorn(EFPSWearableSlot Slot) const
{
	return Worn.ContainsByPredicate([Slot](const UFPSWearableDefinition* Item) { return Item && Item->Slot == Slot; });
}

int32 UFPSWearableComponent::GetNumAttached() const
{
	int32 Count = 0;
	for (const UStaticMeshComponent* Comp : Attached)
	{
		Count += (Comp && Comp->GetStaticMesh()) ? 1 : 0;
	}
	return Count;
}

USkeletalMeshComponent* UFPSWearableComponent::GetBodyMesh() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return Character ? Character->GetMesh() : nullptr;
}

FTransform UFPSWearableComponent::GetPlacement(const UFPSWearableDefinition* Item) const
{
	FTransform Placement = Item->Placement;
	FString Overrides;
	if (FParse::Value(FCommandLine::Get(), TEXT("NFWear="), Overrides, /*bShouldStopOnSeparator=*/ false))
	{
		TArray<FString> Entries;
		Overrides.ParseIntoArray(Entries, TEXT(";"));
		for (const FString& Entry : Entries)
		{
			FString Name, Values;
			if (Entry.Split(TEXT(":"), &Name, &Values) && FName(*Name.TrimStartAndEnd()) == Item->WearableName)
			{
				ParsePlacement(Values, Placement);
			}
		}
	}
	return Placement;
}

bool UFPSWearableComponent::PlacementToBoneSpace(const USkeletalMeshComponent* Body, FName Bone, const FTransform& Placement, FTransform& OutOnBone)
{
	const USkeletalMesh* BodyMesh = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	if (!BodyMesh)
	{
		return false;
	}
	const FReferenceSkeleton& RefSkeleton = BodyMesh->GetRefSkeleton();
	const int32 BoneIndex = RefSkeleton.FindBoneIndex(Bone);
	if (BoneIndex == INDEX_NONE)
	{
		return false;
	}
	// The bone's own axes are arbitrary; the placement is in the character's frame as seen in component space in the
	// reference pose (the body mesh is usually turned -90 yaw inside the capsule), converted to the bone here.
	const FTransform BoneRef = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, BoneIndex);
	const FQuat CharacterToComponent = Body->GetRelativeRotation().Quaternion().Inverse();
	const FTransform InComponent(CharacterToComponent * Placement.GetRotation(),
		BoneRef.GetLocation() + CharacterToComponent.RotateVector(Placement.GetLocation()), Placement.GetScale3D());
	OutOnBone = InComponent.GetRelativeTransform(BoneRef);
	return true;
}

void UFPSWearableComponent::RefreshAttachments()
{
	for (UStaticMeshComponent* Comp : Attached)
	{
		if (Comp)
		{
			Comp->DestroyComponent();
		}
	}
	Attached.Reset();

	USkeletalMeshComponent* Body = GetBodyMesh();
	AActor* Owner = GetOwner();
	if (!Body || !Owner || !Body->GetSkeletalMeshAsset())
	{
		return;
	}

	TArray<FString> Report;
	for (const UFPSWearableDefinition* Item : Worn)
	{
		UStaticMesh* Mesh = Item ? Item->Mesh.LoadSynchronous() : nullptr;
		FTransform OnBone;
		if (!Mesh || !PlacementToBoneSpace(Body, Item->Bone, GetPlacement(Item), OnBone))
		{
			UE_LOG(LogTemp, Warning, TEXT("[Wear] %s: can't attach %s (mesh %s, bone %s)"), *Owner->GetName(), *GetNameSafe(Item),
				Mesh ? TEXT("ok") : TEXT("missing"), Item ? *Item->Bone.ToString() : TEXT("-"));
			continue;
		}
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
		Comp->SetStaticMesh(Mesh);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(true);
		Comp->ComponentTags.Add(WearableTag);
		Comp->SetupAttachment(Body, Item->Bone);
		Comp->SetRelativeTransform(OnBone);
		Comp->RegisterComponent();
		Attached.Add(Comp);
		Report.Add(FString::Printf(TEXT("%s on %s"), *Item->WearableName.ToString(), *Item->Bone.ToString()));
	}

	// A worn head item replaces the built-in operator helmet; without one the built-in helmet comes back.
	if (AFPSCharacter* Character = Cast<AFPSCharacter>(Owner))
	{
		if (IsSlotWorn(EFPSWearableSlot::Head))
		{
			if (Character->BallisticHelmetMesh)
			{
				Character->BallisticHelmetMesh->SetVisibility(false);
				Character->BallisticHelmetMesh->SetHiddenInGame(true);
			}
		}
		else if (Character->UsesSampleLocomotion())
		{
			Character->AttachOperatorHelmet();
		}
	}
	if (Report.Num() > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[Wear] %s wears %s"), *Owner->GetName(), *FString::Join(Report, TEXT(", ")));
	}
}

void UFPSWearableComponent::RunFittingShots()
{
	UWorld* World = GetWorld();
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!World || !Character)
	{
		return;
	}
	float Delay = 8.0f;
	FParse::Value(FCommandLine::Get(), TEXT("NFWearShots="), Delay);

	const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Screenshots"), TEXT("WearFit"));
	FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir);

	// A scene capture renders on its own, so the player's camera and HUD stay out of the shots.
	UTextureRenderTarget2D* Target = UKismetRenderingLibrary::CreateRenderTarget2D(World, 1280, 960, RTF_RGBA8);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ASceneCapture2D* Capture = World->SpawnActor<ASceneCapture2D>(Params);
	if (!Target || !Capture)
	{
		return;
	}
	USceneCaptureComponent2D* Comp = Capture->GetCaptureComponent2D();
	Comp->TextureTarget = Target;
	Comp->CaptureSource = SCS_FinalColorLDR;
	Comp->bCaptureEveryFrame = true;
	Comp->FOVAngle = 40.0f;

	// A key light that travels with the camera, so a view against the sun isn't a silhouette.
	APointLight* Key = World->SpawnActor<APointLight>(Params);
	if (Key)
	{
		Key->PointLightComponent->SetMobility(EComponentMobility::Movable);
		Key->PointLightComponent->SetIntensityUnits(ELightUnits::Lumens);
		Key->PointLightComponent->SetIntensity(4000.0f);
		Key->PointLightComponent->SetAttenuationRadius(1200.0f);
		Key->PointLightComponent->SetCastShadows(false);
	}

	struct FView { const TCHAR* Name; float Yaw; bool bClose; };
	static const FView Views[] = {
		{ TEXT("body_front"), 0.0f, false }, { TEXT("body_front_right"), 45.0f, false }, { TEXT("body_right"), 90.0f, false },
		{ TEXT("body_back"), 180.0f, false }, { TEXT("body_left"), 270.0f, false },
		{ TEXT("head_front"), 0.0f, true }, { TEXT("head_front_right"), 45.0f, true }, { TEXT("head_right"), 90.0f, true },
		{ TEXT("head_back"), 180.0f, true }, { TEXT("head_left"), 270.0f, true },
	};

	// Frame-stepped, not timed: frames can take seconds here, and a timed sequence would export before the capture
	// has rendered the new view. Each view: move the camera, let it render a few frames, export.
	struct FShotState { int32 View = -1; int32 FramesLeft = 0; double StartAt = 0.0; };
	TSharedRef<FShotState> State = MakeShared<FShotState>();
	State->StartAt = World->GetTimeSeconds() + Delay;
	TWeakObjectPtr<UFPSWearableComponent> WeakThis(this);
	TWeakObjectPtr<ASceneCapture2D> WeakCapture(Capture);
	TWeakObjectPtr<APointLight> WeakKey(Key);
	TWeakObjectPtr<UTextureRenderTarget2D> WeakTarget(Target);
	constexpr int32 FramesPerView = 4;
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis, WeakCapture, WeakKey, WeakTarget, State, Dir](float) -> bool
	{
		UFPSWearableComponent* Self = WeakThis.Get();
		ACharacter* C = Self ? Cast<ACharacter>(Self->GetOwner()) : nullptr;
		ASceneCapture2D* Cap = WeakCapture.Get();
		if (!C || !C->GetMesh() || !Cap || !WeakTarget.IsValid() || !Self->GetWorld())
		{
			return false;
		}
		if (Self->GetWorld()->GetTimeSeconds() < State->StartAt)
		{
			return true;
		}
		if (State->View >= 0 && --State->FramesLeft > 0)
		{
			return true;
		}
		if (State->View >= 0)
		{
			UKismetRenderingLibrary::ExportRenderTarget(Self, WeakTarget.Get(), Dir, FString::Printf(TEXT("%s.png"), Views[State->View].Name));
		}
		if (++State->View >= (int32)UE_ARRAY_COUNT(Views))
		{
			UE_LOG(LogTemp, Log, TEXT("[WearFit] done, exiting"));
			FGenericPlatformMisc::RequestExit(false);
			return false;
		}
		const FView& View = Views[State->View];
		// Yaw 0 looks at the operator's face; the angle goes round to the operator's right.
		const FVector Focus = View.bClose ? C->GetMesh()->GetSocketLocation(TEXT("head")) + FVector(0.0f, 0.0f, 4.0f)
			: C->GetActorLocation() + FVector(0.0f, 0.0f, 5.0f);
		const float Distance = View.bClose ? 95.0f : 300.0f;
		const FRotator Around(0.0f, C->GetActorRotation().Yaw + View.Yaw, 0.0f);
		const FVector Eye = Focus + Around.Vector() * Distance + FVector(0.0f, 0.0f, View.bClose ? 8.0f : 20.0f);
		Cap->SetActorLocationAndRotation(Eye, (Focus - Eye).Rotation());
		if (APointLight* K = WeakKey.Get())
		{
			K->SetActorLocation(Eye + FVector(0.0f, 0.0f, 60.0f));
		}
		State->FramesLeft = FramesPerView;
		return true;
	}), 0.0f);
	UE_LOG(LogTemp, Log, TEXT("[WearFit] capturing %d views in %.0f s to %s"), (int32)UE_ARRAY_COUNT(Views), Delay, *Dir);
}
