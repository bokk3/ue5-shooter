#include "UI/SFPSMenuParts.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

const FSlateBrush* FFPSMenuKit::Solid()
{
	return FCoreStyle::Get().GetBrush("WhiteBrush");
}

TSharedRef<SWidget> FFPSMenuKit::Text(const FString& Words, const ANSICHAR* Weight, int32 Size, const FLinearColor& Color, int32 Spacing, float WrapAt)
{
	FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(Weight, Size);
	Font.LetterSpacing = Spacing;
	return SNew(STextBlock)
		.Text(FText::FromString(Words))
		.Font(Font)
		.ColorAndOpacity(Color)
		.WrapTextAt(WrapAt)
		.LineHeightPercentage(WrapAt > 0.0f ? 1.15f : 1.0f);
}

TSharedRef<SWidget> FFPSMenuKit::Frame(const TAttribute<FSlateColor>& Border, const FLinearColor& Fill, const FMargin& Padding, TSharedRef<SWidget> Content, float Thickness)
{
	return SNew(SBorder)
		.BorderImage(Solid())
		.BorderBackgroundColor(Border)
		.Padding(Thickness)
		[
			SNew(SBorder)
			.BorderImage(Solid())
			.BorderBackgroundColor(Fill)
			.Padding(Padding)
			[
				Content
			]
		];
}

TSharedRef<SWidget> FFPSMenuKit::Button(const FString& Label, bool bPrimary, FOnClicked OnClicked, bool bEnabled)
{
	TSharedPtr<SButton> Made;
	SAssignNew(Made, SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(0.0f)
		.Cursor(EMouseCursor::Hand)
		.IsEnabled(bEnabled)
		.OnClicked(OnClicked);
	TWeakPtr<SButton> Weak = Made;
	const auto Hovered = [Weak]() { return Weak.IsValid() && Weak.Pin()->IsHovered(); };
	const bool bSolid = bPrimary && bEnabled;

	FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 13);
	Font.LetterSpacing = 60;
	Made->SetContent(
		SNew(SBorder)
		.BorderImage(Solid())
		.BorderBackgroundColor_Lambda([Hovered, bSolid, bEnabled]() -> FSlateColor { return bSolid ? (Hovered() ? White : Amber) : Hovered() ? Cyan : Line * (bEnabled ? 1.4f : 0.5f); })
		.Padding(1.0f)
		[
			SNew(SBorder)
			.BorderImage(Solid())
			.BorderBackgroundColor_Lambda([Hovered, bSolid]() -> FSlateColor { return bSolid ? (Hovered() ? FLinearColor(1.0f, 0.80f, 0.20f, 1.0f) : Amber) : Hovered() ? FLinearColor(0.03f, 0.12f, 0.19f, 0.95f) : Glass; })
			.Padding(FMargin(26.0f, 13.0f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(Label))
				.Font(Font)
				.ColorAndOpacity(bSolid ? Void : bEnabled ? White : Dim)
			]
		]);
	return Made.ToSharedRef();
}

TSharedRef<SWidget> FFPSMenuKit::Bar(const FString& Name, const FString& Value, float Fill)
{
	Fill = FMath::Clamp(Fill, 0.02f, 1.0f);
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f)[ Text(Name, "Bold", 9, Dim, 60) ]
			+ SHorizontalBox::Slot().AutoWidth()[ Text(Value, "Bold", 9, White) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)
		[
			SNew(SBox).HeightOverride(5.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(Fill)[ SNew(SBorder).BorderImage(Solid()).BorderBackgroundColor(Cyan) ]
				+ SHorizontalBox::Slot().FillWidth(1.001f - Fill)[ SNew(SBorder).BorderImage(Solid()).BorderBackgroundColor(FLinearColor(1.0f, 1.0f, 1.0f, 0.08f)) ]
			]
		];
}

TSharedRef<SWidget> FFPSMenuKit::Fact(const FString& Name, const FString& Value, const FLinearColor& Color)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Text(Name, "Bold", 8, Dim, 80) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 3.0f, 0.0f, 0.0f)[ Text(Value, "Bold", 13, Color) ];
}

const FSlateBrush* FFPSMenuPictures::Get(const FString& Name)
{
	if (const TSharedPtr<FPicture>* Known = Pictures.Find(Name))
	{
		return &(*Known)->Brush;
	}
	TSharedPtr<FPicture> Picture = MakeShared<FPicture>();
	Picture->Texture.Reset(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/NobleFermi/Menu/%s.%s"), *Name, *Name)));
	if (UTexture2D* Texture = Picture->Texture.Get())
	{
		Picture->Brush.SetResourceObject(Texture);
		// Not GetSizeX: in the editor that is still a placeholder when the texture has just been loaded.
		Picture->Brush.ImageSize = FVector2D(Texture->GetImportedSize());
		Picture->Brush.DrawAs = ESlateBrushDrawType::Image;
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Menu] picture %s is missing, run Scripts/Menu/import_menu_art.py"), *Name);
		Picture->Brush.DrawAs = ESlateBrushDrawType::NoDrawType;
	}
	return &Pictures.Add(Name, Picture)->Brush;
}

void SFPSFade::Construct(const FArguments& InArgs)
{
	From = InArgs._From;
	To = InArgs._To;
	bSideways = InArgs._Sideways;
	SetVisibility(EVisibility::HitTestInvisible);
}

int32 SFPSFade::OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2D Size = Geometry.GetLocalSize();
	const FLinearColor Tint = Style.GetColorAndOpacityTint();
	TArray<FSlateGradientStop> Stops;
	Stops.Emplace(FVector2D::ZeroVector, From * Tint);
	Stops.Emplace(Size, To * Tint);
	FSlateDrawElement::MakeGradient(Out, LayerId, Geometry.ToPaintGeometry(), Stops, bSideways ? Orient_Vertical : Orient_Horizontal);
	return LayerId;
}
