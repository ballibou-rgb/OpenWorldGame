#include "OWGInventoryComponent.h"

#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"

namespace
{
	/** Wanted ist ein Gegenstand oder eine Gattung wie RawMeat. */
	bool Matches(FName Item, FName Wanted)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGItemRow* Row = Item == Wanted ? nullptr : Data.Find<FOWGItemRow>(Data.Items, Item);
		return Item == Wanted || (Row && Row->Group == Wanted);
	}
}

UOWGInventoryComponent::UOWGInventoryComponent()
{
	SetIsReplicatedByDefault(true);
}

void UOWGInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UOWGInventoryComponent, Stacks, COND_OwnerOnly);
}

void UOWGInventoryComponent::SetStacks(const TArray<FOWGItemStack>& NewStacks)
{
	Stacks = NewStacks;
}

bool UOWGInventoryComponent::AddItem(FName Item, int32 Count)
{
	return AddToStacks(Stacks, Item, Count, /*SpoilIn*/ -1);
}

bool UOWGInventoryComponent::AddToStacks(TArray<FOWGItemStack>& Target, FName Item, int32 Count, int32 SpoilIn)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
	if (!Row || Count <= 0)
	{
		return false;
	}
	if (SpoilIn < 0)
	{
		SpoilIn = FMath::RoundToInt32(Row->SpoilMinutes * 60 * OWGSettings::Get(TEXT("SpoilTimeFactor")));
	}

	// Auf einer Kopie arbeiten, damit bei Platzmangel nichts halb hinzugefuegt wird.
	TArray<FOWGItemStack> Result = Target;
	for (FOWGItemStack& Stack : Result)
	{
		if (Stack.Item == Item && Stack.Count < Row->MaxStack)
		{
			const int32 Added = FMath::Min(Count, Row->MaxStack - Stack.Count);
			if (Added > 0)
			{
				// Frisches und Altes gemischt: Haltbarkeit im Verhaeltnis der Mengen
				Stack.SpoilIn = int32((int64(Stack.SpoilIn) * Stack.Count + int64(SpoilIn) * Added) / (Stack.Count + Added));
				Stack.Count += Added;
				Count -= Added;
			}
		}
	}
	while (Count > 0)
	{
		if (Result.Num() >= MaxSlots)
		{
			return false;
		}
		FOWGItemStack& Stack = Result.AddDefaulted_GetRef();
		Stack.Item = Item;
		Stack.Count = FMath::Min(Count, Row->MaxStack);
		Stack.SpoilIn = SpoilIn;
		Count -= Stack.Count;
	}

	Target = MoveTemp(Result);
	return true;
}

bool UOWGInventoryComponent::Move(TArray<FOWGItemStack>& From, TArray<FOWGItemStack>& To, FName Item, int32 Count)
{
	TArray<FOWGItemStack> NewFrom = From;
	TArray<FOWGItemStack> NewTo = To;
	for (int32 Index = NewFrom.Num() - 1; Index >= 0 && Count > 0; --Index)
	{
		if (NewFrom[Index].Item != Item)
		{
			continue;
		}
		const int32 Moved = FMath::Min(Count, NewFrom[Index].Count);
		if (!AddToStacks(NewTo, Item, Moved, NewFrom[Index].SpoilIn))
		{
			return false;
		}
		Count -= Moved;
		NewFrom[Index].Count -= Moved;
		if (NewFrom[Index].Count == 0)
		{
			NewFrom.RemoveAt(Index);
		}
	}
	if (Count > 0)
	{
		return false;
	}
	From = MoveTemp(NewFrom);
	To = MoveTemp(NewTo);
	return true;
}

bool UOWGInventoryComponent::Spoil(TArray<FOWGItemStack>& Target, int32 Seconds)
{
	bool bSpoiled = false;
	for (FOWGItemStack& Stack : Target)
	{
		if (Stack.SpoilIn <= 0)
		{
			continue;
		}
		Stack.SpoilIn -= Seconds;
		if (Stack.SpoilIn <= 0)
		{
			Stack.Item = TEXT("Compost");
			Stack.SpoilIn = 0;
			bSpoiled = true;
		}
	}
	return bSpoiled;
}

int32 UOWGInventoryComponent::CountItem(FName Item) const
{
	int32 Total = 0;
	for (const FOWGItemStack& Stack : Stacks)
	{
		Total += Matches(Stack.Item, Item) ? Stack.Count : 0;
	}
	return Total;
}

bool UOWGInventoryComponent::HasItems(const TMap<FName, int32>& Items) const
{
	for (const TPair<FName, int32>& Pair : Items)
	{
		if (CountItem(Pair.Key) < Pair.Value)
		{
			return false;
		}
	}
	return true;
}

bool UOWGInventoryComponent::RemoveItems(const TMap<FName, int32>& Items)
{
	if (!HasItems(Items))
	{
		return false;
	}
	for (const TPair<FName, int32>& Pair : Items)
	{
		int32 Remaining = Pair.Value;
		for (int32 Index = Stacks.Num() - 1; Index >= 0 && Remaining > 0; --Index)
		{
			if (Matches(Stacks[Index].Item, Pair.Key))
			{
				const int32 Taken = FMath::Min(Remaining, Stacks[Index].Count);
				Stacks[Index].Count -= Taken;
				Remaining -= Taken;
				if (Stacks[Index].Count == 0)
				{
					Stacks.RemoveAt(Index);
				}
			}
		}
	}
	return true;
}

bool UOWGInventoryComponent::Exchange(const TMap<FName, int32>& Remove, FName AddedItem, int32 AddedCount)
{
	const TArray<FOWGItemStack> Backup = Stacks;
	if (RemoveItems(Remove) && AddItem(AddedItem, AddedCount))
	{
		return true;
	}
	Stacks = Backup;
	return false;
}

int32 UOWGInventoryComponent::GetBest(TFunctionRef<int32(const FOWGItemRow&)> GetValue) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	int32 Best = 0;
	for (const FOWGItemStack& Stack : Stacks)
	{
		if (const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item))
		{
			Best = FMath::Max(Best, GetValue(*Row));
		}
	}
	return Best;
}

int32 UOWGInventoryComponent::GetToolPower(EOWGToolType ToolType) const
{
	return GetBest([ToolType](const FOWGItemRow& Row) { return Row.ToolType == ToolType ? Row.ToolPower : 0; });
}
