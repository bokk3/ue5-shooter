#pragma once

#include "CoreMinimal.h"

class FSlateWindowElementList;
class UFPSHUDWidget;
struct FGeometry;

/**
 * What UFPSHUDWidget draws during a mission instead of the multiplayer HUD: health and ammo that fade out when nothing happens,
 * crosshair, reload ring, hit marker and where the damage comes from. No radar, compass, gold or contracts.
 * The objective, its marker and the "being seen" warning are UFPSMissionWidget's.
 */
struct FFPSMissionHud
{
	void Tick(const UFPSHUDWidget& Hud, float DeltaSeconds);
	void Paint(const UFPSHUDWidget& Hud, const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId) const;

private:
	/** Seconds since something on that side was worth looking at. */
	float AmmoQuiet = 0.0f;
	float HealthQuiet = 0.0f;
	float CrosshairAlpha = 1.0f;
	bool bHidden = false;  // dead or finished: the mission screen says it all

	int32 LastAmmo = -1;
	int32 LastThrowables = -1;
	FString LastWeapon;
	float LastVitals = -1.0f;
};
