#pragma once

#include "CoreMinimal.h"

class UObject;

/** Going into and out of the mission. */
namespace FPSMissionTravel
{
	/** Menu -> mission. Map is a package name, see FFPSMissionInfo::GetMap. */
	void OpenMission(const UObject* Context, const FString& Map);

	/** The mission that is being played, again from the start. */
	void Restart(const UObject* Context);

	/** Mission -> main menu. */
	void OpenMenu(const UObject* Context);

	/** True while the mission map is being played. */
	bool IsInMission(const UObject* Context);
}
