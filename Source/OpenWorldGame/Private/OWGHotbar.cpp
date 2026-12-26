#include "OWGHotbar.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"

void FOWGHotbar::Load(const TArray<FName>& NewItems, const TArray<FName>& NewOffered)
{
	Items = NewItems;
	Items.SetNum(SlotCount);
	Offered = NewOffered;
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
}

bool FOWGHotbar::OfferNew(const UOWGInventoryComponent& Inventory)
{
	if (Items.IsEmpty())
	{
		return false;
	}
	bool bChanged = false;
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	for (const TArray<FOWGItemStack>* Source : { &Inventory.GetEquipment(), &Inventory.GetStacks() })
	{
		for (const FOWGItemStack& Stack : *Source)
		{
			if (Stack.Count <= 0 || Offered.Contains(Stack.Item) || Offered.Num() >= MaxOffered)
			{
				continue;
			}
			const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
			if (!Row || (Row->Slot != EOWGEquipSlot::MainHand && Row->Slot != EOWGEquipSlot::OffHand))
			{
				continue;
			}
			Offered.Add(Stack.Item);
			const int32 Free = Items.IndexOfByKey(FName());
			if (Free != INDEX_NONE && !Items.Contains(Stack.Item))
			{
				Items[Free] = Stack.Item;
			}
			bChanged = true;
		}
	}
	return bChanged;
}
