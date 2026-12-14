#pragma once

#include "CoreMinimal.h"

class UObject;

/** Going into and out of the mission. */
namespace FPSMissionTravel
{
	/** Menu -> mission, or the mission again from the start. */
	void OpenMission(const UObject* Context);

	/** The mission that is being played, again from the start. */
	void Restart(const UObject* Context);

	/** Mission -> main menu. */
	void OpenMenu(const UObject* Context);

	/** True while the mission map is being played. */
	bool IsInMission(const UObject* Context);
}
