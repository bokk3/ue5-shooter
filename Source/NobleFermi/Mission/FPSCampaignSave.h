#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/FPSLoadout.h"
#include "FPSCampaignSave.generated.h"

/** How a finished mission went, at its best. */
USTRUCT()
struct FFPSMissionRecord
{
	GENERATED_BODY()

	UPROPERTY()
	float BestSeconds = 0.0f;

	UPROPERTY()
	int32 FewestDeaths = 0;

	UPROPERTY()
	int32 TimesFinished = 0;
};

/**
 * What the single-player game remembers, in Saved/SaveGames/Campaign.sav: the loadout and the finished missions. The menu and the
 * mission can be two processes (see FPSMissionTravel), so this file is also how the loadout gets from one to the other.
 * Test runs (-unattended) use their own file. -NFLoadout=W02_VK74,,W07_Kestrel357,... overrides the loadout in a test, in slot order.
 */
UCLASS()
class NOBLEFERMI_API UFPSCampaignSave : public USaveGame
{
	GENERATED_BODY()

public:
	static UFPSCampaignSave& Get();

	void Save();

	void RecordWin(FName MissionId, float Seconds, int32 Deaths);

	const FFPSMissionRecord* FindRecord(FName MissionId) const { return Records.Find(MissionId); }

	UPROPERTY()
	FFPSLoadout Loadout;

	/** The mission that was started last; the menu opens on it. */
	UPROPERTY()
	FName LastMission;

private:
	UPROPERTY()
	TMap<FName, FFPSMissionRecord> Records;
};
