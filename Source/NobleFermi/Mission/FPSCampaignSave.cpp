#include "Mission/FPSCampaignSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	const TCHAR* SlotName()
	{
		return FApp::IsUnattended() ? TEXT("CampaignTest") : TEXT("Campaign");
	}
}

UFPSCampaignSave& UFPSCampaignSave::Get()
{
	static UFPSCampaignSave* Instance = nullptr;
	if (!Instance)
	{
		Instance = Cast<UFPSCampaignSave>(UGameplayStatics::LoadGameFromSlot(SlotName(), 0));
		if (!Instance)
		{
			Instance = NewObject<UFPSCampaignSave>();
		}
		Instance->AddToRoot();

		FString Override;
		if (FParse::Value(FCommandLine::Get(), TEXT("NFLoadout="), Override, false))
		{
			TArray<FString> Names;
			Override.ParseIntoArray(Names, TEXT(","), false);
			Instance->Loadout.Items.Reset();
			for (const FString& Name : Names)
			{
				Instance->Loadout.Items.Add(FName(*Name));
			}
		}
		Instance->Loadout.Clean();
	}
	return *Instance;
}

void UFPSCampaignSave::Save()
{
	if (!UGameplayStatics::SaveGameToSlot(this, SlotName(), 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Campaign] could not write the save game %s"), SlotName());
	}
}

void UFPSCampaignSave::RecordWin(FName MissionId, float Seconds, int32 Deaths)
{
	FFPSMissionRecord& Record = Records.FindOrAdd(MissionId);
	const bool bFirst = Record.TimesFinished++ == 0;
	Record.BestSeconds = bFirst ? Seconds : FMath::Min(Record.BestSeconds, Seconds);
	Record.FewestDeaths = bFirst ? Deaths : FMath::Min(Record.FewestDeaths, Deaths);
	UE_LOG(LogTemp, Log, TEXT("[Campaign] %s finished %d times, best %.0fs, fewest deaths %d"), *MissionId.ToString(), Record.TimesFinished, Record.BestSeconds, Record.FewestDeaths);
	Save();
}
