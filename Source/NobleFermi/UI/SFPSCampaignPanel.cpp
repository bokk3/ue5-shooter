#include "UI/SFPSCampaignPanel.h"
#include "Framework/Application/SlateApplication.h"
#include "Mission/FPSCampaignSave.h"
#include "Mission/FPSMissionList.h"
#include "Styling/CoreStyle.h"
#include "Weapons/FPSWeaponDataAsset.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	FString MissionTime(float Seconds)
	{
		const int32 Whole = FMath::RoundToInt(Seconds);
		return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
	}
}

void SFPSCampaignPanel::Construct(const FArguments& InArgs)
{
	OnPlay = InArgs._OnPlay;
	OnLoadout = InArgs._OnLoadout;
	if (const FFPSMissionInfo* Last = FFPSMissionInfo::Find(UFPSCampaignSave::Get().LastMission))
	{
		Selected = Previous = Last->Number;
	}

	const auto Poster = [this](bool bNew)
	{
		return SNew(SScaleBox)
			.Stretch(EStretch::ScaleToFill)
			[
				SNew(SImage)
				.Image_Lambda([this, bNew]() { return Pictures.Get(FString::Printf(TEXT("T_Mission_%d"), bNew ? Selected : Previous)); })
				.ColorAndOpacity_Lambda([this, bNew]() -> FSlateColor { return FLinearColor(1.0f, 1.0f, 1.0f, bNew ? GetFade() : 1.0f); })
				// The new picture settles in slowly.
				.RenderTransformPivot(FVector2D(0.5f, 0.5f))
				.RenderTransform_Lambda([this, bNew]() -> TOptional<FSlateRenderTransform>
				{
					const double Age = FSlateApplication::Get().GetCurrentTime() - ChangedAt;
					return FSlateRenderTransform(1.0f + (bNew ? 0.05f * FMath::Exp(-(float)Age * 0.5f) : 0.0f));
				})
			];
	};

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(Solid())
		.BorderBackgroundColor(Line)
		.Padding(1.0f)
		.Clipping(EWidgetClipping::ClipToBounds)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()[ SNew(SBorder).BorderImage(Solid()).BorderBackgroundColor(Void) ]
			+ SOverlay::Slot()[ Poster(false) ]
			+ SOverlay::Slot()[ Poster(true) ]
			+ SOverlay::Slot().HAlign(HAlign_Left)[ SNew(SBox).WidthOverride(980.0f)[ SNew(SFPSFade).Sideways(true).From(Void.CopyWithNewOpacity(0.92f)).To(Void.CopyWithNewOpacity(0.0f)) ] ]
			+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(430.0f)[ SNew(SFPSFade).From(Void.CopyWithNewOpacity(0.0f)).To(Void.CopyWithNewOpacity(0.97f)) ] ]
			+ SOverlay::Slot().VAlign(VAlign_Top)[ SNew(SBox).HeightOverride(120.0f)[ SNew(SFPSFade).From(Void.CopyWithNewOpacity(0.75f)).To(Void.CopyWithNewOpacity(0.0f)) ] ]
			+ SOverlay::Slot().Padding(FMargin(34.0f, 24.0f, 34.0f, 22.0f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().FillHeight(1.0f)[ SAssignNew(Story, SBox) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 20.0f, 0.0f, 0.0f)[ SAssignNew(Strip, SBox) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 20.0f, 0.0f, 0.0f)[ SAssignNew(Cards, SBox) ]
			]
		]
	];
	Refresh();
}

void SFPSCampaignPanel::Refresh()
{
	Story->SetContent(MakeStory());
	Strip->SetContent(MakeLoadoutStrip());
	Cards->SetContent(MakeCards());
}

const FFPSMissionInfo& SFPSCampaignPanel::GetMission() const
{
	return FFPSMissionInfo::GetAll()[Selected - 1];
}

float SFPSCampaignPanel::GetFade() const
{
	return FMath::SmoothStep(0.0f, 0.45f, (float)(FSlateApplication::Get().GetCurrentTime() - ChangedAt));
}

void SFPSCampaignPanel::SelectMission(int32 Number)
{
	Number = FMath::Clamp(Number, 1, FFPSMissionInfo::GetAll().Num());
	if (Number != Selected)
	{
		Previous = Selected;
		Selected = Number;
		ChangedAt = FSlateApplication::Get().GetCurrentTime();
		Story->SetContent(MakeStory());
	}
}

TSharedRef<SWidget> SFPSCampaignPanel::MakeStory()
{
	const FFPSMissionInfo& Mission = GetMission();
	const FFPSMissionRecord* Record = UFPSCampaignSave::Get().FindRecord(Mission.Id);
	const bool bPlayable = Mission.IsPlayable();
	const FFPSMissionCheckpoint* Checkpoint = bPlayable ? UFPSCampaignSave::Get().FindCheckpoint(Mission.Id) : nullptr;
	const bool bContinue = Checkpoint != nullptr;

	TSharedRef<SHorizontalBox> Facts = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 34.0f, 0.0f)[ Fact(TEXT("LENGTH"), Mission.Length) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 34.0f, 0.0f)[ Fact(TEXT("HOW YOU PLAY IT"), Mission.Style) ];
	if (Checkpoint)
	{
		Facts->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 34.0f, 0.0f)[ Fact(TEXT("CHECKPOINT"), FString::Printf(TEXT("%s, %s"), *Checkpoint->AreaName, *MissionTime(Checkpoint->Seconds)), Amber) ];
	}
	if (Record)
	{
		Facts->AddSlot().AutoWidth().Padding(0.0f, 0.0f, 34.0f, 0.0f)[ Fact(TEXT("BEST TIME"), MissionTime(Record->BestSeconds), Green) ];
		Facts->AddSlot().AutoWidth()[ Fact(TEXT("FEWEST DEATHS"), FString::FromInt(Record->FewestDeaths), Green) ];
	}

	TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).MinDesiredWidth(250.0f)
			[
				Button(!bPlayable ? TEXT("NOT BUILT YET") : bContinue ? TEXT("CONTINUE") : Record ? TEXT("PLAY AGAIN") : TEXT("START MISSION"), true, FOnClicked::CreateLambda([this, bContinue]()
				{
					OnPlay.ExecuteIfBound(GetMission(), bContinue);
					return FReply::Handled();
				}), bPlayable)
			]
		];
	if (bContinue)
	{
		Buttons->AddSlot().AutoWidth().Padding(12.0f, 0.0f, 0.0f, 0.0f)
		[
			Button(TEXT("START OVER"), false, FOnClicked::CreateLambda([this]()
			{
				OnPlay.ExecuteIfBound(GetMission(), false);
				return FReply::Handled();
			}))
		];
	}
	Buttons->AddSlot().AutoWidth().Padding(12.0f, 0.0f, 0.0f, 0.0f)
	[
		Button(TEXT("CHANGE LOADOUT"), false, FOnClicked::CreateLambda([this]()
		{
			OnLoadout.ExecuteIfBound(EFPSLoadoutSlot::Large1);
			return FReply::Handled();
		}))
	];

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ Text(TEXT("SINGLE PLAYER"), "Bold", 12, Amber, 200) ]
			+ SHorizontalBox::Slot().AutoWidth().Padding(16.0f, 0.0f, 0.0f, 0.0f)
			[
				Text(FString::Printf(TEXT("ACT %d  //  %s"), Mission.GetAct(), Mission.GetActName()), "Bold", 12, Soft, 200)
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.0f)[ SNew(SSpacer) ]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(FString::Printf(TEXT("%02d"), Mission.Number), "Bold", 20, Amber) ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.0f, 0.0f)[ SNew(SBox).WidthOverride(46.0f).HeightOverride(2.0f)[ SNew(SBorder).BorderImage(Solid()).BorderBackgroundColor(Amber) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ Text(Mission.Meaning, "Bold", 13, Soft, 160) ]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(-3.0f, 2.0f, 0.0f, 0.0f)[ Text(Mission.Title, "Black", 56, White, -10) ]
		+ SVerticalBox::Slot().AutoHeight()[ Text(Mission.Place, "Regular", 15, Cyan) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 18.0f)[ Text(Mission.Brief, "Regular", 13, Soft, 0, 640.0f) ]
		+ SVerticalBox::Slot().AutoHeight()[ Facts ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 0.0f).HAlign(HAlign_Left)
		[
			Buttons
		];
}

TSharedRef<SWidget> SFPSCampaignPanel::MakeLoadoutStrip()
{
	static const TCHAR* Names[] = { TEXT("LARGE 1"), TEXT("LARGE 2"), TEXT("PISTOL"), TEXT("BLADE"), TEXT("FRAG"), TEXT("FLASH") };
	const FFPSLoadout& Loadout = UFPSCampaignSave::Get().Loadout;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < FFPSLoadout::NumSlots; ++Index)
	{
		const EFPSLoadoutSlot Slot = (EFPSLoadoutSlot)Index;
		const FName Id = Loadout.Get(Slot);
		const UFPSWeaponDataAsset* Data = FFPSLoadout::LoadData(Id);
		TSharedPtr<SButton> Made;
		SAssignNew(Made, SButton)
			.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
			.ContentPadding(0.0f)
			.Cursor(EMouseCursor::Hand)
			.OnClicked_Lambda([this, Slot]()
			{
				OnLoadout.ExecuteIfBound(Slot);
				return FReply::Handled();
			});
		TWeakPtr<SButton> Weak = Made;
		Made->SetContent(Frame(TAttribute<FSlateColor>::CreateLambda([Weak]() -> FSlateColor { return Weak.IsValid() && Weak.Pin()->IsHovered() ? Cyan : Line * 0.8f; }),
			FLinearColor(0.010f, 0.024f, 0.046f, 0.72f), FMargin(8.0f, 6.0f),
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(76.0f).HeightOverride(38.0f)
				[
					SNew(SImage).Image(Data ? Pictures.Get(TEXT("T_Icon_") + Id.ToString()) : FCoreStyle::Get().GetBrush("NoBrush"))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(7.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[ Text(Names[Index], "Bold", 7, Dim, 100) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)[ Text(Data ? Data->WeaponDisplayName.ToString() : TEXT("Empty"), "Bold", 10, Data ? White : Dim) ]
			]));
		Row->AddSlot().FillWidth(Index < 2 ? 1.15f : 1.0f).Padding(Index ? 8.0f : 0.0f, 0.0f, 0.0f, 0.0f)[ Made.ToSharedRef() ];
	}
	return Row;
}

TSharedRef<SWidget> SFPSCampaignPanel::MakeCard(const FFPSMissionInfo& Mission)
{
	const FFPSMissionRecord* Record = UFPSCampaignSave::Get().FindRecord(Mission.Id);
	const bool bPlayable = Mission.IsPlayable();
	const int32 Number = Mission.Number;

	TSharedPtr<SButton> Made;
	SAssignNew(Made, SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(0.0f)
		.Cursor(EMouseCursor::Hand)
		.OnClicked_Lambda([this, Number]()
		{
			SelectMission(Number);
			return FReply::Handled();
		});
	TWeakPtr<SButton> Weak = Made;
	const auto Hovered = [Weak]() { return Weak.IsValid() && Weak.Pin()->IsHovered(); };

	Made->SetContent(Frame(TAttribute<FSlateColor>::CreateLambda([this, Number, Hovered]() -> FSlateColor { return Number == Selected ? Amber : Hovered() ? Cyan : Line * 0.8f; }),
		Void, FMargin(0.0f),
		SNew(SBox).HeightOverride(112.0f).Clipping(EWidgetClipping::ClipToBounds)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFill)
				[
					SNew(SImage)
					.Image(Pictures.Get(FString::Printf(TEXT("T_Mission_%d"), Number)))
					.ColorAndOpacity_Lambda([this, Number, Hovered, bPlayable]() -> FSlateColor
					{
						const float Light = Number == Selected || Hovered() ? 1.0f : bPlayable ? 0.8f : 0.42f;
						return FLinearColor(Light, Light, Light, 1.0f);
					})
				]
			]
			+ SOverlay::Slot().VAlign(VAlign_Bottom)[ SNew(SBox).HeightOverride(70.0f)[ SNew(SFPSFade).From(Void.CopyWithNewOpacity(0.0f)).To(Void.CopyWithNewOpacity(0.95f)) ] ]
			+ SOverlay::Slot().VAlign(VAlign_Top)[ SNew(SBox).HeightOverride(42.0f)[ SNew(SFPSFade).From(Void.CopyWithNewOpacity(0.85f)).To(Void.CopyWithNewOpacity(0.0f)) ] ]
			+ SOverlay::Slot().VAlign(VAlign_Top).Padding(9.0f, 6.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f)[ Text(FString::Printf(TEXT("%02d"), Number), "Bold", 12, bPlayable ? Amber : Soft) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Text(Record ? TEXT("DONE ") + MissionTime(Record->BestSeconds) : bPlayable ? TEXT("READY") : TEXT("NOT BUILT YET"), "Bold", 7, Record ? Green : bPlayable ? White : Soft, 40)
				]
			]
			+ SOverlay::Slot().VAlign(VAlign_Bottom).Padding(9.0f, 0.0f, 4.0f, 8.0f)[ Text(Mission.Title, "Bold", 11, White) ]
		], 2.0f));
	return Made.ToSharedRef();
}

TSharedRef<SWidget> SFPSCampaignPanel::MakeCards()
{
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	int32 Act = 0;
	TSharedPtr<SHorizontalBox> Group;
	for (const FFPSMissionInfo& Mission : FFPSMissionInfo::GetAll())
	{
		if (Mission.GetAct() != Act)
		{
			Act = Mission.GetAct();
			Row->AddSlot().FillWidth(Act == 1 ? 2.0f : 3.0f).Padding(Act > 1 ? 20.0f : 0.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 7.0f)[ Text(FString::Printf(TEXT("ACT %d  //  %s"), Act, Mission.GetActName()), "Bold", 8, Dim, 120) ]
				+ SVerticalBox::Slot().AutoHeight()[ SAssignNew(Group, SHorizontalBox) ]
			];
		}
		Group->AddSlot().FillWidth(1.0f).Padding(Group->NumSlots() ? 8.0f : 0.0f, 0.0f, 0.0f, 0.0f)[ MakeCard(Mission) ];
	}
	return Row;
}
