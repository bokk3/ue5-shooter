#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FPSMissionWidget.generated.h"

class SFPSMissionOverlay;

/** Mission layer over the operator HUD: objective and marker, detection, goal progress, area titles, death and win screens. */
UCLASS()
class NOBLEFERMI_API UFPSMissionWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	TSharedPtr<SFPSMissionOverlay> Overlay;
};
