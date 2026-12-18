#include "Mission/FPSMissionLines.h"

#include "Components/SceneComponent.h"

AFPSMissionLines::AFPSMissionLines()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}
