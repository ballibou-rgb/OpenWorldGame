#include "OWGHotbar.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerSettings.h"

namespace
{
	/** Aufbau eines Eintrags: Charakter|Feld 1,Feld 2,...|schon angeboten,... */
	constexpr TCHAR PartMark[] = TEXT("|");
	constexpr TCHAR ItemMark[] = TEXT(",");

	FString JoinNames(const TArray<FName>& Names)
	{
		FString Text;
		for (int32 Index = 0; Index < Names.Num(); ++Index)
		{
			Text += Index > 0 ? ItemMark : TEXT("");
			Text += Names[Index].IsNone() ? FString() : Names[Index].ToString();
		}
		return Text;
	}

	TArray<FName> SplitNames(const FString& Text)
	{
		TArray<FString> Parts;
		Text.ParseIntoArray(Parts, ItemMark, /*bCullEmpty*/ false);
		TArray<FName> Names;
		for (const FString& Part : Parts)
		{
			Names.Add(Part.IsEmpty() ? FName() : FName(*Part));
		}
		return Names;
	}
}

void FOWGHotbar::Set(int32 Slot, FName Item)
{
	if (!Items.IsValidIndex(Slot))
	{
		return;
	}
	const int32 Before = Item.IsNone() ? INDEX_NONE : Items.IndexOfByKey(Item);
	if (Before != INDEX_NONE)
	{
		Items[Before] = Items[Slot];
	}
	Items[Slot] = Item;
	Save();
}

void FOWGHotbar::Update(const FGuid& Character, const UOWGInventoryComponent& Inventory)
{
	if (!Character.IsValid())
	{
		return;
	}
	const FString NewOwner = Character.ToString();
	if (!NewOwner.Equals(Owner, ESearchCase::IgnoreCase))
	{
		Owner = NewOwner;
		Load();
	}

	bool bChanged = false;
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	auto Offer = [&](const FOWGItemStack& Stack)
	{
		if (Stack.Count <= 0 || Offered.Contains(Stack.Item))
		{
			return;
		}
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
		if (!Row || (Row->Slot != EOWGEquipSlot::MainHand && Row->Slot != EOWGEquipSlot::OffHand))
		{
			return;
		}
		Offered.Add(Stack.Item);
		const int32 Free = Items.IndexOfByKey(FName());
		if (Free != INDEX_NONE && !Items.Contains(Stack.Item))
		{
			Items[Free] = Stack.Item;
		}
		bChanged = true;
	};
	for (const FOWGItemStack& Stack : Inventory.GetEquipment())
	{
		Offer(Stack);
	}
	for (const FOWGItemStack& Stack : Inventory.GetStacks())
	{
		Offer(Stack);
	}
	if (bChanged)
	{
		Save();
	}
}

void FOWGHotbar::Load()
{
	Items.Reset();
	Offered.Reset();
	for (const FString& Entry : UOWGPlayerSettings::Get().Hotbars)
	{
		TArray<FString> Parts;
		Entry.ParseIntoArray(Parts, PartMark, /*bCullEmpty*/ false);
		if (Parts.Num() == 3 && Parts[0].Equals(Owner, ESearchCase::IgnoreCase))
		{
			Items = SplitNames(Parts[1]);
			Offered = SplitNames(Parts[2]);
			break;
		}
	}
	Items.SetNum(SlotCount);
}

void FOWGHotbar::Save() const
{
	UOWGPlayerSettings& Settings = UOWGPlayerSettings::Get();
	const FString Start = Owner + PartMark;
	Settings.Hotbars.RemoveAll([&](const FString& Entry) { return Entry.StartsWith(*Start); });
	Settings.Hotbars.Add(Start + JoinNames(Items) + PartMark + JoinNames(Offered));
	Settings.SaveConfig();
}
