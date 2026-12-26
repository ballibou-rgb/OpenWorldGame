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

	const FOWGItemRow* FindItemRow(FName Item)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		return Data.Find<FOWGItemRow>(Data.Items, Item);
	}
}

UOWGInventoryComponent::UOWGInventoryComponent()
{
	SetIsReplicatedByDefault(true);
	Equipment.SetNum(int32(EOWGEquipSlot::Count));
}

void UOWGInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UOWGInventoryComponent, Stacks, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOWGInventoryComponent, CarryLimit, COND_OwnerOnly);
	DOREPLIFETIME(UOWGInventoryComponent, Equipment);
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
		if (!NewFrom[Index].Note.IsNone())
		{
			NewTo[NewTo.Num() - 1].Note = NewFrom[Index].Note; // Rollen stapeln nicht, siehe unten.
		}
		if (NewFrom[Index].Wear != 0)
		{
			NewTo[NewTo.Num() - 1].Wear = NewFrom[Index].Wear; // Abnutzbares stapelt nie, liegt also im neuen letzten Platz.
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

void UOWGInventoryComponent::MoveSlot(int32 From, int32 To)
{
	if (!Stacks.IsValidIndex(From) || From == To || To < 0 || To >= MaxSlots)
	{
		return;
	}
	const FOWGItemStack Moved = Stacks[From];
	if (!Stacks.IsValidIndex(To))
	{
		Stacks.RemoveAt(From);
		Stacks.Add(Moved);
		return;
	}

	FOWGItemStack& Target = Stacks[To];
	const FOWGItemRow* Row = FindItemRow(Moved.Item);
	const int32 Free = Row && Target.Item == Moved.Item ? Row->MaxStack - Target.Count : 0;
	if (Free > 0)
	{
		const int32 Added = FMath::Min(Free, Moved.Count);
		Target.SpoilIn = int32((int64(Target.SpoilIn) * Target.Count + int64(Moved.SpoilIn) * Added) / (Target.Count + Added));
		Target.Count += Added;
		Stacks[From].Count -= Added;
		if (Stacks[From].Count == 0)
		{
			Stacks.RemoveAt(From);
		}
		return;
	}
	Stacks[From] = Target;
	Stacks[To] = Moved;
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
		while (Remaining > 0)
		{
			// Von hinten, bei Werkzeug zuerst das abgenutzteste. So schmilzt niemand sein gutes ein.
			int32 Best = INDEX_NONE;
			for (int32 Index = Stacks.Num() - 1; Index >= 0; --Index)
			{
				if (Matches(Stacks[Index].Item, Pair.Key) && (Best == INDEX_NONE || Stacks[Index].Wear > Stacks[Best].Wear))
				{
					Best = Index;
				}
			}
			const int32 Taken = FMath::Min(Remaining, Stacks[Best].Count);
			Stacks[Best].Count -= Taken;
			Remaining -= Taken;
			if (Stacks[Best].Count == 0)
			{
				Stacks.RemoveAt(Best);
			}
		}
	}
	return true;
}

bool UOWGInventoryComponent::Exchange(const TMap<FName, int32>& Remove, FName AddedItem, int32 AddedCount)
{
	return Pay(Remove, 0, 0, AddedItem, AddedCount);
}

bool UOWGInventoryComponent::Pay(const TMap<FName, int32>& Remove, int32 Heat, int32 Fuel, FName AddedItem, int32 AddedCount)
{
	const TArray<FOWGItemStack> Backup = Stacks;
	bool bPaid = RemoveItems(Remove);
	// Der schwaechste Brennstoff, der reicht, zuerst: Gute Kohle ist fuer den Hochofen da.
	while (bPaid && Fuel > 0)
	{
		int32 Best = INDEX_NONE;
		int32 BestHeat = 0;
		for (int32 Index = 0; Index < Stacks.Num(); ++Index)
		{
			const FOWGItemRow* Row = FindItemRow(Stacks[Index].Item);
			if (Row && Row->Heat > 0 && Row->Heat >= Heat && (Best == INDEX_NONE || Row->Heat < BestHeat))
			{
				Best = Index;
				BestHeat = Row->Heat;
			}
		}
		bPaid = Best != INDEX_NONE;
		if (bPaid)
		{
			--Fuel;
			if (--Stacks[Best].Count <= 0)
			{
				Stacks.RemoveAt(Best);
			}
		}
	}
	if (bPaid && (AddedItem.IsNone() || AddItem(AddedItem, AddedCount)))
	{
		return true;
	}
	Stacks = Backup;
	return false;
}

int32 UOWGInventoryComponent::CountFuel(int32 Heat) const
{
	int32 Total = 0;
	for (const FOWGItemStack& Stack : Stacks)
	{
		const FOWGItemRow* Row = FindItemRow(Stack.Item);
		Total += Row && Row->Heat > 0 && Row->Heat >= Heat ? Stack.Count : 0;
	}
	return Total;
}

int32 UOWGInventoryComponent::GetToolTier(EOWGToolType ToolType) const
{
	int32 Best = 0;
	for (const TArray<FOWGItemStack>* Source : { &Stacks, &Equipment })
	{
		for (const FOWGItemStack& Stack : *Source)
		{
			const FOWGItemRow* Row = Stack.Count > 0 && !IsBroken(Stack) ? FindItemRow(Stack.Item) : nullptr;
			Best = Row && Row->ToolType == ToolType ? FMath::Max(Best, Row->Tier) : Best;
		}
	}
	return Best;
}

bool UOWGInventoryComponent::WearTool(EOWGToolType ToolType, int32 Amount)
{
	FOWGItemStack* Best = nullptr;
	int32 BestTier = -1;
	for (TArray<FOWGItemStack>* Source : { &Equipment, &Stacks })
	{
		for (FOWGItemStack& Stack : *Source)
		{
			const FOWGItemRow* Row = Stack.Count > 0 && !IsBroken(Stack) ? FindItemRow(Stack.Item) : nullptr;
			if (Row && Row->ToolType == ToolType && Row->Tier > BestTier)
			{
				Best = &Stack;
				BestTier = Row->Tier;
			}
		}
	}
	if (!Best || FindItemRow(Best->Item)->Durability <= 0)
	{
		return false;
	}
	Best->Wear += Amount;
	return IsBroken(*Best);
}

void UOWGInventoryComponent::ImproveLast(FName Item, float Share)
{
	const FOWGItemRow* Row = FindItemRow(Item);
	if (Row && Row->Durability > 0 && !Stacks.IsEmpty() && Stacks.Last().Item == Item && Stacks.Last().Wear == 0)
	{
		Stacks.Last().Wear = -FMath::RoundToInt32(Row->Durability * Share); // Unter 0 heisst: haelt laenger als ueblich
	}
}

int32 UOWGInventoryComponent::GetFreeVessels() const
{
	int32 Free = 0;
	for (const FOWGItemStack& Stack : Stacks)
	{
		const FOWGItemRow* Row = FindItemRow(Stack.Item);
		Free += Row ? Row->Holds * Stack.Count : 0;
	}
	return FMath::Max(0, Free - CountItem(TEXT("FreshWater")) - CountItem(TEXT("SaltWater")));
}

bool UOWGInventoryComponent::IsBlunt(EOWGEquipSlot Slot) const
{
	const FOWGItemRow* Row = GetWorn(Slot);
	return Row && Row->Durability > 0
		&& float(Row->Durability - Equipment[int32(Slot)].Wear) < Row->Durability * OWGSettings::Get(TEXT("BluntBelow")) / 100.f;
}

int32 UOWGInventoryComponent::GetToolPower(EOWGToolType ToolType) const
{
	int32 Best = 0;
	auto Consider = [&](const TArray<FOWGItemStack>& Source)
	{
		for (const FOWGItemStack& Stack : Source)
		{
			const FOWGItemRow* Row = Stack.Count > 0 && !IsBroken(Stack) ? FindItemRow(Stack.Item) : nullptr;
			if (Row && Row->ToolType == ToolType)
			{
				Best = FMath::Max(Best, Row->ToolPower);
			}
		}
	};
	Consider(Stacks);
	Consider(Equipment);
	return Best;
}

// ---------------------------------------------------------------- Ausruestung

void UOWGInventoryComponent::SetEquipment(const TArray<FOWGItemStack>& NewEquipment)
{
	Equipment = NewEquipment;
	Equipment.SetNum(int32(EOWGEquipSlot::Count));
}

int32 UOWGInventoryComponent::SumEquipped(TFunctionRef<int32(const FOWGItemRow&)> GetValue) const
{
	int32 Sum = 0;
	for (const FOWGItemStack& Stack : Equipment)
	{
		const FOWGItemRow* Row = Stack.Count > 0 && !IsBroken(Stack) ? FindItemRow(Stack.Item) : nullptr;
		Sum += Row ? GetValue(*Row) : 0;
	}
	return Sum;
}

int32 UOWGInventoryComponent::GetAttackDamage() const
{
	const FOWGItemRow* Row = GetWorn(EOWGEquipSlot::MainHand);
	return FMath::Max(Row ? Row->Damage : 0, FMath::RoundToInt32(OWGSettings::Get(TEXT("FistDamage"))));
}

const FOWGItemRow* UOWGInventoryComponent::GetWorn(EOWGEquipSlot Slot) const
{
	const FOWGItemStack& Stack = Equipment[int32(Slot)];
	return Stack.Count > 0 && !IsBroken(Stack) ? FindItemRow(Stack.Item) : nullptr;
}

bool UOWGInventoryComponent::IsBroken(const FOWGItemStack& Stack)
{
	const FOWGItemRow* Row = FindItemRow(Stack.Item);
	return Row && Row->Durability > 0 && Stack.Wear >= Row->Durability;
}

bool UOWGInventoryComponent::WearDown(EOWGEquipSlot Slot, int32 Amount)
{
	FOWGItemStack& Stack = Equipment[int32(Slot)];
	const FOWGItemRow* Row = GetWorn(Slot);
	if (!Row || Row->Durability <= 0)
	{
		return false;
	}
	Stack.Wear = FMath::Min(Stack.Wear + Amount, Row->Durability);
	return IsBroken(Stack);
}

TArray<FName> UOWGInventoryComponent::RepairAll(bool bAnvil, int32& OutRepaired)
{
	TArray<FName> Missing;
	OutRepaired = 0;
	auto Repair = [&](FName Item, int32& Wear)
	{
		const FOWGItemRow* Row = FindItemRow(Item);
		// Kaum Abgenutztes lohnt kein Material.
		if (!Row || Row->Durability <= 0 || float(Wear) < Row->Durability * OWGSettings::Get(TEXT("RepairAbove")) / 100.f)
		{
			return;
		}
		constexpr int32 MetalTier = 3;
		if (Row->Tier >= MetalTier && !bAnvil)
		{
			Missing.AddUnique(TEXT("Anvil"));
		}
		else if (!Row->RepairItem.IsNone() && !RemoveItems({ { Row->RepairItem, 1 } }))
		{
			Missing.AddUnique(Row->RepairItem);
		}
		else
		{
			Wear = 0;
			++OutRepaired;
		}
	};
	for (FOWGItemStack& Stack : Equipment)
	{
		if (Stack.Count > 0)
		{
			Repair(Stack.Item, Stack.Wear);
		}
	}
	// Das Bezahlen veraendert die Liste. Abnutzbares ist nie Material, deshalb genuegt es, jedes Teil danach wiederzufinden.
	for (int32 Index = Stacks.Num() - 1; Index >= 0; --Index)
	{
		if (Stacks.IsValidIndex(Index))
		{
			int32 Wear = Stacks[Index].Wear;
			const FName Item = Stacks[Index].Item;
			const int32 Before = Wear;
			Repair(Item, Wear);
			if (Wear != Before)
			{
				if (FOWGItemStack* Same = Stacks.FindByPredicate([&](const FOWGItemStack& Stack) { return Stack.Item == Item && Stack.Wear == Before; }))
				{
					Same->Wear = Wear;
				}
			}
		}
	}
	return Missing;
}

FName UOWGInventoryComponent::TakeAmmo(FName Ammo)
{
	for (int32 Index = 0; Index < Stacks.Num(); ++Index)
	{
		if (Matches(Stacks[Index].Item, Ammo))
		{
			const FName Taken = Stacks[Index].Item;
			if (--Stacks[Index].Count <= 0)
			{
				Stacks.RemoveAt(Index);
			}
			return Taken;
		}
	}
	return FName();
}

FOWGItemStack UOWGInventoryComponent::TakeMainHand()
{
	FOWGItemStack& Hand = Equipment[int32(EOWGEquipSlot::MainHand)];
	const FOWGItemStack Taken = Hand;
	Hand = FOWGItemStack();
	return Taken;
}

bool UOWGInventoryComponent::IsWearing(FName Item) const
{
	return Equipment.ContainsByPredicate([&](const FOWGItemStack& Stack) { return Stack.Count > 0 && Stack.Item == Item; });
}

const FOWGItemStack* UOWGInventoryComponent::FindStack(FName Item) const
{
	auto Matches = [&](const FOWGItemStack& Stack) { return Stack.Count > 0 && Stack.Item == Item; };
	const FOWGItemStack* Worn = Equipment.FindByPredicate(Matches);
	return Worn ? Worn : Stacks.FindByPredicate(Matches);
}

bool UOWGInventoryComponent::Equip(FName Item)
{
	const FOWGItemRow* Row = FindItemRow(Item);
	int32 Index = Stacks.IndexOfByPredicate([&](const FOWGItemStack& Stack) { return Stack.Item == Item && !IsBroken(Stack); });
	if (Index == INDEX_NONE)
	{
		Index = Stacks.IndexOfByPredicate([&](const FOWGItemStack& Stack) { return Stack.Item == Item; });
	}
	if (!Row || Row->Slot == EOWGEquipSlot::None || Index == INDEX_NONE)
	{
		return false;
	}

	// Anlegbares ist nie stapelbar, der Platz im Inventar wird also genau fuer das alte Teil frei.
	FOWGItemStack& Worn = Equipment[int32(Row->Slot)];
	const FOWGItemStack Old = Worn;
	Worn = Stacks[Index];
	if (Old.Count > 0)
	{
		Stacks[Index] = Old;
	}
	else
	{
		Stacks.RemoveAt(Index);
	}
	return true;
}

bool UOWGInventoryComponent::Unequip(EOWGEquipSlot Slot)
{
	if (Slot == EOWGEquipSlot::None || uint8(Slot) >= uint8(EOWGEquipSlot::Count) || Stacks.Num() >= MaxSlots)
	{
		return false;
	}
	FOWGItemStack& Worn = Equipment[int32(Slot)];
	if (Worn.Count <= 0)
	{
		return false;
	}
	Stacks.Add(Worn);
	Worn = FOWGItemStack();
	return true;
}

int32 UOWGInventoryComponent::TakeInHand(TFunctionRef<int32(const FOWGItemRow&)> GetValue)
{
	const FOWGItemRow* HandRow = GetWorn(EOWGEquipSlot::MainHand);
	int32 Best = HandRow ? GetValue(*HandRow) : 0;
	FName BestItem;
	for (const FOWGItemStack& Stack : Stacks)
	{
		const FOWGItemRow* Row = FindItemRow(Stack.Item);
		if (Row && !IsBroken(Stack) && Row->Slot == EOWGEquipSlot::MainHand && GetValue(*Row) > Best)
		{
			Best = GetValue(*Row);
			BestItem = Stack.Item;
		}
	}
	if (!BestItem.IsNone())
	{
		Equip(BestItem);
	}
	return Best;
}

TArray<FOWGItemStack> UOWGInventoryComponent::TakeEverything()
{
	TArray<FOWGItemStack> Everything = MoveTemp(Stacks);
	Stacks.Reset();
	for (FOWGItemStack& Worn : Equipment)
	{
		if (Worn.Count > 0)
		{
			Everything.Add(Worn);
			Worn = FOWGItemStack();
		}
	}
	return Everything;
}

// ---------------------------------------------------------------- Gewicht

float UOWGInventoryComponent::GetWeight() const
{
	float Weight = 0.f;
	auto AddAll = [&](const TArray<FOWGItemStack>& Source)
	{
		for (const FOWGItemStack& Stack : Source)
		{
			const FOWGItemRow* Row = Stack.Count > 0 ? FindItemRow(Stack.Item) : nullptr;
			Weight += Row ? Row->Weight * Stack.Count : 0.f;
		}
	};
	AddAll(Stacks);
	AddAll(Equipment);
	return Weight;
}

float UOWGInventoryComponent::GetSpeedFactor() const
{
	const float Load = GetWeight() / FMath::Max(1.f, CarryLimit);
	const float FreeShare = FMath::Clamp(OWGSettings::Get(TEXT("CarryFreeShare")) / 100.f, 0.f, 0.99f);
	const float FullSpeed = OWGSettings::Get(TEXT("CarryFullSpeed")) / 100.f;
	if (Load > 1.f)
	{
		return OWGSettings::Get(TEXT("CarryOverloadSpeed")) / 100.f;
	}
	// Zwischen "traegt sich leicht" und der Grenze faellt das Tempo gleichmaessig ab.
	const float Strain = FMath::Clamp((Load - FreeShare) / (1.f - FreeShare), 0.f, 1.f);
	return 1.f - (1.f - FullSpeed) * Strain;
}
