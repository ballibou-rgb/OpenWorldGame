#include "SOWGHotbar.h"

#include "GameFramework/Pawn.h"
#include "OWGArt.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGHotbar.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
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
	constexpr float Size = 56.f;
	return SNew(SBox).WidthOverride(Size).HeightOverride(Size)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetSlotStyle())
			.ButtonColorAndOpacity(this, &SOWGHotbar::GetFrameColor, Slot)
			.ToolTipText(this, &SOWGHotbar::GetTip, Slot)
			.OnClicked_Lambda([this, Slot]
			{
				if (OnSlot)
				{
					OnSlot(Slot);
				}
				return FReply::Handled();
			})
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Image_Lambda([this, Slot] { return GetIcon(Slot); })
					.ColorAndOpacity_Lambda([this, Slot] { return FSlateColor(FLinearColor(1.f, 1.f, 1.f, IsMissing(Slot) ? 0.3f : 1.f)); })
				]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top)
				[
					MakeText(FString::Printf(TEXT("%d"), Slot + 1), 11)
				]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom)
				[
					MakeLiveText([this, Slot] { return GetText(Slot); }, 10)
				]
			]
		];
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

FSlateColor SOWGHotbar::GetFrameColor(int32 Slot) const
{
	const bool bSelected = Player.IsValid() && !GetItem(Slot).IsNone() && Player->SelectedItem == GetItem(Slot);
	return IsWorn(Slot) || (bSelected && !IsMissing(Slot)) ? FLinearColor(1.f, 0.85f, 0.4f) : FLinearColor(0.7f, 0.7f, 0.7f);
}

const FSlateBrush* SOWGHotbar::GetIcon(int32 Slot) const
{
	const FName Item = GetItem(Slot);
	// Ein leerer Pinsel statt keiner: Sonst zeichnet Slate ein weisses Feld.
	const FSlateBrush* Icon = Item.IsNone() ? nullptr : OWGArt::FindIcon(TEXT("Items"), Item, GetEpoch(Player));
	return Icon ? Icon : FCoreStyle::Get().GetBrush("NoBrush");
}
