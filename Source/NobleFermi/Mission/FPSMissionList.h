#pragma once

#include "CoreMinimal.h"

/** One mission of the campaign, as the menu shows it. The text comes from Docs/CAMPAIGN_MISSIONS.md. */
struct NOBLEFERMI_API FFPSMissionInfo
{
	int32 Number;
	const TCHAR* Id;       // the level is L_Mission_<Id>, the picture T_Mission_<Number>
	const TCHAR* Title;
	const TCHAR* Meaning;  // the title in English
	const TCHAR* Place;
	const TCHAR* Style;
	const TCHAR* Brief;
	const TCHAR* Length;

	/** Not none: you start with this gun and nothing else, whatever you chose in the menu. */
	const TCHAR* OnlyGun = nullptr;

	/** The large gun you take from the first man you search, in a mission with OnlyGun. */
	const TCHAR* FirstFind = nullptr;

	int32 GetAct() const { return Number <= 2 ? 1 : Number <= 5 ? 2 : 3; }
	const TCHAR* GetActName() const;
	FString GetMap() const { return FString(TEXT("/Game/NobleFermi/Maps/L_Mission_")) + Id; }

	/** True once the level exists: a new mission lights up in the menu by itself. */
	bool IsPlayable() const;

	static const TArray<FFPSMissionInfo>& GetAll();
	static const FFPSMissionInfo* Find(FName Id);

	/** The mission this world is, or nothing on a test level. */
	static const FFPSMissionInfo* FindByWorld(const UWorld* World);
};
