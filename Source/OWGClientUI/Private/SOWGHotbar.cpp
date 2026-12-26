#include "SOWGHotbar.h"

#include "GameFramework/Pawn.h"
#include "OWGArt.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGHotbar.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "SOWGItemSlot.h"
#include "Widgets/SOverlay.h"

using namespace OWGSlate;

void SOWGHotbar::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnSlot = InArgs._OnSlot;

	const TSharedRef<SVerticalBox> Column = SNew(SVerticalBox);
	const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
	for (int32 Slot = 0; Slot < FOWGHotbar::SlotCount; ++Slot)
	{
		if (InArgs._Vertical)
		{
			AddRow(Column, MakeSlot(Slot), 1.f);
		}
		else
		{
			Line->AddSlot().AutoWidth().Padding(2.f)[MakeSlot(Slot)];
		}
	}
	if (!InArgs._Vertical)
	{
		AddRow(Column, Line, 0.f);
	}
	ChildSlot[Column];
}

TSharedRef<SWidget> SOWGHotbar::MakeSlot(int32 Slot)
{
	return SNew(SOWGItemSlot)
		.Size(56.f)
		.Icon(TFunction<const FSlateBrush*()>([this, Slot] { return GetIcon(Slot); }))
		.IconColor(TFunction<FLinearColor()>([this, Slot] { return FLinearColor(1.f, 1.f, 1.f, IsMissing(Slot) ? 0.3f : 1.f); }))
		.FrameColor(TFunction<FLinearColor()>([this, Slot] { return GetFrameColor(Slot); }))
		.Tip(TFunction<FText()>([this, Slot] { return GetTip(Slot); }))
		.OnPressed(TFunction<void(bool)>([this, Slot](bool bRight)
		{
			if (bRight && Player.IsValid())
			{
				Player->AssignHotbar(Slot, FName());
			}
			else if (OnSlot)
			{
				OnSlot(Slot);
			}
		}))
		.OnDragged(TFunction<TSharedPtr<FOWGItemDrag>()>([this, Slot] { return Drag(Slot); }))
		.OnDropped(TFunction<bool(const FOWGItemDrag&)>([this, Slot](const FOWGItemDrag& Dropped)
		{
			if (Player.IsValid())
			{
				Player->AssignHotbar(Slot, Dropped.Item);
			}
			return true;
		}))
		.Overlay(TSharedPtr<SWidget>(SNew(SOverlay)
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
			[
				MakeText(FString::Printf(TEXT("%d"), Slot + 1), 11)
			]
			+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
			[
				MakeLiveText([this, Slot] { return GetText(Slot); }, 10)
			]));
}

TSharedPtr<FOWGItemDrag> SOWGHotbar::Drag(int32 Slot) const
{
	if (GetItem(Slot).IsNone())
	{
		return nullptr;
	}
	const TSharedRef<FOWGItemDrag> Operation = MakeShared<FOWGItemDrag>();
	Operation->Item = GetItem(Slot);
	Operation->HotbarSlot = Slot;
	Operation->Icon = GetIcon(Slot);
	// Neben die Leiste gezogen heisst: weg damit. Der Gegenstand selbst bleibt im Inventar.
	const TWeakObjectPtr<AOWGPlayerController> Owner = Player;
	Operation->OnLost = [Owner, Slot]
	{
		if (Owner.IsValid())
		{
			Owner->AssignHotbar(Slot, FName());
		}
	};
	Operation->Start();
	return Operation;
}

const UOWGInventoryComponent* SOWGHotbar::GetInventory() const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UOWGInventoryComponent>() : nullptr;
}

FName SOWGHotbar::GetItem(int32 Slot) const
{
	return Player.IsValid() ? Player->Hotbar.Get(Slot) : FName();
}

const FOWGItemRow* SOWGHotbar::GetRow(int32 Slot) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGItemRow>(Data.Items, GetItem(Slot));
}

bool SOWGHotbar::IsWorn(int32 Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	const FOWGItemRow* Row = GetRow(Slot);
	return Inventory && Row && Row->Slot != EOWGEquipSlot::None && Inventory->IsWearing(GetItem(Slot));
}

bool SOWGHotbar::IsMissing(int32 Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	return !Inventory || (!IsWorn(Slot) && Inventory->CountItem(GetItem(Slot)) <= 0);
}

FText SOWGHotbar::GetText(int32 Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	const FOWGItemRow* Row = GetRow(Slot);
	if (!Inventory || !Row)
	{
		return FText::GetEmpty();
	}
	if (Row->Slot == EOWGEquipSlot::None)
	{
		return FText::FromString(FString::Printf(TEXT("%d"), Inventory->CountItem(GetItem(Slot))));
	}
	// Bei Waffen und Werkzeug zaehlt der Zustand, aber erst, wenn etwas fehlt.
	const FOWGItemStack* Stack = Inventory->FindStack(GetItem(Slot));
	return Stack && Stack->Wear > 0 && Row->Durability > 0
		? FText::FromString(FString::Printf(TEXT("%d %%"), FMath::Max(0, 100 - Stack->Wear * 100 / Row->Durability))) : FText::GetEmpty();
}

FText SOWGHotbar::GetTip(int32 Slot) const
{
	const FOWGItemRow* Row = GetRow(Slot);
	return FText::FromString(Row ? Row->DisplayName : FString(TEXT("Frei")));
}

FLinearColor SOWGHotbar::GetFrameColor(int32 Slot) const
{
	const bool bSelected = Player.IsValid() && !GetItem(Slot).IsNone() && Player->SelectedItem == GetItem(Slot);
	return IsWorn(Slot) || (bSelected && !IsMissing(Slot)) ? FLinearColor(1.f, 0.85f, 0.4f) : FLinearColor(0.7f, 0.7f, 0.7f);
}

const FSlateBrush* SOWGHotbar::GetIcon(int32 Slot) const
{
	const FName Item = GetItem(Slot);
	return Item.IsNone() ? nullptr : OWGArt::FindIcon(TEXT("Items"), Item, GetEpoch(Player));
}
