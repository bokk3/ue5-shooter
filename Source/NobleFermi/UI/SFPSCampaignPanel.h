#pragma once

#include "CoreMinimal.h"
#include "Inventory/FPSLoadout.h"
#include "UI/SFPSMenuParts.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
struct FFPSMissionInfo;

/** The second one: go on from the checkpoint. */
DECLARE_DELEGATE_TwoParams(FFPSOnMissionChosen, const FFPSMissionInfo&, bool);
DECLARE_DELEGATE_OneParam(FFPSOnLoadoutSlotChosen, EFPSLoadoutSlot);

/** The single-player screen: the eight missions, the story of the chosen one, what you carry, and the button that starts it. */
class SFPSCampaignPanel : public SCompoundWidget, protected FFPSMenuKit
{
public:
	SLATE_BEGIN_ARGS(SFPSCampaignPanel) {}
		SLATE_EVENT(FFPSOnMissionChosen, OnPlay)
		SLATE_EVENT(FFPSOnLoadoutSlotChosen, OnLoadout)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Reads the loadout and the records again. Call it when the screen opens. */
	void Refresh();

	/** 1 to 8. */
	void SelectMission(int32 Number);

private:
	TSharedRef<SWidget> MakeStory();
	TSharedRef<SWidget> MakeLoadoutStrip();
	TSharedRef<SWidget> MakeCard(const FFPSMissionInfo& Mission);
	TSharedRef<SWidget> MakeCards();
	const FFPSMissionInfo& GetMission() const;

	/** 0..1 since the last change of mission. */
	float GetFade() const;

	FFPSOnMissionChosen OnPlay;
	FFPSOnLoadoutSlotChosen OnLoadout;
	FFPSMenuPictures Pictures;
	TSharedPtr<SBox> Story;
	TSharedPtr<SBox> Strip;
	TSharedPtr<SBox> Cards;
	int32 Selected = 1;
	int32 Previous = 1;
	double ChangedAt = -10.0;
};
