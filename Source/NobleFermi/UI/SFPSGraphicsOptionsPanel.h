#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/**
 * All graphics switches in two columns, for the main menu and the Esc menu. What this PC cannot do is greyed out; hovering
 * any switch tells what it does, what it costs, and why it is grey.
 */
class SFPSGraphicsOptionsPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSGraphicsOptionsPanel) {}
		SLATE_EVENT(FSimpleDelegate, OnChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UWorld* InWorld);

private:
	TWeakObjectPtr<UWorld> World;
	FSimpleDelegate OnChanged;
};
