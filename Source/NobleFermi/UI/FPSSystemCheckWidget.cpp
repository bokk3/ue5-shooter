#include "UI/FPSSystemCheckWidget.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Settings/FPSGraphicsOptions.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void UFPSSystemCheckWidget::Show(UWorld* World)
{
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (UFPSSystemCheckWidget* Widget = PC ? CreateWidget<UFPSSystemCheckWidget>(PC, UFPSSystemCheckWidget::StaticClass()) : nullptr)
	{
		Widget->AddToViewport(500);
	}
}

FReply UFPSSystemCheckWidget::Close()
{
	UFPSGraphicsOptions::MarkSystemCheckSeen();
	RemoveFromParent();
	return FReply::Handled();
}

TSharedRef<SWidget> UFPSSystemCheckWidget::RebuildWidget()
{
	const FLinearColor Cyan(0.0f, 0.90f, 1.0f, 1.0f), Amber(1.0f, 0.70f, 0.0f, 1.0f), White(0.90f, 0.96f, 1.0f, 1.0f), Muted(0.55f, 0.65f, 0.75f, 1.0f), Green(0.2f, 0.9f, 0.5f, 1.0f);
	const FSlateBrush* Plain = FAppStyle::Get().GetBrush("WhiteBrush");
	auto Text = [](const FString& Words, const ANSICHAR* Weight, int32 Size, const FLinearColor& Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Words)).Font(FCoreStyle::GetDefaultFontStyle(Weight, Size)).ColorAndOpacity(Color).AutoWrapText(true);
	};
	static const TCHAR* PresetNames[] = { TEXT("LAPTOP / ESPORTS"), TEXT("BALANCED"), TEXT("HIGH"), TEXT("ULTRA") };
	const FFPSSystemProfile& System = UFPSGraphicsOptions::GetSystem();

	TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	int32 Missing = 0;
	for (const EFPSGraphicsOption Option : { EFPSGraphicsOption::Lumen, EFPSGraphicsOption::RayTracing, EFPSGraphicsOption::VirtualShadows })
	{
		const bool bCan = UFPSGraphicsOptions::IsSupported(Option);
		Missing += bCan ? 0 : 1;
		Rows->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(0.45f) [ Text(UFPSGraphicsOptions::GetName(Option), "Bold", 11, bCan ? White : Muted) ]
			+ SHorizontalBox::Slot().FillWidth(0.55f) [ Text(bCan ? FString(TEXT("READY")) : TEXT("REPLACED BY ") + UFPSGraphicsOptions::GetReplacement(Option), "Bold", 11, bCan ? Green : Amber) ]
		];
	}
	const FString Story = Missing == 0
		? TEXT("This PC can do everything the game has.")
		: System.bDirectX11 && !System.bIntegrated
			? TEXT("The game runs in DirectX 11 mode, so these effects are off and something else takes their place. If your card can do DirectX 12 with shader model 6, start the game with Launch_Menu.bat to see all of it.")
			: TEXT("Your graphics card cannot draw these effects, so the game uses ones that do work here. Everything plays the same; on a PC with a newer card the full version is on by itself.");

	return SNew(SBorder)
		.BorderImage(Plain)
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.72f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(Plain)
			.BorderBackgroundColor(FLinearColor(0.0f, 0.45f, 0.5f, 1.0f))
			.Padding(1.0f)
			[
				SNew(SBorder)
				.BorderImage(Plain)
				.BorderBackgroundColor(FLinearColor(0.02f, 0.035f, 0.055f, 1.0f))
				.Padding(FMargin(30.0f, 24.0f))
				[
					SNew(SBox)
					.WidthOverride(580.0f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight() [ Text(TEXT("SYSTEM CHECK"), "Bold", 18, Cyan) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 14.0f) [ Text(System.Describe(), "Regular", 10, Muted) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f) [ Text(Story, "Regular", 11, White) ]
						+ SVerticalBox::Slot().AutoHeight() [ Rows ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 16.0f)
						[
							Text(FString::Printf(TEXT("Best preset for this PC: %s. Every effect has its own switch in the settings."), PresetNames[System.RecommendedPreset]), "Regular", 10, Muted)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SBox)
							.HeightOverride(40.0f)
							[
								SNew(SButton)
								.ButtonColorAndOpacity(FLinearColor(0.0f, 0.35f, 0.42f, 1.0f))
								.HAlign(HAlign_Center)
								.VAlign(VAlign_Center)
								.OnClicked(FOnClicked::CreateUObject(this, &UFPSSystemCheckWidget::Close))
								[
									Text(TEXT("CONTINUE"), "Bold", 12, White)
								]
							]
						]
					]
				]
			]
		];
}
