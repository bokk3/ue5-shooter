#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FPSSystemCheckWidget.generated.h"

/** "Your graphics card cannot do these effects; this is what you get instead." Shown once per graphics card, and from the settings. */
UCLASS()
class NOBLEFERMI_API UFPSSystemCheckWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static void Show(UWorld* World);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	FReply Close();
};
