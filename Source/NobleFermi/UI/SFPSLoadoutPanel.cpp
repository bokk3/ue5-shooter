#include "UI/SFPSLoadoutPanel.h"
#include "Mission/FPSCampaignSave.h"
#include "Styling/CoreStyle.h"
#include "Weapons/FPSWeaponDataAsset.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBackgroundBlur.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"

namespace
{
	struct FLoadoutSlotText
	{
		const TCHAR* Name;
		const TCHAR* Key;
		const TCHAR* Note;
	};

	const FLoadoutSlotText& SlotText(EFPSLoadoutSlot Slot)
	{
		static const FLoadoutSlotText All[] = {
			{ TEXT("LARGE WEAPON 1"), TEXT("1"), TEXT("Comes with a suppressor: guards far away do not hear it.") },
			{ TEXT("LARGE WEAPON 2"), TEXT("2"), TEXT("No suppressor. Everybody hears it.") },
			{ TEXT("PISTOL"),         TEXT("3"), TEXT("For when the magazine is empty and there is no time to reload.") },
			{ TEXT("BLADE"),          TEXT("X"), TEXT("Silent. One hit from behind always kills.") },
			{ TEXT("FRAG"),           TEXT("G"), TEXT("One at a time. A checkpoint gives it back.") },
			{ TEXT("FLASHBANG"),      TEXT("T"), TEXT("One at a time. A checkpoint gives it back.") },
		};
		return All[(int32)Slot];
	}

	bool IsGunSlot(EFPSLoadoutSlot Slot)
	{
		return Slot <= EFPSLoadoutSlot::Sidearm;
	}
}

void SFPSLoadoutPanel::Construct(const FArguments& InArgs)
{
	OnDone = InArgs._OnDone;
	ChildSlot
	[
		SNew(SBackgroundBlur)
		.BlurStrength(14.0f)
		.Padding(0.0f)
		[
			Frame(FSlateColor(Line), FLinearColor(0.006f, 0.016f, 0.032f, 0.90f), FMargin(34.0f, 24.0f, 34.0f, 22.0f),
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()[ Text(TEXT("LOADOUT"), "Black", 34, White) ]
						+ SVerticalBox::Slot().AutoHeight()[ Text(TEXT("Two large weapons, a pistol, a blade, one frag and one flashbang. Guns come with all their ammo."), "Regular", 12, Soft) ]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						Button(TEXT("TO THE MISSIONS"), true, FOnClicked::CreateLambda([this]()
						{
							OnDone.ExecuteIfBound();
							return FReply::Handled();
						}))
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, 22.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(500.0f)[ SAssignNew(Slots, SBox) ] ]
					+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(30.0f, 0.0f, 0.0f, 0.0f)[ SAssignNew(Choices, SBox) ]
				])
		]
	];
	Refresh();
}

void SFPSLoadoutPanel::SelectSlot(EFPSLoadoutSlot Slot)
{
	Selected = Slot;
	Refresh();
}

void SFPSLoadoutPanel::Choose(FName Id)
{
	UFPSCampaignSave& Save = UFPSCampaignSave::Get();
	Save.Loadout.Put(Selected, Id);
	Save.Save();
	Refresh();
}

TSharedRef<SWidget> SFPSLoadoutPanel::MakeIcon(FName Id, float Width)
{
	return SNew(SBox).WidthOverride(Width).HeightOverride(Width * 0.5f)
		[
			SNew(SImage).Image(Id.IsNone() ? FCoreStyle::Get().GetBrush("NoBrush") : Pictures.Get(TEXT("T_Icon_") + Id.ToString()))
		];
}

void SFPSLoadoutPanel::Refresh()
{
	const FName Carried = UFPSCampaignSave::Get().Loadout.Get(Selected);

	TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	for (int32 Index = 0; Index < FFPSLoadout::NumSlots; ++Index)
	{
		Column->AddSlot().FillHeight(1.0f).Padding(0.0f, Index ? 8.0f : 0.0f, 0.0f, 0.0f)[ MakeSlot((EFPSLoadoutSlot)Index) ];
	}
	Slots->SetContent(Column);

	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (const FFPSLoadoutItem& Item : FFPSLoadout::GetAllItems())
	{
		if (FFPSLoadout::Fits(Selected, Item.Id))
		{
			Row->AddSlot().FillWidth(1.0f).Padding(0.0f, 0.0f, 10.0f, 0.0f)[ MakeChoice(Item.Id) ];
		}
	}
	Row->AddSlot().FillWidth(0.6f)[ MakeChoice(NAME_None) ];

	Choices->SetContent(
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.0f)[ MakeDetails(Carried) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 18.0f, 0.0f, 8.0f)[ Text(FString(TEXT("CHOOSE  //  ")) + SlotText(Selected).Name, "Bold", 10, Dim, 120) ]
		+ SVerticalBox::Slot().AutoHeight()[ SNew(SBox).HeightOverride(168.0f)[ Row ] ]);
}

TSharedRef<SWidget> SFPSLoadoutPanel::MakeSlot(EFPSLoadoutSlot Slot)
{
	const FName Id = UFPSCampaignSave::Get().Loadout.Get(Slot);
	const UFPSWeaponDataAsset* Data = FFPSLoadout::LoadData(Id);
	const FFPSLoadoutItem* Item = FFPSLoadout::Find(Id);
	const bool bSelected = Slot == Selected;

	FString Ammo;
	if (Data && IsGunSlot(Slot))
	{
		Ammo = FString::Printf(TEXT("%d + %d rounds"), Data->MagazineCapacity, Data->ReserveAmmo);
	}

	TSharedPtr<SButton> Made;
	SAssignNew(Made, SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(0.0f)
		.Cursor(EMouseCursor::Hand)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.OnClicked_Lambda([this, Slot]()
		{
			SelectSlot(Slot);
			return FReply::Handled();
		});
	TWeakPtr<SButton> Weak = Made;
	Made->SetContent(Frame(TAttribute<FSlateColor>::CreateLambda([Weak, bSelected]() -> FSlateColor { return bSelected ? Amber : Weak.IsValid() && Weak.Pin()->IsHovered() ? Cyan : Line * 0.8f; }),
		bSelected ? FLinearColor(0.045f, 0.050f, 0.050f, 1.0f) : FLinearColor(0.012f, 0.030f, 0.056f, 0.95f), FMargin(16.0f, 6.0f),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ MakeIcon(Id, 176.0f) ]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(18.0f, 0.0f, 0.0f, 0.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Text(SlotText(Slot).Name, "Bold", 8, bSelected ? Amber : Dim, 100) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 1.0f)[ Text(Data ? Data->WeaponDisplayName.ToString() : TEXT("Empty"), "Bold", 15, Data ? White : Dim) ]
			+ SVerticalBox::Slot().AutoHeight()[ Text(!Ammo.IsEmpty() ? Ammo : Item ? FString(Item->Kind) : TEXT("Nothing in this slot"), "Regular", 10, Soft) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			Frame(FSlateColor(Line), Void, FMargin(9.0f, 5.0f), Text(SlotText(Slot).Key, "Bold", 11, Soft))
		], bSelected ? 2.0f : 1.0f));
	return Made.ToSharedRef();
}

TSharedRef<SWidget> SFPSLoadoutPanel::MakeDetails(FName Id)
{
	const UFPSWeaponDataAsset* Data = FFPSLoadout::LoadData(Id);
	const FFPSLoadoutItem* Item = FFPSLoadout::Find(Id);
	const FLoadoutSlotText& Words = SlotText(Selected);

	TSharedRef<SVerticalBox> Facts = SNew(SVerticalBox);
	const auto AddBar = [&Facts](const TCHAR* Name, const FString& Value, float Fill)
	{
		Facts->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 13.0f)[ Bar(Name, Value, Fill) ];
	};
	if (Data && IsGunSlot(Selected))
	{
		AddBar(TEXT("DAMAGE"), FString::Printf(TEXT("%.0f"), Data->BaseDamage), Data->BaseDamage / 120.0f);
		AddBar(TEXT("SPEED"), FString::Printf(TEXT("%.0f rounds a minute"), Data->FireRateRPM), Data->FireRateRPM / 800.0f);
		AddBar(TEXT("RANGE"), FString::Printf(TEXT("%.0f m"), Data->EffectiveRangeMeters), FMath::Sqrt(Data->EffectiveRangeMeters / 800.0f));
		AddBar(TEXT("MAGAZINE"), FString::Printf(TEXT("%d"), Data->MagazineCapacity), Data->MagazineCapacity / 30.0f);
		AddBar(TEXT("SPARE AMMO"), FString::Printf(TEXT("%d"), Data->ReserveAmmo), Data->ReserveAmmo / 180.0f);
		AddBar(TEXT("RELOAD"), FString::Printf(TEXT("%.1f s"), Data->ReloadTimeSeconds), 1.0f - Data->ReloadTimeSeconds / 5.0f);
	}
	else if (Item && Selected == EFPSLoadoutSlot::Blade)
	{
		AddBar(TEXT("DAMAGE FROM THE FRONT"), FString::Printf(TEXT("%.0f"), Item->Blade.Damage), Item->Blade.Damage / 130.0f);
		AddBar(TEXT("REACH"), FString::Printf(TEXT("%.1f m"), Item->Blade.Reach / 100.0f), Item->Blade.Reach / 250.0f);
		AddBar(TEXT("SPEED"), FString::Printf(TEXT("%.2f s a swing"), Item->Blade.Seconds), 1.25f - Item->Blade.Seconds);
	}

	return Frame(FSlateColor(Line * 0.8f), FLinearColor(0.012f, 0.030f, 0.056f, 0.95f), FMargin(32.0f, 24.0f),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Text(Item ? Item->Kind : Words.Name, "Bold", 10, Amber, 140) ]
			+ SVerticalBox::Slot().AutoHeight()[ Text(Data ? Data->WeaponDisplayName.ToString().ToUpper() : TEXT("EMPTY"), "Black", 30, White) ]
			+ SVerticalBox::Slot().FillHeight(1.0f).Padding(0.0f, 14.0f)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[ MakeIcon(Id, 512.0f) ]
			]
			+ SVerticalBox::Slot().AutoHeight()[ Text(Item ? Item->GoodAt : TEXT("You go in without one. Nobody stops you."), "Regular", 14, White, 0, 560.0f) ]
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 8.0f, 0.0f, 0.0f)[ Text(Words.Note, "Regular", 12, Cyan, 0, 560.0f) ]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(34.0f, 0.0f, 0.0f, 0.0f)[ SNew(SBox).WidthOverride(270.0f)[ Facts ] ]);
}

TSharedRef<SWidget> SFPSLoadoutPanel::MakeChoice(FName Id)
{
	const UFPSWeaponDataAsset* Data = FFPSLoadout::LoadData(Id);
	const FFPSLoadoutItem* Item = FFPSLoadout::Find(Id);
	const FFPSLoadout& Loadout = UFPSCampaignSave::Get().Loadout;
	const bool bCarried = Loadout.Get(Selected) == Id;
	// The gun from the other large slot: choosing it swaps the two.
	const bool bOther = !bCarried && !Id.IsNone() && Loadout.Items.Contains(Id);

	TSharedPtr<SButton> Made;
	SAssignNew(Made, SButton)
		.ButtonStyle(&FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder"))
		.ContentPadding(0.0f)
		.Cursor(EMouseCursor::Hand)
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		.OnClicked_Lambda([this, Id]()
		{
			Choose(Id);
			return FReply::Handled();
		});
	TWeakPtr<SButton> Weak = Made;
	Made->SetContent(Frame(TAttribute<FSlateColor>::CreateLambda([Weak, bCarried]() -> FSlateColor { return bCarried ? Amber : Weak.IsValid() && Weak.Pin()->IsHovered() ? Cyan : Line * 0.8f; }),
		bCarried ? FLinearColor(0.045f, 0.050f, 0.050f, 1.0f) : FLinearColor(0.012f, 0.030f, 0.056f, 0.95f), FMargin(12.0f, 10.0f),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[ Text(bCarried ? TEXT("CARRYING") : bOther ? TEXT("IN THE OTHER SLOT") : TEXT(" "), "Bold", 7, bCarried ? Amber : Cyan, 80) ]
		+ SVerticalBox::Slot().FillHeight(1.0f)
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[ MakeIcon(Id, 200.0f) ]
		]
		+ SVerticalBox::Slot().AutoHeight()[ Text(Data ? Data->WeaponDisplayName.ToString() : TEXT("Leave empty"), "Bold", 11, Data ? White : Soft) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)[ Text(Item ? Item->Kind : TEXT(" "), "Regular", 8, Dim, 40) ], bCarried ? 2.0f : 1.0f));
	return Made.ToSharedRef();
}
