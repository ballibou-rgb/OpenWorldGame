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

int32 UOWGInventoryComponent::GetToolPower(EOWGToolType ToolType) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	int32 Power = 0;
	for (const FOWGItemStack& Stack : Stacks)
	{
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
		if (Row && Row->ToolType == ToolType)
		{
			Power = FMath::Max(Power, Row->ToolPower);
		}
	}
	return Power;
}
