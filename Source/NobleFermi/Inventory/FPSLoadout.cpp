#include "Inventory/FPSLoadout.h"
#include "Weapons/FPSWeaponDataAsset.h"

FFPSLoadout::FFPSLoadout()
{
	Items = { TEXT("W01_NF98"), TEXT("W04_Breacher12"), TEXT("W06_Spectre45"), TEXT("W11_Stiletto"), TEXT("W08_GrenadeM67"), TEXT("W09_Stun9") };
}

const TArray<FFPSLoadoutItem>& FFPSLoadout::GetAllItems()
{
	static const TArray<FFPSLoadoutItem> All = {
		{ TEXT("W01_NF98"),       EFPSLoadoutSlot::Large1,  TEXT("ASSAULT RIFLE"),   TEXT("Fast and easy to control. Good at everything, best at nothing.") },
		{ TEXT("W02_VK74"),       EFPSLoadoutSlot::Large1,  TEXT("ASSAULT RIFLE"),   TEXT("Hits harder than the NF-98, but kicks more and carries less spare ammo.") },
		{ TEXT("W03_Falcon50"),   EFPSLoadoutSlot::Large1,  TEXT("MARKSMAN RIFLE"),  TEXT("One shot per pull. For guards who think they are out of range.") },
		{ TEXT("W04_Breacher12"), EFPSLoadoutSlot::Large1,  TEXT("SHOTGUN"),         TEXT("Ends a fight in a corridor with one pull. Eight shells, slow to reload.") },
		{ TEXT("W05_Apex9"),      EFPSLoadoutSlot::Sidearm, TEXT("PISTOL"),          TEXT("Seventeen rounds and hardly any kick. Forgiving when you miss.") },
		{ TEXT("W06_Spectre45"),  EFPSLoadoutSlot::Sidearm, TEXT("HEAVY PISTOL"),    TEXT("Two or three good hits are enough. Eight rounds, so make them count.") },
		{ TEXT("W07_Kestrel357"), EFPSLoadoutSlot::Sidearm, TEXT("REVOLVER"),        TEXT("Hits like a rifle. Six rounds and a long reload.") },
		{ TEXT("W10_Machete"),    EFPSLoadoutSlot::Blade,   TEXT("LONG BLADE"),      TEXT("Long reach and a heavy swing. Two hits from the front."), { 110.0f, 220.0f, 0.85f } },
		{ TEXT("W11_Stiletto"),   EFPSLoadoutSlot::Blade,   TEXT("COMBAT KNIFE"),    TEXT("Short, but very fast. Made for walking up behind someone."), { 75.0f, 195.0f, 0.55f } },
		{ TEXT("W08_GrenadeM67"), EFPSLoadoutSlot::Frag,    TEXT("FOUR-SECOND FUSE"),    TEXT("Hold to cook it, release to throw. Four seconds from pin to bang.") },
		{ TEXT("W09_Stun9"),      EFPSLoadoutSlot::Flash,   TEXT("BLINDS AND DEAFENS"), TEXT("Blinds everyone who looks at it, you too. Throw, look away, go in.") },
	};
	return All;
}

const FFPSLoadoutItem* FFPSLoadout::Find(FName Id)
{
	return GetAllItems().FindByPredicate([Id](const FFPSLoadoutItem& Item) { return Item.Id == Id; });
}

bool FFPSLoadout::Fits(EFPSLoadoutSlot Slot, FName Id)
{
	const FFPSLoadoutItem* Item = Find(Id);
	return Item && Item->Slot == (Slot == EFPSLoadoutSlot::Large2 ? EFPSLoadoutSlot::Large1 : Slot);
}

UFPSWeaponDataAsset* FFPSLoadout::LoadData(FName Id)
{
	const FString Name = TEXT("DA_") + Id.ToString();
	return Id.IsNone() ? nullptr : LoadObject<UFPSWeaponDataAsset>(nullptr, *FString::Printf(TEXT("/Game/Weapons/Data/%s.%s"), *Name, *Name));
}

FName FFPSLoadout::Get(EFPSLoadoutSlot Slot) const
{
	return Items.IsValidIndex((int32)Slot) ? Items[(int32)Slot] : NAME_None;
}

void FFPSLoadout::Put(EFPSLoadoutSlot Slot, FName Id)
{
	Clean();
	if (!Id.IsNone() && !Fits(Slot, Id))
	{
		return;
	}
	if (!Id.IsNone() && (Slot == EFPSLoadoutSlot::Large1 || Slot == EFPSLoadoutSlot::Large2))
	{
		const int32 Other = (int32)(Slot == EFPSLoadoutSlot::Large1 ? EFPSLoadoutSlot::Large2 : EFPSLoadoutSlot::Large1);
		if (Items[Other] == Id)
		{
			Items[Other] = Items[(int32)Slot];
		}
	}
	Items[(int32)Slot] = Id;
	Clean();
}

void FFPSLoadout::Clean()
{
	Items.SetNum(NumSlots);
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		if (!Fits((EFPSLoadoutSlot)Index, Items[Index]))
		{
			Items[Index] = NAME_None;
		}
	}
	FName& First = Items[(int32)EFPSLoadoutSlot::Large1];
	FName& Second = Items[(int32)EFPSLoadoutSlot::Large2];
	if (First == Second)
	{
		Second = NAME_None;
	}
	if (First.IsNone() && Second.IsNone() && Get(EFPSLoadoutSlot::Sidearm).IsNone())
	{
		Items[(int32)EFPSLoadoutSlot::Sidearm] = TEXT("W06_Spectre45");
	}
}
