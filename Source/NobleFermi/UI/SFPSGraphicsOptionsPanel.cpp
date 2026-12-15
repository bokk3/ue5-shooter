#include "UI/SFPSGraphicsOptionsPanel.h"
#include "Engine/World.h"
#include "Settings/FPSGraphicsOptions.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "UI/FPSSystemCheckWidget.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SUniformGridPanel.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SToolTip.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor Cyan(0.0f, 0.90f, 1.0f, 1.0f), Amber(1.0f, 0.70f, 0.0f, 1.0f), Muted(0.55f, 0.65f, 0.75f, 1.0f), Grey(0.30f, 0.33f, 0.37f, 1.0f);

	FSlateFontInfo PanelFont(const ANSICHAR* Weight, int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Weight, Size);
	}
}

void SFPSGraphicsOptionsPanel::Construct(const FArguments& InArgs, UWorld* InWorld)
{
	World = InWorld;
	OnChanged = InArgs._OnChanged;

	TSharedRef<SUniformGridPanel> Grid = SNew(SUniformGridPanel).SlotPadding(FMargin(3.0f, 2.0f));
	for (int32 Index = 0; Index < (int32)EFPSGraphicsOption::Count; ++Index)
	{
		const EFPSGraphicsOption Option = (EFPSGraphicsOption)Index;
		const bool bCan = UFPSGraphicsOptions::IsSupported(Option);
		Grid->AddSlot(Index % 2, Index / 2)
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(bCan ? FLinearColor(0.06f, 0.11f, 0.16f, 0.95f) : FLinearColor(0.035f, 0.04f, 0.045f, 0.95f))
			.Padding(1.0f)
			.ToolTip(
				SNew(SToolTip)
				.BorderImage(FAppStyle::Get().GetBrush("WhiteBrush"))
				[
					SNew(SBorder)
					.BorderImage(FAppStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(FLinearColor(0.02f, 0.035f, 0.055f, 1.0f))
					.Padding(FMargin(14.0f, 10.0f))
					[
						SNew(STextBlock)
						.Text(UFPSGraphicsOptions::GetTooltip(Option))
						.Font(PanelFont("Regular", 10))
						.ColorAndOpacity(bCan ? FLinearColor(0.90f, 0.96f, 1.0f, 1.0f) : FLinearColor(1.0f, 0.82f, 0.45f, 1.0f))
						.WrapTextAt(380.0f)
					]
				])
			[
				SNew(SBox)
				.HeightOverride(32.0f)
				[
					SNew(SButton)
					.ButtonColorAndOpacity(FLinearColor(0.10f, 0.16f, 0.22f, 0.6f))
					.IsEnabled(bCan)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					.OnClicked_Lambda([this, Option]()
					{
						UFPSGraphicsOptions::Set(World.Get(), Option, !UFPSGraphicsOptions::IsWanted(Option));
						OnChanged.ExecuteIfBound();
						return FReply::Handled();
					})
					[
						SNew(STextBlock)
						.Font(PanelFont("Bold", 9))
						.Text_Lambda([Option]() { return UFPSGraphicsOptions::GetLabel(Option); })
						// On but without effect (ray tracing while Lumen is off) stays blue-grey.
						.ColorAndOpacity_Lambda([Option, bCan]() { return FSlateColor(!bCan ? Grey : UFPSGraphicsOptions::IsActive(Option) ? Amber : Muted); })
					]
				]
			]
		];
	}
	const int32 Last = (int32)EFPSGraphicsOption::Count;
	Grid->AddSlot(Last % 2, Last / 2)
	[
		SNew(SBox)
		.HeightOverride(34.0f)
		[
			SNew(SButton)
			.ButtonColorAndOpacity(FLinearColor(0.0f, 0.30f, 0.36f, 0.6f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked_Lambda([this]()
			{
				UFPSSystemCheckWidget::Show(World.Get());
				return FReply::Handled();
			})
			[
				SNew(STextBlock)
				.Font(PanelFont("Bold", 9))
				.Text(FText::FromString(TEXT("SYSTEM CHECK")))
				.ColorAndOpacity(Cyan)
			]
		]
	];

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(3.0f, 0.0f, 3.0f, 4.0f)
		[
			SNew(STextBlock)
			.Font(PanelFont("Regular", 8))
			.Text(FText::FromString(UFPSGraphicsOptions::GetSystem().Describe() + TEXT("  //  hover a switch for what it does")))
			.ColorAndOpacity(Muted)
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			Grid
		]
	];
}
