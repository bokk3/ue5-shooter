#pragma once

#include "CoreMinimal.h"

class UObject;

/** Going into and out of the mission. */
namespace FPSMissionTravel
{
	/** Menu -> mission. Map is a package name, see FFPSMissionInfo::GetMap. With bContinue it starts at the saved checkpoint. */
	void OpenMission(const UObject* Context, const FString& Map, bool bContinue = false);

	/** In the address of a mission that goes on from its checkpoint. */
	inline const TCHAR* ContinueOption = TEXT("Continue");

	/** The mission that is being played, again from the start. */
	void Restart(const UObject* Context);

	/** Mission -> main menu. */
	void OpenMenu(const UObject* Context);

	/** True while the mission map is being played. */
	bool IsInMission(const UObject* Context);
}
