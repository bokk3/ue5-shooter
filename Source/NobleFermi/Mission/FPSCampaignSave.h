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

/** The last checkpoint of a mission that isn't finished. */
USTRUCT()
struct FFPSMissionCheckpoint
{
	GENERATED_BODY()

	/** None: there is no checkpoint. */
	UPROPERTY()
	FName Mission;

	UPROPERTY()
	int32 Zone = 0;

	UPROPERTY()
	FString AreaName;

	/** Played so far, so a mission in two sittings still gets its real time. */
	UPROPERTY()
	float Seconds = 0.0f;

	UPROPERTY()
	int32 Kills = 0;

	UPROPERTY()
	int32 Deaths = 0;

	/** Everything that had happened by then, in order: gates that opened, water that rose. */
	UPROPERTY()
	TArray<FName> Events;
};

/**
 * What the single-player game remembers, in Saved/SaveGames/Campaign.sav: the loadout, the finished missions and the last checkpoint. The menu and the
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

	void SaveCheckpoint(const FFPSMissionCheckpoint& NewCheckpoint);

	/** Null when this mission has none. */
	const FFPSMissionCheckpoint* FindCheckpoint(FName MissionId) const { return !MissionId.IsNone() && Checkpoint.Mission == MissionId ? &Checkpoint : nullptr; }

	UPROPERTY()
	FFPSLoadout Loadout;

	/** The mission that was started last; the menu opens on it. */
	UPROPERTY()
	FName LastMission;

private:
	UPROPERTY()
	FFPSMissionCheckpoint Checkpoint;

	UPROPERTY()
	TMap<FName, FFPSMissionRecord> Records;
};
