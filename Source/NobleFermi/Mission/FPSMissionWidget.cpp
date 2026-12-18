#include "Mission/FPSMissionWidget.h"
#include "Mission/FPSMissionGameState.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SLeafWidget.h"

// Named, not anonymous: unity builds put several HUD files in one unit.
namespace MissionHud
{
	const FLinearColor White(0.92f, 0.95f, 0.96f, 1.0f);
	const FLinearColor Amber(1.0f, 0.66f, 0.18f, 1.0f);
	const FLinearColor Red(1.0f, 0.16f, 0.12f, 1.0f);
	const FLinearColor Friend(0.35f, 0.85f, 1.0f, 1.0f);
	const FLinearColor Black(0.0f, 0.0f, 0.0f, 1.0f);

	FLinearColor WithAlpha(FLinearColor Color, float Alpha)
	{
		Color.A = FMath::Clamp(Alpha, 0.0f, 1.0f);
		return Color;
	}

	/** Fades in over In seconds, stays until Hold, fades out over Out. */
	float Envelope(float Age, float In, float Hold, float Out)
	{
		return FMath::Clamp(Age / In, 0.0f, 1.0f) * (1.0f - FMath::Clamp((Age - Hold) / Out, 0.0f, 1.0f));
	}

	FString ClockText(float Seconds)
	{
		const int32 Total = FMath::CeilToInt(Seconds);
		return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
	}
}

class SFPSMissionOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSMissionOverlay) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UFPSMissionWidget* InOwner)
	{
		Owner = InOwner;
		SetVisibility(EVisibility::HitTestInvisible);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1280.0, 720.0); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& Out,
		int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override
	{
		using namespace MissionHud;
		const UFPSMissionWidget* Widget = Owner.Get();
		const APlayerController* PC = Widget ? Widget->GetOwningPlayer() : nullptr;
		const AFPSMissionGameState* State = AFPSMissionGameState::Get(Widget);
		if (!PC || !State)
		{
			return LayerId;
		}
		const FFPSMissionView View = State->GetView(PC);
		const FVector2f Size = FVector2f(Geometry.GetLocalSize());
		// Everything is laid out for a 720-pixel-high screen and scaled from there.
		const float S = FMath::Max(0.6f, Size.Y / 720.0f);
		const float CenterX = Size.X * 0.5f;

		auto Box = [&](float X, float Y, float W, float H, const FLinearColor& Color, int32 Layer)
		{
			FSlateDrawElement::MakeBox(Out, LayerId + Layer, Geometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color);
		};
		auto Font = [S](const ANSICHAR* Style, float Points) { return FCoreStyle::GetDefaultFontStyle(Style, FMath::Max(6, FMath::RoundToInt(Points * S))); };
		const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		// Align: 0 = left edge at X, 0.5 = centred on X, 1 = right edge at X.
		auto Text = [&](const FString& Words, float X, float Y, const FSlateFontInfo& Info, const FLinearColor& Color, float Align, int32 Layer)
		{
			const FVector2f Extent = FVector2f(Measure->Measure(Words, Info));
			const FVector2f At(X - Extent.X * Align, Y);
			FSlateDrawElement::MakeText(Out, LayerId + Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At + FVector2f(1.0f, 1.0f) * S)),
				Words, Info, ESlateDrawEffect::None, WithAlpha(Black, Color.A * 0.8f));
			FSlateDrawElement::MakeText(Out, LayerId + Layer + 1, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(At)),
				Words, Info, ESlateDrawEffect::None, Color);
			return Extent;
		};
		auto Lines = [&](const TArray<FVector2f>& Points, const FLinearColor& Color, float Width, int32 Layer)
		{
			FSlateDrawElement::MakeLines(Out, LayerId + Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, Width);
		};

		const bool bPlaying = !View.bWon && !View.bPlayerDead;

		// Objective, top right: bright when it is new, then out of the way.
		if (bPlaying && !View.Objective.IsEmpty())
		{
			const float Right = Size.X - 34.0f * S;
			const float Fresh = 1.0f - FMath::Clamp((View.ObjectiveAge - 6.0f) / 1.5f, 0.0f, 1.0f);
			const float Alpha = FMath::Clamp(View.ObjectiveAge / 0.6f, 0.0f, 1.0f) * FMath::Lerp(0.6f, 1.0f, Fresh);
			const FVector2f Extent = Text(View.Objective, Right, 42.0f * S, Font("Bold", 15), FMath::Lerp(WithAlpha(White, Alpha), WithAlpha(Amber, Alpha), Fresh), 1.0f, 2);
			Text(TEXT("OBJECTIVE"), Right, 24.0f * S, Font("Bold", 9), WithAlpha(Amber, Alpha * 0.9f), 1.0f, 2);
			Box(Right - Extent.X, 68.0f * S, Extent.X, 1.5f * S, WithAlpha(Amber, Alpha * (0.35f + 0.5f * Fresh)), 1);
		}

		// Marker in the world.
		if (bPlaying && View.bHasMarker && PC->PlayerCameraManager)
		{
			FVector2D Screen;
			const FVector ToMarker = View.Marker - PC->PlayerCameraManager->GetCameraLocation();
			const bool bAhead = FVector::DotProduct(ToMarker, PC->PlayerCameraManager->GetCameraRotation().Vector()) > 0.0f;
			const float Margin = 60.0f * S;
			if (!bAhead)
			{
				// Behind you: an arrow at the side to turn to. There is no compass to find it with.
				const bool bRight = FVector::DotProduct(ToMarker, FRotationMatrix(PC->PlayerCameraManager->GetCameraRotation()).GetUnitAxis(EAxis::Y)) > 0.0f;
				const float Way = bRight ? 1.0f : -1.0f;
				const FVector2f Tip(bRight ? Size.X - Margin * 0.6f : Margin * 0.6f, Size.Y * 0.5f);
				Lines({ Tip + FVector2f(-10.0f * Way, -12.0f) * S, Tip, Tip + FVector2f(-10.0f * Way, 12.0f) * S }, WithAlpha(Amber, 0.95f), 3.0f * S, 2);
				Text(FString::Printf(TEXT("%.0f m"), ToMarker.Size() / 100.0f), Tip.X - 18.0f * Way * S, Tip.Y - 9.0f * S, Font("Bold", 10), WithAlpha(White, 0.85f), bRight ? 1.0f : 0.0f, 2);
			}
			else if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, View.Marker, Screen, true))
			{
				const FVector2f P(FMath::Clamp((float)Screen.X, Margin, Size.X - Margin), FMath::Clamp((float)Screen.Y, Margin, Size.Y - Margin));
				const float R = 7.0f * S;
				Lines({ P + FVector2f(0, -R), P + FVector2f(R, 0), P + FVector2f(0, R), P + FVector2f(-R, 0), P + FVector2f(0, -R) }, WithAlpha(Amber, 0.95f), 2.0f * S, 2);
				Text(FString::Printf(TEXT("%.0f m"), ToMarker.Size() / 100.0f), P.X, P.Y + 11.0f * S, Font("Bold", 10), WithAlpha(White, 0.85f), 0.5f, 2);
				if (!View.MarkerText.IsEmpty())
				{
					Text(View.MarkerText, P.X, P.Y - 26.0f * S, Font("Bold", 10), WithAlpha(Amber, 0.95f), 0.5f, 2);
				}
			}
			// The other targets of this zone, smaller, and only where you look.
			for (const TPair<FVector, FString>& More : View.MoreMarkers)
			{
				const FVector ToMore = More.Key - PC->PlayerCameraManager->GetCameraLocation();
				if (FVector::DotProduct(ToMore, PC->PlayerCameraManager->GetCameraRotation().Vector()) > 0.0f && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, More.Key, Screen, true))
				{
					const FVector2f P((float)Screen.X, (float)Screen.Y);
					const float R = 5.0f * S;
					Lines({ P + FVector2f(0, -R), P + FVector2f(R, 0), P + FVector2f(0, R), P + FVector2f(-R, 0), P + FVector2f(0, -R) }, WithAlpha(White, 0.75f), 1.5f * S, 2);
					Text(More.Value, P.X, P.Y - 22.0f * S, Font("Bold", 9), WithAlpha(White, 0.75f), 0.5f, 2);
					Text(FString::Printf(TEXT("%.0f m"), ToMore.Size() / 100.0f), P.X, P.Y + 8.0f * S, Font("Bold", 9), WithAlpha(White, 0.6f), 0.5f, 2);
				}
			}
		}

		// Who you bring along: quiet as long as all is well, and at the edge of the screen when he needs you.
		if (bPlaying && View.bHasCompanion && PC->PlayerCameraManager)
		{
			const FVector ToHim = View.CompanionPoint - PC->PlayerCameraManager->GetCameraLocation();
			const FRotationMatrix Eye(PC->PlayerCameraManager->GetCameraRotation());
			const bool bAhead = FVector::DotProduct(ToHim, Eye.GetUnitAxis(EAxis::X)) > 0.0;
			FVector2D Screen;
			const bool bOnScreen = bAhead && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, View.CompanionPoint, Screen, true);
			const FLinearColor Color = View.bCompanionDown ? Red : Friend;
			const float Margin = 70.0f * S;
			if (bOnScreen || View.bCompanionDown)
			{
				const bool bRight = FVector::DotProduct(ToHim, Eye.GetUnitAxis(EAxis::Y)) > 0.0;
				const FVector2f P = bOnScreen ? FVector2f(FMath::Clamp((float)Screen.X, Margin, Size.X - Margin), FMath::Clamp((float)Screen.Y, Margin, Size.Y - Margin))
					: FVector2f(bRight ? Size.X - Margin : Margin, Size.Y * 0.58f);
				const float Alpha = View.bCompanionDown ? 0.95f : 0.7f;
				const float R = 4.0f * S;
				Lines({ P + FVector2f(-R, -R), P + FVector2f(R, -R), P + FVector2f(0, R), P + FVector2f(-R, -R) }, WithAlpha(Color, Alpha), (View.bCompanionDown ? 2.5f : 1.5f) * S, 2);
				Text(View.CompanionText, P.X, P.Y - 22.0f * S, Font("Bold", View.bCompanionDown ? 12 : 9), WithAlpha(Color, Alpha), 0.5f, 2);
				if (ToHim.Size() > 1200.0)
				{
					Text(FString::Printf(TEXT("%.0f m"), ToHim.Size() / 100.0), P.X, P.Y + 7.0f * S, Font("Bold", 9), WithAlpha(White, 0.6f), 0.5f, 2);
				}
			}
		}

		// What is said, low on the screen.
		if (!View.bWon && !View.Words.IsEmpty())
		{
			const float Alpha = Envelope(View.WordsAge, 0.2f, View.WordsSeconds - 0.4f, 0.4f);
			const float Y = Size.Y * 0.90f;
			Text(View.Speaker, CenterX, Y - 17.0f * S, Font("Bold", 9), WithAlpha(Amber, Alpha * 0.9f), 0.5f, 2);
			Text(View.Words, CenterX, Y, Font("Regular", 13), WithAlpha(White, Alpha), 0.5f, 2);
		}

		// Detection, top centre.
		if (bPlaying && (View.Detection > 0.02f || View.bInFight))
		{
			const float W = 190.0f * S;
			const float Y = 46.0f * S;
			const FLinearColor Color = View.bInFight ? Red : FMath::Lerp(White, Amber, View.Detection);
			Box(CenterX - W * 0.5f, Y, W, 6.0f * S, WithAlpha(Black, 0.5f), 1);
			Box(CenterX - W * 0.5f * View.Detection, Y, W * View.Detection, 6.0f * S, WithAlpha(Color, 0.95f), 2);
			Text(View.bInFight ? TEXT("COMPROMISED") : TEXT("BEING SEEN"), CenterX, Y + 10.0f * S, Font("Bold", 11), WithAlpha(Color, 0.9f), 0.5f, 2);
		}

		// Goal in reach: prompt with a progress bar.
		if (bPlaying && View.GoalProgress >= 0.0f)
		{
			const float W = 240.0f * S;
			const float Y = Size.Y * 0.68f;
			Text(FString::Printf(TEXT("[E]  %s"), *View.GoalPrompt), CenterX, Y - 4.0f * S, Font("Bold", 15), White, 0.5f, 2);
			Box(CenterX - W * 0.5f, Y + 24.0f * S, W, 5.0f * S, WithAlpha(Black, 0.6f), 1);
			Box(CenterX - W * 0.5f, Y + 24.0f * S, W * View.GoalProgress, 5.0f * S, Amber, 2);
		}
		else if (bPlaying && !View.UsePrompt.IsEmpty())
		{
			Text(View.UsePrompt, CenterX, Size.Y * 0.68f, Font("Bold", 14), WithAlpha(White, 0.9f), 0.5f, 2);
		}
		if (bPlaying && View.HoldRemaining >= 0.0f)
		{
			Text(View.bHoldPaused ? View.StayText : View.GoalPrompt, CenterX, 84.0f * S, Font("Bold", 13), View.bHoldPaused ? Red : White, 0.5f, 2);
			Text(ClockText(View.HoldRemaining), CenterX, 104.0f * S, Font("Bold", 28), View.bHoldPaused ? Red : Amber, 0.5f, 2);
		}

		// Area name when entering a zone.
		const float AreaAlpha = bPlaying ? Envelope(View.AreaAge - 0.8f, 0.8f, 4.0f, 1.2f) : 0.0f;
		if (AreaAlpha > 0.0f && View.MissionAge > 6.0f)
		{
			Text(View.AreaName, CenterX, Size.Y * 0.24f, Font("Light", 30), WithAlpha(White, AreaAlpha), 0.5f, 2);
			Box(CenterX - 60.0f * S, Size.Y * 0.24f + 48.0f * S, 120.0f * S, 2.0f * S, WithAlpha(Amber, AreaAlpha), 2);
		}
		const float ToastAlpha = Envelope(View.ToastAge, 0.2f, 2.0f, 0.6f);
		if (ToastAlpha > 0.0f && !View.bWon)
		{
			Text(View.Toast, CenterX, Size.Y * 0.78f, Font("Bold", 13), WithAlpha(Amber, ToastAlpha), 0.5f, 2);
		}

		// Opening: title on black, then the controls the menu doesn't explain.
		const float Opening = 1.0f - FMath::Clamp((View.MissionAge - 4.5f) / 2.5f, 0.0f, 1.0f);
		if (Opening > 0.0f)
		{
			Box(0.0f, 0.0f, Size.X, Size.Y, WithAlpha(Black, Opening), 4);
			const float TitleAlpha = Envelope(View.MissionAge - 0.6f, 1.0f, 4.0f, 1.4f);
			Text(View.Title, CenterX, Size.Y * 0.40f, Font("Light", 44), WithAlpha(White, TitleAlpha), 0.5f, 5);
			Text(View.Subtitle, CenterX, Size.Y * 0.40f + 74.0f * S, Font("Regular", 11), WithAlpha(Amber, TitleAlpha), 0.5f, 5);
		}
		const float HintAlpha = bPlaying ? Envelope(View.MissionAge - 8.0f, 1.0f, 10.0f, 1.5f) : 0.0f;
		if (HintAlpha > 0.0f)
		{
			Text(TEXT("[N] NIGHT VISION     [F] FLASHLIGHT     HOLD [G] FRAG     HOLD [T] FLASHBANG     CROUCH TO STAY UNSEEN"), CenterX, Size.Y * 0.84f, Font("Bold", 11), WithAlpha(White, HintAlpha * 0.9f), 0.5f, 2);
		}

		if (View.bPlayerDead)
		{
			Box(0.0f, 0.0f, Size.X, Size.Y, FLinearColor(0.05f, 0.0f, 0.0f, 0.55f), 4);
			Text(TEXT("OPERATOR DOWN"), CenterX, Size.Y * 0.42f, Font("Light", 38), WithAlpha(Red, 0.95f), 0.5f, 5);
			Text(TEXT("RETURNING TO LAST CHECKPOINT"), CenterX, Size.Y * 0.42f + 62.0f * S, Font("Regular", 10), WithAlpha(White, 0.8f), 0.5f, 5);
		}
		if (View.bWon)
		{
			const float Alpha = FMath::Clamp(View.WonAge / 2.0f, 0.0f, 1.0f);
			Box(0.0f, 0.0f, Size.X, Size.Y, WithAlpha(Black, Alpha * 0.62f), 4);
			const float Y = Size.Y * 0.30f;
			Text(TEXT("EXTRACTED"), CenterX, Y, Font("Light", 46), WithAlpha(White, Alpha), 0.5f, 5);
			Box(CenterX - 80.0f * S, Y + 74.0f * S, 160.0f * S, 2.0f * S, WithAlpha(Amber, Alpha), 5);
			const float Late = FMath::Clamp((View.WonAge - 1.5f) / 1.0f, 0.0f, 1.0f);
			Text(FString::Printf(TEXT("TIME  %s        GUARDS DOWN  %d        DEATHS  %d"), *ClockText(View.ElapsedSeconds), View.Kills, View.Deaths),
				CenterX, Y + 96.0f * S, Font("Bold", 13), WithAlpha(White, Late), 0.5f, 5);
			Text(TEXT("[ENTER] PLAY AGAIN        [BACKSPACE] MAIN MENU"), CenterX, Y + 150.0f * S, Font("Bold", 10), WithAlpha(Amber, Late), 0.5f, 5);
		}
		return LayerId + 7;
	}

private:
	TWeakObjectPtr<UFPSMissionWidget> Owner;
};

TSharedRef<SWidget> UFPSMissionWidget::RebuildWidget()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	Overlay = SNew(SFPSMissionOverlay, this);
	return Overlay.ToSharedRef();
}

void UFPSMissionWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Overlay.Reset();
}
