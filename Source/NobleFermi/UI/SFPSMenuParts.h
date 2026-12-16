#pragma once

#include "CoreMinimal.h"
#include "Input/Reply.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"

class UTexture2D;

/** Colours, text and buttons shared by the single-player screens (SFPSCampaignPanel, SFPSLoadoutPanel), which inherit from this. */
struct FFPSMenuKit
{
	static inline const FLinearColor Void{ 0.004f, 0.010f, 0.022f, 1.0f };
	static inline const FLinearColor Glass{ 0.012f, 0.030f, 0.060f, 0.82f };
	static inline const FLinearColor Line{ 0.0f, 0.898f, 1.0f, 0.28f };
	static inline const FLinearColor Cyan{ 0.0f, 0.898f, 1.0f, 1.0f };
	static inline const FLinearColor Amber{ 1.0f, 0.702f, 0.0f, 1.0f };
	static inline const FLinearColor Green{ 0.0f, 0.902f, 0.463f, 1.0f };
	static inline const FLinearColor White{ 0.95f, 0.97f, 0.99f, 1.0f };
	static inline const FLinearColor Soft{ 0.70f, 0.78f, 0.86f, 1.0f };
	static inline const FLinearColor Dim{ 0.40f, 0.49f, 0.60f, 1.0f };

	static const FSlateBrush* Solid();

	static TSharedRef<SWidget> Text(const FString& Words, const ANSICHAR* Weight, int32 Size, const FLinearColor& Color, int32 Spacing = 0, float WrapAt = 0.0f);

	/** A button with one line of text. The primary one is solid amber. */
	static TSharedRef<SWidget> Button(const FString& Label, bool bPrimary, FOnClicked OnClicked, bool bEnabled = true);

	/** A box with a thin border. */
	static TSharedRef<SWidget> Frame(const TAttribute<FSlateColor>& Border, const FLinearColor& Fill, const FMargin& Padding, TSharedRef<SWidget> Content, float Thickness = 1.0f);

	/** A named bar, filled to 0..1. */
	static TSharedRef<SWidget> Bar(const FString& Name, const FString& Value, float Fill);

	/** A small name with a value under it. */
	static TSharedRef<SWidget> Fact(const FString& Name, const FString& Value, const FLinearColor& Color = White);
};

/** Pictures from /Game/NobleFermi/Menu, loaded once and kept for as long as the owner lives. */
class FFPSMenuPictures
{
public:
	const FSlateBrush* Get(const FString& Name);

private:
	struct FPicture
	{
		TStrongObjectPtr<UTexture2D> Texture;
		FSlateBrush Brush;
	};
	TMap<FString, TSharedPtr<FPicture>> Pictures;
};

/** Runs from one colour into another, to keep text readable on a picture. */
class SFPSFade : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SFPSFade) : _Sideways(false) {}
		SLATE_ARGUMENT(FLinearColor, From)
		SLATE_ARGUMENT(FLinearColor, To)
		SLATE_ARGUMENT(bool, Sideways)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.0f, 1.0f); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 LayerId,
		const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
	FLinearColor From;
	FLinearColor To;
	bool bSideways = false;
};
