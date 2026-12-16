#include "Mission/FPSMissionHud.h"

#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Mission/FPSMissionGameMode.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UI/FPSHUDWidget.h"

// Named, not anonymous: unity builds put several HUD files in one unit.
namespace MissionHudPaint
{
	const FLinearColor White(0.92f, 0.95f, 0.96f, 1.0f);
	const FLinearColor Amber(1.0f, 0.66f, 0.18f, 1.0f);
	const FLinearColor Red(1.0f, 0.16f, 0.12f, 1.0f);
	const FLinearColor Plate(0.45f, 0.68f, 0.90f, 1.0f);
	const FLinearColor Black(0.0f, 0.0f, 0.0f, 1.0f);

	constexpr float StayVisible = 5.0f;
	constexpr float FadeOut = 1.2f;
	constexpr float FuseSeconds = 4.0f;

	FLinearColor Fade(FLinearColor Color, float Alpha)
	{
		Color.A = FMath::Clamp(Alpha, 0.0f, 1.0f);
		return Color;
	}

	float QuietAlpha(float Quiet)
	{
		return 1.0f - FMath::Clamp((Quiet - StayVisible) / FadeOut, 0.0f, 1.0f);
	}

	bool IsLowOnAmmo(const UFPSHUDWidget& Hud)
	{
		return !Hud.bBladeInHand && Hud.AmmoInClip <= FMath::Max(1, FMath::RoundToInt(Hud.MagazineCapacity * 0.2f));
	}
}

void FFPSMissionHud::Tick(const UFPSHUDWidget& Hud, float DeltaSeconds)
{
	using namespace MissionHudPaint;
	const AFPSMissionGameMode* Mode = Hud.GetWorld() ? Hud.GetWorld()->GetAuthGameMode<AFPSMissionGameMode>() : nullptr;
	const FFPSMissionView* View = Mode ? &Mode->GetView() : nullptr;
	bHidden = View && (View->bPlayerDead || View->bWon);
	const bool bDanger = View && (View->bInFight || View->Detection > 0.02f);

	const int32 Throwables = Hud.LethalCount * 100 + Hud.TacticalCount;
	const FString Weapon = Hud.ActiveWeaponName.ToString();
	const bool bAmmoChanged = Hud.AmmoInClip != LastAmmo || Throwables != LastThrowables || Weapon != LastWeapon;
	const bool bAmmoMatters = bDanger || bAmmoChanged || Hud.bIsReloading || Hud.CookRemaining >= 0.0f || IsLowOnAmmo(Hud);
	AmmoQuiet = bAmmoMatters ? 0.0f : AmmoQuiet + DeltaSeconds;

	const float Vitals = Hud.CurrentHealth + Hud.CurrentShield;
	const bool bHurt = Hud.CurrentHealth < Hud.MaxHealth - 0.5f || Hud.CurrentShield < Hud.MaxShield - 0.5f;
	HealthQuiet = bDanger || bHurt || !FMath::IsNearlyEqual(Vitals, LastVitals, 0.5f) ? 0.0f : HealthQuiet + DeltaSeconds;

	CrosshairAlpha = FMath::FInterpTo(CrosshairAlpha, bDanger || Hud.bIsADS || AmmoQuiet < 1.5f ? 1.0f : 0.45f, DeltaSeconds, 8.0f);

	LastAmmo = Hud.AmmoInClip;
	LastThrowables = Throwables;
	LastWeapon = Weapon;
	LastVitals = Vitals;
}

void FFPSMissionHud::Paint(const UFPSHUDWidget& Hud, const FGeometry& Geometry, FSlateWindowElementList& Out, int32 LayerId) const
{
	using namespace MissionHudPaint;
	if (bHidden)
	{
		return;
	}
	const FVector2f Size = FVector2f(Geometry.GetLocalSize());
	// Laid out for a 720-pixel-high screen, like UFPSMissionWidget.
	const float S = FMath::Max(0.6f, Size.Y / 720.0f);
	const FVector2f Centre = Size * 0.5f;

	auto Box = [&](float X, float Y, float W, float H, const FLinearColor& Color, int32 Layer)
	{
		FSlateDrawElement::MakeBox(Out, LayerId + Layer, Geometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
			FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
	};
	auto Font = [S](const ANSICHAR* Style, float Points) { return FCoreStyle::GetDefaultFontStyle(Style, FMath::Max(7, FMath::RoundToInt(Points * S))); };
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	// Align: 0 = left edge at X, 0.5 = centred on X, 1 = right edge at X. Returns the width.
	auto Text = [&](const FString& Words, float X, float Y, const FSlateFontInfo& Info, const FLinearColor& Color, float Align)
	{
		const FVector2f Extent = FVector2f(Measure->Measure(Words, Info));
		const FVector2f At(X - Extent.X * Align, Y);
		FSlateDrawElement::MakeText(Out, LayerId + 3, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At + FVector2f(1.0f, 1.0f) * S)),
			Words, Info, ESlateDrawEffect::None, Fade(Black, Color.A * 0.8f));
		FSlateDrawElement::MakeText(Out, LayerId + 4, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At)), Words, Info, ESlateDrawEffect::None, Color);
		return Extent.X;
	};
	// Every line has a dark edge, so it shows on a white wall as well as on a night sky.
	auto Lines = [&](const TArray<FVector2f>& Points, const FLinearColor& Color, float Width)
	{
		FSlateDrawElement::MakeLines(Out, LayerId + 1, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Fade(Black, Color.A * 0.55f), true, (Width + 2.0f) * S);
		FSlateDrawElement::MakeLines(Out, LayerId + 2, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Width * S);
	};
	// Angles in degrees, 0 = up, clockwise.
	auto Arc = [&](float Radius, float From, float To, const FLinearColor& Color, float Width)
	{
		TArray<FVector2f> Points;
		const int32 Steps = FMath::Max(4, FMath::CeilToInt(FMath::Abs(To - From) / 8.0f));
		for (int32 i = 0; i <= Steps; ++i)
		{
			const float Angle = FMath::DegreesToRadians(FMath::Lerp(From, To, (float)i / Steps));
			Points.Add(Centre + FVector2f(FMath::Sin(Angle), -FMath::Cos(Angle)) * Radius);
		}
		Lines(Points, Color, Width);
	};

	// Health, bottom left: armour plates above the health bar.
	if (const float Alpha = QuietAlpha(HealthQuiet); Alpha > 0.0f)
	{
		const float X = 34.0f * S, W = 210.0f * S, Bottom = Size.Y - 40.0f * S;
		const float Health = FMath::Clamp(Hud.CurrentHealth / FMath::Max(1.0f, Hud.MaxHealth), 0.0f, 1.0f);
		const float Ghost = FMath::Clamp(Hud.DisplayedHealthGhost / FMath::Max(1.0f, Hud.MaxHealth), 0.0f, 1.0f);
		const FLinearColor Color = Health < 0.35f ? Red : White;
		Box(X, Bottom - 9.0f * S, W, 9.0f * S, Fade(Black, Alpha * 0.5f), 1);
		Box(X, Bottom - 9.0f * S, W * Ghost, 9.0f * S, Fade(Red, Alpha * 0.6f), 2);
		Box(X, Bottom - 9.0f * S, W * Health, 9.0f * S, Fade(Color, Alpha * 0.95f), 3);
		Text(FString::FromInt(FMath::CeilToInt(Hud.CurrentHealth)), X + W + 12.0f * S, Bottom - 24.0f * S, Font("Bold", 18), Fade(Color, Alpha), 0.0f);

		constexpr int32 Plates = 4;
		const float Gap = 4.0f * S, PlateW = (W - Gap * (Plates - 1)) / Plates;
		const float Armour = FMath::Clamp(Hud.CurrentShield / FMath::Max(1.0f, Hud.MaxShield), 0.0f, 1.0f) * Plates;
		for (int32 i = 0; i < Plates; ++i)
		{
			const float PlateX = X + i * (PlateW + Gap);
			Box(PlateX, Bottom - 18.0f * S, PlateW, 5.0f * S, Fade(Black, Alpha * 0.5f), 1);
			Box(PlateX, Bottom - 18.0f * S, PlateW * FMath::Clamp(Armour - i, 0.0f, 1.0f), 5.0f * S, Fade(Plate, Alpha * 0.95f), 2);
		}
	}

	// Ammo, bottom right.
	if (const float Alpha = QuietAlpha(AmmoQuiet); Alpha > 0.0f)
	{
		const float Right = Size.X - 34.0f * S, Bottom = Size.Y - 34.0f * S;
		const FString Throwables = FString::Printf(TEXT("[G] FRAG %d    [T] FLASH %d"), Hud.LethalCount, Hud.TacticalCount);
		Text(Throwables, Right, Bottom - 14.0f * S, Font("Bold", 10), Fade(White, Alpha * 0.8f), 1.0f);
		float NameY = Bottom - 38.0f * S;
		if (!Hud.bBladeInHand)
		{
			const float ReserveWidth = Text(FString::Printf(TEXT("/ %d"), Hud.AmmoReserve), Right, Bottom - 46.0f * S, Font("Bold", 15), Fade(White, Alpha * 0.75f), 1.0f);
			Text(FString::FromInt(Hud.AmmoInClip), Right - ReserveWidth - 8.0f * S, Bottom - 68.0f * S, Font("Bold", 34),
				Fade(Hud.AmmoInClip == 0 ? Red : IsLowOnAmmo(Hud) ? Amber : White, Alpha), 1.0f);
			NameY = Bottom - 86.0f * S;
		}
		Text(Hud.ActiveWeaponName.ToString().ToUpper(), Right, NameY, Font("Bold", 10), Fade(White, Alpha * 0.75f), 1.0f);
		if (Hud.WeaponPicture)
		{
			const FVector2f Picture(116.0f * S, 58.0f * S);
			FSlateDrawElement::MakeBox(Out, LayerId + 2, Geometry.ToPaintGeometry(Picture, FSlateLayoutTransform(FVector2f(Right - Picture.X, NameY - Picture.Y))),
				&Hud.WeaponPictureBrush, ESlateDrawEffect::None, Fade(White, Alpha * 0.85f));
		}
	}

	// Crosshair, or the reload ring in its place.
	if (Hud.bIsReloading)
	{
		Arc(24.0f * S, 0.0f, 360.0f, Fade(White, 0.25f), 2.0f);
		Arc(24.0f * S, 0.0f, 360.0f * FMath::Clamp(Hud.ReloadProgress, 0.02f, 1.0f), Amber, 3.0f);
	}
	else
	{
		const float KickLeft = 1.0f - FMath::Clamp(Hud.CrosshairKickAge / 0.15f, 0.0f, 1.0f);
		const float Gap = (FMath::Lerp(FMath::Clamp(Hud.CurrentSpreadRadius, 7.0f, 42.0f), 4.0f, Hud.ADSAlpha) + Hud.CrosshairKick * 8.0f * KickLeft * KickLeft) * S;
		const float Length = FMath::Lerp(8.0f, 5.0f, Hud.ADSAlpha) * S;
		const FLinearColor Color = Fade(White, CrosshairAlpha * 0.95f);
		for (const FVector2f& Way : { FVector2f(0, -1), FVector2f(0, 1), FVector2f(-1, 0), FVector2f(1, 0) })
		{
			Lines({ Centre + Way * Gap, Centre + Way * (Gap + Length) }, Color, 1.6f);
		}
		Box(Centre.X - S, Centre.Y - S, 2.0f * S, 2.0f * S, Color, 2);
		if (IsLowOnAmmo(Hud))
		{
			Text(Hud.AmmoInClip == 0 ? TEXT("[R]  RELOAD") : TEXT("LOW AMMO"), Centre.X, Centre.Y + 44.0f * S, Font("Bold", 11),
				Hud.AmmoInClip == 0 ? Red : Amber, 0.5f);
		}
	}

	// The frag in your hand is burning.
	if (Hud.CookRemaining >= 0.0f)
	{
		const float W = 130.0f * S, Y = Centre.Y - 90.0f * S;
		const FLinearColor Color = Hud.CookRemaining < 1.5f ? Red : Amber;
		Box(Centre.X - W * 0.5f, Y, W, 5.0f * S, Fade(Black, 0.5f), 1);
		Box(Centre.X - W * 0.5f, Y, W * FMath::Clamp(Hud.CookRemaining / FuseSeconds, 0.0f, 1.0f), 5.0f * S, Color, 2);
		Text(FString::Printf(TEXT("%.1f"), Hud.CookRemaining), Centre.X, Y + 8.0f * S, Font("Bold", 12), Color, 0.5f);
	}

	// Hit marker: white for a hit, red for a kill or a headshot, blue when armour stops it.
	if (Hud.HitmarkerTimer > 0.0f)
	{
		const float Left = FMath::Clamp(Hud.HitmarkerTimer / 0.25f, 0.0f, 1.0f);
		const bool bKill = Hud.CurrentHitmarker == EFPSHitmarkerType::Kill;
		const bool bBig = bKill || Hud.CurrentHitmarker == EFPSHitmarkerType::Headshot;
		const FLinearColor Color = Fade(bBig ? Red : Hud.CurrentHitmarker == EFPSHitmarkerType::ShieldBreak ? Plate : White, Left);
		const float Inner = (6.0f + (1.0f - Left) * 4.0f) * S;
		const float Outer = Inner + (bKill ? 13.0f : 8.0f) * S;
		for (const FVector2f& Way : { FVector2f(-1, -1), FVector2f(1, -1), FVector2f(-1, 1), FVector2f(1, 1) })
		{
			Lines({ Centre + Way * Inner * 0.7f, Centre + Way * Outer * 0.7f }, Color, bBig ? 2.6f : 2.0f);
		}
	}

	// Where it comes from: damage in red; shots and steps thin, for who plays without sound.
	for (const FFPSThreatIndicator& Threat : Hud.ActiveThreatIndicators)
	{
		const bool bDamage = Threat.Type == EThreatIndicatorType::Damage;
		if (!bDamage && !Hud.bEnableVisualAudioRadar)
		{
			continue;
		}
		const float Left = FMath::Clamp(Threat.LifetimeRemaining / FMath::Max(0.01f, Threat.InitialLifetime), 0.0f, 1.0f);
		const float Half = bDamage ? 26.0f : 12.0f;
		Arc((bDamage ? 96.0f : 110.0f) * S, Threat.RelativeAngleDeg - Half, Threat.RelativeAngleDeg + Half,
			Fade(bDamage ? Red : Threat.Type == EThreatIndicatorType::Gunfire ? Amber : White, Left * (bDamage ? 0.95f : 0.5f)), bDamage ? 5.0f : 2.0f);
	}
}
