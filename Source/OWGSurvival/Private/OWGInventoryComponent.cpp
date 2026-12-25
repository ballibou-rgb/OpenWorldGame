#include "OWGInventoryComponent.h"

#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"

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
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
	if (!Row || Count <= 0)
	{
		return false;
	}

	// Auf einer Kopie arbeiten, damit bei Platzmangel nichts halb hinzugefuegt wird.
	TArray<FOWGItemStack> Result = Stacks;
	for (FOWGItemStack& Stack : Result)
	{
		if (Stack.Item == Item && Stack.Count < Row->MaxStack)
		{
			const int32 Added = FMath::Min(Count, Row->MaxStack - Stack.Count);
			Stack.Count += Added;
			Count -= Added;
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
		Count -= Stack.Count;
	}

	Stacks = MoveTemp(Result);
	return true;
}

int32 UOWGInventoryComponent::CountItem(FName Item) const
{
	int32 Total = 0;
	for (const FOWGItemStack& Stack : Stacks)
	{
		Total += Stack.Item == Item ? Stack.Count : 0;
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
			if (Stacks[Index].Item == Pair.Key)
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
