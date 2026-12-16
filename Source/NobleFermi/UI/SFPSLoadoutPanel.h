#pragma once

#include "CoreMinimal.h"
#include "Inventory/FPSLoadout.h"
#include "UI/SFPSMenuParts.h"
#include "Widgets/SCompoundWidget.h"

class SBox;

/** The loadout screen: six slots on the left, what fits in the chosen one on the right. Every choice is saved at once. */
class SFPSLoadoutPanel : public SCompoundWidget, protected FFPSMenuKit
{
public:
	SLATE_BEGIN_ARGS(SFPSLoadoutPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnDone)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SelectSlot(EFPSLoadoutSlot Slot);

private:
	void Refresh();
	void Choose(FName Id);
	TSharedRef<SWidget> MakeSlot(EFPSLoadoutSlot Slot);
	TSharedRef<SWidget> MakeChoice(FName Id);
	TSharedRef<SWidget> MakeDetails(FName Id);
	TSharedRef<SWidget> MakeIcon(FName Id, float Width);

	FSimpleDelegate OnDone;
	FFPSMenuPictures Pictures;
	TSharedPtr<SBox> Slots;
	TSharedPtr<SBox> Choices;
	EFPSLoadoutSlot Selected = EFPSLoadoutSlot::Large1;
};
