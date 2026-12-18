#include "Mission/FPSMissionPlayerComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Character/FPSCharacter.h"
#include "Character/FPSOperatorAnimInstance.h"
#include "Character/FPSOperatorCameraComponent.h"
#include "Combat/FPSHealthComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Inventory/FPSInventoryComponent.h"
#include "Mission/FPSCampaignSave.h"
#include "Mission/FPSCompanion.h"
#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionGameState.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Mission/FPSMissionTravel.h"
#include "Net/UnrealNetwork.h"
#include "Settings/FPSGraphicsOptions.h"
#include "Weapons/FPSWeaponBase.h"

namespace MissionPlayer
{
	constexpr float HealAfter = 5.0f;
	constexpr float HealPerSecond = 14.0f;
	constexpr float DoorReach = 300.0f;  // a little more than FindUsable allows: the server is a step behind

	AFPSMissionAtmosphere* FindAtmosphere(const UWorld* World)
	{
		TActorIterator<AFPSMissionAtmosphere> It(World);
		return It ? *It : nullptr;
	}
}

UFPSMissionPlayerComponent::UFPSMissionPlayerComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UFPSMissionPlayerComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// The owner sets both at once, without waiting for the server.
	DOREPLIFETIME_CONDITION(UFPSMissionPlayerComponent, bUsing, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UFPSMissionPlayerComponent, bLightOn, COND_SkipOwner);
}

AFPSCharacter* UFPSMissionPlayerComponent::GetOperator() const
{
	return Cast<AFPSCharacter>(GetOwner());
}

float UFPSMissionPlayerComponent::GetToastAge() const
{
	return GetWorld() ? float(GetWorld()->GetTimeSeconds() - ToastAt) : 100.0f;
}

void UFPSMissionPlayerComponent::BeginPlay()
{
	Super::BeginPlay();
	AFPSCharacter* Operator = GetOperator();
	APlayerController* Player = Operator ? Cast<APlayerController>(Operator->GetController()) : nullptr;
	if (Player && Player->IsLocalController())
	{
		SetUpOwnPlayer(*Operator, *Player);  // at once, so nobody sees the standard weapons first
	}
}

void UFPSMissionPlayerComponent::SetUpOwnPlayer(AFPSCharacter& Operator, APlayerController& Player)
{
	bSetUp = true;
	Operator.UseLevelExposure();  // the moods and night vision set it
	AFPSMissionGameState* State = AFPSMissionGameState::Get(this);
	Operator.InventoryComponent->UseLoadout(State ? State->GetLoadout() : UFPSCampaignSave::Get().Loadout);
	// A dead operator's input stays disabled on the controller's pawn only; make sure the new one listens.
	Operator.EnableInput(&Player);
	if (AFPSMissionAtmosphere* Atmosphere = MissionPlayer::FindAtmosphere(GetWorld()))
	{
		Atmosphere->SnapNextFrame();
	}
	if (State)
	{
		State->ShowScreen(&Player);
		if (State->bLightWasOn)
		{
			bLightOn = true;
			ServerSetLight(true);
		}
	}
}

void UFPSMissionPlayerComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AFPSCharacter* Operator = GetOperator();
	if (!Operator)
	{
		return;
	}
	UpdateLight(*Operator);
	if (Operator->IsDead())
	{
		bUsing = false;
		return;
	}

	APlayerController* Player = Cast<APlayerController>(Operator->GetController());
	if (Player && Player->IsLocalController())
	{
		if (!bSetUp)
		{
			SetUpOwnPlayer(*Operator, *Player);  // on a client the operator can be there before its controller
		}
		ReadKeys(*Operator, *Player);
		const FVector Feet = Operator->GetActorLocation() - FVector(0.0f, 0.0f, Operator->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		if (const FVector Push = AFPSMissionWater::PushAt(GetWorld(), Feet); !Push.IsNearlyZero())
		{
			Operator->AddMovementInput(Push);
		}
	}
	if (Operator->HasAuthority())
	{
		Heal(*Operator, DeltaTime);
	}

	// Your own rifle is suppressed, so the jungle can be cleared quietly; the other weapons, and one you took, wake everyone up.
	const AFPSMissionGameState* State = AFPSMissionGameState::Get(this);
	if (AFPSWeaponBase* Rifle = State && State->HasHappened(AFPSMissionGameState::ArmedEvent) ? nullptr : Operator->InventoryComponent ? Operator->InventoryComponent->GetPrimaryWeapon() : nullptr)
	{
		Rifle->bIsSuppressed = true;
	}

	const UFPSCompanionComponent* Other = bUsing ? UFPSCompanionComponent::Find(GetWorld()) : nullptr;
	if (Other && Other->CanBeHelpedBy(Operator))
	{
		if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Operator))
		{
			Anim->ReachFor(Other->GetPerson()->GetActorLocation() - FVector(0.0f, 0.0f, 50.0f));
		}
	}
	else if (bUsing && State && State->IsGoalInReach(Operator))
	{
		if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Operator))
		{
			Anim->ReachFor(State->FindZone(State->GetZoneIndex())->GoalPoint);
		}
	}
	else if (const AFPSMissionFind* Find = bUsing ? AFPSMissionFind::FindUsable(GetWorld(), Operator->GetActorLocation(), FVector::ZeroVector) : nullptr; Find && Find->IsTarget())
	{
		if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(Operator))
		{
			Anim->ReachFor(Find->GetMiddle());
		}
	}
}

void UFPSMissionPlayerComponent::ReadKeys(AFPSCharacter& Operator, APlayerController& Player)
{
	AFPSMissionGameState* State = AFPSMissionGameState::Get(this);
	if (!State)
	{
		return;
	}
	if (State->HasWon())
	{
		if (Player.WasInputKeyJustPressed(EKeys::Enter) && Operator.HasAuthority())
		{
			FPSMissionTravel::Restart(this);  // for everybody, so only the host
		}
		else if (Player.WasInputKeyJustPressed(EKeys::BackSpace))
		{
			FPSMissionTravel::OpenMenu(this);
		}
		return;
	}

	if (Player.WasInputKeyJustPressed(EKeys::F))
	{
		bLightOn = !bLightOn;
		State->bLightWasOn = bLightOn;
		ServerSetLight(bLightOn);
	}
	if (Player.WasInputKeyJustPressed(EKeys::N))
	{
		if (AFPSMissionAtmosphere* Atmosphere = MissionPlayer::FindAtmosphere(GetWorld()))
		{
			Atmosphere->SetNightVision(!Atmosphere->IsNightVisionOn());
		}
	}

	const UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld());
	if (Other && Other->IsAlong() && Player.WasInputKeyJustPressed(EKeys::H))
	{
		ServerCallCompanion();
	}

	const bool bHeld = Player.IsInputKeyDown(EKeys::E) || bAutoUse;
	if (bHeld != bUsing)
	{
		bUsing = bHeld;
		ServerSetUsing(bHeld);
	}

	UsePrompt.Reset();
	if (State->IsGoalInReach(&Operator) || (Other && Other->CanBeHelpedBy(&Operator)))
	{
		return;  // a goal in reach has the key, and so has somebody who is down
	}
	if (AFPSMissionFind* Find = AFPSMissionFind::FindUsable(GetWorld(), Operator.GetActorLocation(), Player.GetControlRotation().Vector()))
	{
		if (Find->IsTarget())
		{
			return;  // held, and the target itself keeps the time
		}
		UsePrompt = TEXT("[E]  TAKE THE ") + Find->Label;
		if (Player.WasInputKeyJustPressed(EKeys::E))
		{
			Take(*Find);
		}
		return;
	}
	AFPSMissionDoor* Door = AFPSMissionDoor::FindUsable(GetWorld(), Operator.GetActorLocation(), Player.GetControlRotation().Vector());
	if (!Door)
	{
		return;
	}
	UsePrompt = Door->GetPrompt();
	if (Player.WasInputKeyJustPressed(EKeys::E))
	{
		ServerUseDoor(Door);
		if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(&Operator))
		{
			Anim->ReachFor(Door->GetHandPoint(Operator.GetActorLocation()), 0.5f);
		}
	}
}

void UFPSMissionPlayerComponent::ServerSetUsing_Implementation(bool bHeld)
{
	bUsing = bHeld;
}

void UFPSMissionPlayerComponent::ServerSetLight_Implementation(bool bOn)
{
	bLightOn = bOn;
}

void UFPSMissionPlayerComponent::ServerUseDoor_Implementation(AFPSMissionDoor* Door)
{
	const AFPSCharacter* Operator = GetOperator();
	if (!Door || !Operator || Operator->IsDead())
	{
		return;
	}
	if (FVector::Dist(Door->GetCenter(), Operator->GetActorLocation()) < MissionPlayer::DoorReach)
	{
		MulticastReach(Door->GetHandPoint(Operator->GetActorLocation()));
		Door->Use();
	}
}

void UFPSMissionPlayerComponent::ServerCallCompanion_Implementation()
{
	AFPSCharacter* Operator = GetOperator();
	UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld());
	if (!Other || !Operator || Operator->IsDead() || Other->IsDown())
	{
		return;
	}
	Other->Call(Operator);
	ShowToast(Other->GetCompanionName() + (Other->GetState() == EFPSCompanionState::Waiting ? TEXT(" WAITS HERE") : TEXT(" FOLLOWS YOU")));
}

void UFPSMissionPlayerComponent::Take(AFPSMissionFind& Find)
{
	if (UFPSOperatorAnimInstance* Anim = UFPSOperatorAnimInstance::Get(GetOperator()))
	{
		Anim->ReachFor(Find.GetMiddle(), 0.5f);
	}
	ServerTake(&Find);
}

void UFPSMissionPlayerComponent::ServerTake_Implementation(AFPSMissionFind* Find)
{
	const AFPSCharacter* Operator = GetOperator();
	if (!Find || Find->IsFound() || Find->IsTarget() || !Operator || Operator->IsDead() || FVector::Dist(Find->GetMiddle(), Operator->GetActorLocation()) > MissionPlayer::DoorReach)
	{
		return;
	}
	MulticastReach(Find->GetMiddle());
	AFPSMissionSetPiece::Raise(this, Find->FoundEvent);
	int32 Found = 0;
	const int32 Total = AFPSMissionFind::Count(GetWorld(), Find->Zone, Found);
	ShowToast(FString::Printf(TEXT("FOUND  //  %s  %d/%d"), *Find->Label, Found, Total));
}

void UFPSMissionPlayerComponent::MulticastReach_Implementation(FVector_NetQuantize Point)
{
	const AFPSCharacter* Operator = GetOperator();
	if (UFPSOperatorAnimInstance* Anim = Operator && !Operator->IsLocallyControlled() ? UFPSOperatorAnimInstance::Get(Operator) : nullptr)
	{
		Anim->ReachFor(FVector(Point), 0.5f);
	}
}

void UFPSMissionPlayerComponent::ClientToast_Implementation(const FString& Text)
{
	ToastText = Text;
	ToastAt = GetWorld()->GetTimeSeconds();
}

void UFPSMissionPlayerComponent::Heal(AFPSCharacter& Operator, float DeltaTime)
{
	// Plates recharge by themselves; in a mission health does too, after a few quiet seconds.
	UFPSHealthComponent* Health = Operator.GetHealthComponent();
	if (!Health)
	{
		return;
	}
	const float Total = Health->GetCurrentHealth() + Health->GetCurrentShield();
	HealDelay = Total < LastHealth - 0.5f ? MissionPlayer::HealAfter : FMath::Max(0.0f, HealDelay - DeltaTime);
	if (HealDelay <= 0.0f && Health->GetCurrentHealth() < Health->MaxHealth)
	{
		Health->Heal(MissionPlayer::HealPerSecond * DeltaTime);
	}
	LastHealth = Health->GetCurrentHealth() + Health->GetCurrentShield();
}

void UFPSMissionPlayerComponent::UpdateLight(AFPSCharacter& Operator)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const AFPSMissionAtmosphere* Atmosphere = MissionPlayer::FindAtmosphere(GetWorld());
	if (!Light)
	{
		// AFPSMissionAtmosphere::SetGraphics looks for this name.
		Light = NewObject<USpotLightComponent>(&Operator, TEXT("MissionFlashlight"));
		Light->SetupAttachment(Operator.FollowCamera);
		Light->RegisterComponent();
		Light->SetIntensityUnits(ELightUnits::Unitless);
		Light->SetIntensity(9000.0f);
		Light->SetAttenuationRadius(2600.0f);
		Light->SetVolumetricScatteringIntensity(2.0f);
		Light->SetInnerConeAngle(10.0f);
		Light->SetOuterConeAngle(24.0f);
		Light->SetLightColor(FLinearColor(1.0f, 0.95f, 0.85f));
		Light->SetCastShadows(UFPSGraphicsOptions::IsWanted(EFPSGraphicsOption::Shadows));
	}
	const bool bShow = bLightOn;
	if (Light->IsVisible() != bShow)
	{
		Light->SetVisibility(bShow);
	}
	if (!bShow)
	{
		return;
	}
	if (Atmosphere)
	{
		Light->SetIntensity(Atmosphere->FlashlightIntensity);
	}
	if (Operator.IsLocallyControlled())
	{
		// The light starts in front of the operator, so it doesn't light their own back.
		Light->SetRelativeLocation(FVector(Operator.OperatorCamera->GetArmLength() + 40.0f, -20.0f, -15.0f));
	}
	else
	{
		// Someone else's camera is not kept up to date here: from the chest, where they aim.
		const FRotator Aim = Operator.GetBaseAimRotation();
		Light->SetWorldLocationAndRotation(Operator.GetActorLocation() + FVector(0.0f, 0.0f, 35.0f) + Aim.Vector() * 45.0f, Aim);
	}
}
