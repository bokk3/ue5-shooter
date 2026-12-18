#include "Mission/FPSMissionGameState.h"

#include "Character/FPSCharacter.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Inventory/FPSLoadout.h"
#include "Mission/FPSCampaignSave.h"
#include "Mission/FPSCompanion.h"
#include "Mission/FPSMissionActors.h"
#include "Mission/FPSMissionLines.h"
#include "Mission/FPSMissionList.h"
#include "Mission/FPSMissionPlayerComponent.h"
#include "Mission/FPSMissionSetPieces.h"
#include "Mission/FPSMissionWidget.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "RHIGlobals.h"
#include "Settings/FPSGraphicsOptions.h"

const FName AFPSMissionGameState::ArmedEvent(TEXT("Armed"));
const FName AFPSMissionGameState::SniperRifleEvent(TEXT("SniperRifle"));
const FName AFPSMissionGameState::DecoyEvent(TEXT("Decoy"));

namespace MissionState
{
	constexpr float DetectionSteps = 50.0f;
	constexpr int32 DecoyMission = 5;
	constexpr int32 SwapMission = 7;
	constexpr float DecoyHintAfter = 6.0f;

	bool IsFinished(const FFPSMissionInfo& Mission)
	{
		const FFPSMissionRecord* Record = UFPSCampaignSave::Get().FindRecord(Mission.Id);
		return Record && Record->TimesFinished > 0;
	}
}

bool AFPSMissionGameState::AllowsDecoy() const
{
	const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld());
	return !Mission || Mission->Number > MissionState::DecoyMission || HasHappened(DecoyEvent) || MissionState::IsFinished(*Mission);
}

bool AFPSMissionGameState::AllowsSwap() const
{
	const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld());
	return !Mission || Mission->Number >= MissionState::SwapMission || MissionState::IsFinished(*Mission);
}

void AFPSMissionGameState::BeginPlay()
{
	Super::BeginPlay();
	ApplyLaptopBaseline();
}

void AFPSMissionGameState::ApplyLaptopBaseline() const
{
	// Integrated graphics: the full-screen effects cost about 95 ms a frame on an Intel HD 520 whatever is in view, and this
	// level is lit to do without them (contact shade is painted into the ground, the lights cast no shadows). 10 -> 55 fps.
	// Not r.EyeAdaptationQuality 0: the engine then ignores the exposure too, and with it the moods and night vision.
	if (UFPSGraphicsOptions::GetSystem().bIntegrated && !FParse::Param(FCommandLine::Get(), TEXT("NFFullQuality")))
	{
		for (const TCHAR* Setting : { TEXT("r.AntiAliasingMethod 1"), TEXT("r.ScreenPercentage 70"), TEXT("r.AmbientOcclusionLevels 0"),
			TEXT("r.SSR.Quality 0"), TEXT("r.ReflectionMethod 0"), TEXT("r.SSGI.Enable 0"), TEXT("r.BloomQuality 1"), TEXT("r.LensFlareQuality 0"),
			TEXT("r.Tonemapper.Quality 2"), TEXT("r.ShadowQuality 0") })
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(GetWorld(), Setting);
		}
		UE_LOG(LogTemp, Log, TEXT("[Mission] %s: lean screen effects (-NFFullQuality keeps them)"), *GRHIAdapterName);
	}
}

void AFPSMissionGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AFPSMissionGameState, Leg);
	DOREPLIFETIME(AFPSMissionGameState, Events);
	DOREPLIFETIME(AFPSMissionGameState, StartedAt);
	DOREPLIFETIME(AFPSMissionGameState, GoalSince);
	DOREPLIFETIME(AFPSMissionGameState, GoalStopped);
	DOREPLIFETIME(AFPSMissionGameState, DetectionStep);
	DOREPLIFETIME(AFPSMissionGameState, bInFight);
	DOREPLIFETIME(AFPSMissionGameState, WonAt);
	DOREPLIFETIME(AFPSMissionGameState, Kills);
	DOREPLIFETIME(AFPSMissionGameState, Deaths);
}

AFPSMissionGameState* AFPSMissionGameState::Get(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	return World ? World->GetGameState<AFPSMissionGameState>() : nullptr;
}

// ------------------------------------------------------------------------------------------------------------ server

void AFPSMissionGameState::Start(float SecondsBefore, int32 KillsBefore, int32 DeathsBefore)
{
	StartedAt = Now() - SecondsBefore;
	Kills = KillsBefore;
	Deaths = DeathsBefore;
}

void AFPSMissionGameState::EnterZone(int32 Index)
{
	const AFPSMissionZone* Zone = FindZone(Index);
	Leg.Zone = Index;
	Leg.EnteredAt = Now();
	Leg.bGoalDone = !Zone || Zone->Goal == EFPSMissionGoal::None;
	Leg.GoalDoneAt = 0.0;
	SetGoalClock(0.0f, false);
}

void AFPSMissionGameState::FinishGoal()
{
	Leg.bGoalDone = true;
	Leg.GoalDoneAt = Now();
	SetGoalClock(0.0f, false);
}

void AFPSMissionGameState::SetGoalClock(float Seconds, bool bRunning)
{
	if (bRunning)
	{
		if (GoalSince < 0.0)
		{
			GoalSince = FMath::Max(0.0, Now() - Seconds);
		}
		return;
	}
	GoalSince = -1.0;
	GoalStopped = Seconds;
}

void AFPSMissionGameState::RaiseEvent(FName Event, float Age)
{
	FFPSMissionEvent& Raised = Events.AddDefaulted_GetRef();
	Raised.Name = Event;
	Raised.At = Now() - Age;
	NumApplied = Events.Num();  // first: an event can raise another
	const int32 Removed = Apply(Event, Age);
	UE_LOG(LogTemp, Log, TEXT("[Mission] event %s, %d level pieces removed"), *Event.ToString(), Removed);
}

void AFPSMissionGameState::SetAlarm(float Detection, bool bFight)
{
	DetectionStep = (uint8)FMath::RoundToInt(FMath::Clamp(Detection, 0.0f, 1.0f) * MissionState::DetectionSteps);
	bInFight = bFight;
}

void AFPSMissionGameState::Win()
{
	WonAt = FMath::Max(0.001, Now());
	OnRep_WonAt();
}

// ---------------------------------------------------------------------------------------------------------- every PC

void AFPSMissionGameState::OnRep_Events()
{
	while (NumApplied < Events.Num())
	{
		const FFPSMissionEvent Event = Events[NumApplied++];
		Apply(Event.Name, FMath::Max(0.0f, float(Now() - Event.At)));
	}
}

int32 AFPSMissionGameState::Apply(FName Event, float Age)
{
	// Level pieces react through tags: "Remove:<Event>" (a gate opens) and "Show:<Event>" (a light comes on).
	const FName RemoveTag(*FString::Printf(TEXT("Remove:%s"), *Event.ToString()));
	const FName ShowTag(*FString::Printf(TEXT("Show:%s"), *Event.ToString()));
	int32 Removed = 0;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(RemoveTag))
		{
			It->Destroy();
			++Removed;
			continue;
		}
		if (It->ActorHasTag(ShowTag))
		{
			It->SetActorHiddenInGame(false);
			It->SetActorEnableCollision(true);
		}
		if (AFPSMissionSetPiece* Piece = Cast<AFPSMissionSetPiece>(*It))
		{
			Piece->Hear(Event, Age);
		}
		else if (AFPSMissionAtmosphere* Atmosphere = Cast<AFPSMissionAtmosphere>(*It); Atmosphere && Age < 2.0f)
		{
			Atmosphere->OnMissionEvent(Event);  // lightning: over by now for who joins later
		}
	}
	return Removed;
}

void AFPSMissionGameState::OnRep_WonAt()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();  // the one on this PC
	if (!HasWon() || !Player || !Player->IsLocalController())
	{
		return;
	}
	Player->SetIgnoreMoveInput(true);
	if (const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld()))
	{
		UFPSCampaignSave::Get().RecordWin(Mission->Id, GetElapsed(), Deaths);
	}
}

float AFPSMissionGameState::GetElapsed() const
{
	return float((HasWon() ? WonAt : Now()) - StartedAt);
}

TArray<FName> AFPSMissionGameState::GetEventNames() const
{
	TArray<FName> Names;
	for (const FFPSMissionEvent& Event : Events)
	{
		Names.Add(Event.Name);
	}
	return Names;
}

bool AFPSMissionGameState::HasHappened(FName Event) const
{
	return Events.ContainsByPredicate([Event](const FFPSMissionEvent& One) { return One.Name == Event; });
}

FFPSLoadout AFPSMissionGameState::GetLoadout() const
{
	const FFPSMissionInfo* Mission = FFPSMissionInfo::FindByWorld(GetWorld());
	if (!Mission || !Mission->OnlyGun)
	{
		FFPSLoadout Own = UFPSCampaignSave::Get().Loadout;
		const FName Falcon(TEXT("W03_Falcon50"));
		if (HasHappened(SniperRifleEvent) && !Own.Items.Contains(Falcon))
		{
			Own.Items[(int32)EFPSLoadoutSlot::Large2] = Falcon;
		}
		return Own;
	}
	FFPSLoadout Bare;
	const bool bArmed = Mission->FirstFind && HasHappened(ArmedEvent);
	Bare.Items = { bArmed ? FName(Mission->FirstFind) : FName(NAME_None), NAME_None, FName(Mission->OnlyGun), NAME_None, TEXT("W08_GrenadeM67"), TEXT("W09_Stun9") };
	return Bare;
}

float AFPSMissionGameState::GetGoalSeconds() const
{
	return GoalSince >= 0.0 ? FMath::Max(0.0f, float(Now() - GoalSince)) : GoalStopped;
}

float AFPSMissionGameState::GetTension() const
{
	return bInFight && !HasWon() ? 1.0f : DetectionStep / MissionState::DetectionSteps * 0.7f;
}

AFPSMissionZone* AFPSMissionGameState::FindZone(int32 Index) const
{
	for (TActorIterator<AFPSMissionZone> It(GetWorld()); It; ++It)
	{
		if (It->Index == Index)
		{
			return *It;
		}
	}
	return nullptr;
}

bool AFPSMissionGameState::IsGoalInReach(const AFPSCharacter* Operator) const
{
	return IsAtGoal(Operator) && !IsCompanionMissing();
}

bool AFPSMissionGameState::IsCompanionMissing() const
{
	const AFPSMissionZone* Zone = FindZone(Leg.Zone);
	const UFPSCompanionComponent* Other = Zone && Zone->bNeedsCompanion ? UFPSCompanionComponent::Find(GetWorld()) : nullptr;
	return Other && Other->IsAlong() && (Other->IsDown() || !Other->IsNear(Zone->GoalPoint, CompanionRange));
}

bool AFPSMissionGameState::IsAtGoal(const AFPSCharacter* Operator) const
{
	const AFPSMissionZone* Zone = Leg.bGoalDone || HasWon() ? nullptr : FindZone(Leg.Zone);
	return Zone && Zone->Goal == EFPSMissionGoal::Interact && Operator && !Operator->IsDead()
		&& FVector::Dist(Operator->GetActorLocation(), Zone->GoalPoint) < InteractRange;
}

FFPSMissionView AFPSMissionGameState::GetView(const APlayerController* Viewer) const
{
	const double Time = Now();
	const AFPSCharacter* Operator = Viewer ? Cast<AFPSCharacter>(Viewer->GetPawn()) : nullptr;

	FFPSMissionView View;
	View.MissionAge = float(Time - StartedAt);
	View.Detection = DetectionStep / MissionState::DetectionSteps;
	View.bInFight = bInFight;
	View.Kills = Kills;
	View.Deaths = Deaths;
	View.ElapsedSeconds = GetElapsed();
	View.bWon = HasWon();
	View.WonAge = View.bWon ? float(Time - WonAt) : 0.0f;
	View.bPlayerDead = Operator && Operator->IsDead();
	for (TActorIterator<AFPSMissionAtmosphere> It(GetWorld()); It; ++It)
	{
		View.Title = It->Title;
		View.Subtitle = It->Subtitle;
		break;
	}

	// The newest objective that a zone has; not every zone has one.
	for (int32 Index = Leg.Zone; Index >= 0 && View.Objective.IsEmpty(); --Index)
	{
		const AFPSMissionZone* Zone = FindZone(Index);
		const bool bCurrent = Index == Leg.Zone;
		if (Zone && (!bCurrent || Leg.bGoalDone) && Zone->Goal != EFPSMissionGoal::None && !Zone->ObjectiveAfterGoal.IsEmpty())
		{
			View.Objective = Zone->ObjectiveAfterGoal;
			View.ObjectiveAge = bCurrent ? float(Time - Leg.GoalDoneAt) : 100.0f;
		}
		else if (Zone && !Zone->Objective.IsEmpty())
		{
			View.Objective = Zone->Objective;
			View.ObjectiveAge = bCurrent ? float(Time - Leg.EnteredAt) : 100.0f;
		}
	}

	const AFPSMissionZone* Here = FindZone(Leg.Zone);
	const AFPSMissionFind* Nearest = nullptr;
	if (Here && Here->Goal == EFPSMissionGoal::Collect && !Leg.bGoalDone)
	{
		int32 Found = 0;
		const int32 Total = AFPSMissionFind::Count(GetWorld(), Leg.Zone, Found);
		View.Objective += FString::Printf(TEXT("  %d/%d"), Found, Total);
		for (TActorIterator<AFPSMissionFind> It(GetWorld()); It && Operator; ++It)
		{
			if (It->Zone == Leg.Zone && !It->IsFound() && (!Nearest || FVector::DistSquared(It->GetMiddle(), Operator->GetActorLocation())
				< FVector::DistSquared(Nearest->GetMiddle(), Operator->GetActorLocation())))
			{
				Nearest = *It;
			}
		}
	}

	if (const AFPSMissionZone* Zone = Here)
	{
		View.AreaName = Zone->AreaName;
		View.AreaAge = float(Time - Leg.EnteredAt);
		if (Leg.Zone > 0)
		{
			View.Toast = TEXT("CHECKPOINT  //  +1 FRAG  +1 FLASH");
			View.ToastAge = View.AreaAge;
		}
		if (!Leg.bGoalDone && !View.bWon)
		{
			View.bHasMarker = View.bMarkerIsGoal = true;
			View.Marker = Nearest ? Nearest->GetMiddle() : Zone->GoalPoint;
			View.GoalPrompt = Zone->GoalPrompt;
			View.StayText = Zone->StayText;
			if (Zone->Goal == EFPSMissionGoal::HoldOut)
			{
				View.bHoldPaused = GoalSince < 0.0;
				View.HoldRemaining = FMath::Max(0.0f, Zone->GoalSeconds - GetGoalSeconds());
			}
			else if (IsGoalInReach(Operator))
			{
				View.GoalProgress = FMath::Clamp(GetGoalSeconds() / FMath::Max(0.1f, Zone->GoalSeconds), 0.0f, 1.0f);
			}
		}
		else if (const AFPSMissionZone* Next = FindZone(Leg.Zone + 1))
		{
			View.bHasMarker = true;
			View.Marker = Next->GetActorLocation() + FVector(0.0f, 0.0f, 120.0f);
		}
	}

	if (Here && Here->Goal == EFPSMissionGoal::Collect && !Leg.bGoalDone && !View.bWon)
	{
		AddTargets(View, Operator);
	}

	if (const UFPSMissionPlayerComponent* Own = Operator ? Operator->FindComponentByClass<UFPSMissionPlayerComponent>() : nullptr)
	{
		View.UsePrompt = Own->GetUsePrompt();
		if (Own->GetToastAge() < View.ToastAge)
		{
			View.Toast = Own->GetToast();
			View.ToastAge = Own->GetToastAge();
		}
	}
	for (const FFPSMissionEvent& Event : Events)
	{
		const float Age = float(Time - Event.At) - MissionState::DecoyHintAfter;
		if (Event.Name == DecoyEvent && Age >= 0.0f && Age < View.ToastAge)
		{
			View.Toast = TEXT("[Q]  SENDS YOUR DECOY  //  THEY SHOOT AT IT, NOT AT YOU");
			View.ToastAge = Age;
		}
	}
	AddCompanion(View, Operator);
	AddWords(View);
	return View;
}

void AFPSMissionGameState::AddCompanion(FFPSMissionView& View, const AFPSCharacter* Operator) const
{
	const UFPSCompanionComponent* Other = UFPSCompanionComponent::Find(GetWorld());
	if (!Other || !Other->IsAlong() || HasWon())
	{
		return;
	}
	View.bHasCompanion = true;
	View.bCompanionDown = Other->IsDown();
	View.CompanionPoint = Other->GetMarkerPoint();
	View.CompanionText = Other->GetStatus();
	if (Other->CanBeHelpedBy(Operator))
	{
		View.GoalPrompt = TEXT("GET ") + Other->GetCompanionName() + TEXT(" UP");
		View.GoalProgress = Other->GetHelpProgress();
	}
	else if (IsAtGoal(Operator) && IsCompanionMissing())
	{
		View.UsePrompt = TEXT("WAIT FOR ") + Other->GetCompanionName();
	}
}

void AFPSMissionGameState::AddWords(FFPSMissionView& View) const
{
	double Newest = -1.0;
	for (TActorIterator<AFPSMissionLines> It(GetWorld()); It; ++It)
	{
		for (const FFPSMissionLine& Line : It->Lines)
		{
			const FFPSMissionEvent* Event = Events.FindByPredicate([&Line](const FFPSMissionEvent& One) { return One.Name == Line.Event; });
			const double From = Event ? Event->At + Line.Delay : 0.0;
			const double Age = Now() - From;
			if (Event && Age >= 0.0 && Age < Line.Seconds && From > Newest)
			{
				Newest = From;
				View.Speaker = Line.Speaker.ToString();
				View.Words = Line.Text.ToString();
				View.WordsAge = float(Age);
				View.WordsSeconds = Line.Seconds;
			}
		}
	}
}

void AFPSMissionGameState::AddTargets(FFPSMissionView& View, const AFPSCharacter* Operator) const
{
	const AFPSMissionFind* InReach = Operator && !Operator->IsDead() ? AFPSMissionFind::FindUsable(GetWorld(), Operator->GetActorLocation(), FVector::ZeroVector) : nullptr;
	for (TActorIterator<AFPSMissionFind> It(GetWorld()); It; ++It)
	{
		if (It->Zone != Leg.Zone || !It->IsTarget() || It->IsFound())
		{
			continue;
		}
		if (It->GetMiddle().Equals(View.Marker, 1.0f))
		{
			View.MarkerText = It->MarkerText;
		}
		else
		{
			View.MoreMarkers.Emplace(It->GetMiddle(), It->MarkerText);
		}
		if (It->IsStaying())
		{
			View.HoldRemaining = FMath::Max(0.0f, It->StaySeconds - It->GetSeconds());
			View.bHoldPaused = !It->IsClockRunning();
			View.GoalPrompt = It->StayPrompt;
			View.StayText = It->StayText;
		}
		if (*It == InReach)
		{
			View.GoalPrompt = It->Prompt;
			View.GoalProgress = FMath::Clamp(It->GetSeconds() / It->UseSeconds, 0.0f, 1.0f);
		}
	}
}

void AFPSMissionGameState::ShowScreen(APlayerController* Player)
{
	if (!Screen && Player)
	{
		Screen = CreateWidget<UFPSMissionWidget>(Player, UFPSMissionWidget::StaticClass());
		if (Screen)
		{
			Screen->AddToViewport(5);
		}
	}
}
