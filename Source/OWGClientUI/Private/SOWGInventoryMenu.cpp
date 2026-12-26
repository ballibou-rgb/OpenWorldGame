#include "SOWGInventoryMenu.h"

#include "GameFramework/Pawn.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "SOWGHotbar.h"
#include "SOWGItemSlot.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"

using namespace OWGSlate;

namespace
{
	constexpr int32 SlotsPerRow = 8;
	constexpr float SlotSize = 84.f;
}

void SOWGInventoryMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	AddRow(Left, MakeText(TEXT("Inventar"), 20));
	AddRow(Left, MakeSlots());
	AddRow(Left, SNew(SOWGHotbar)
		.Player(Player)
		.Vertical(false)
		.OnSlot(TFunction<void(int32)>([this](int32 Field) { AssignHotbar(Field); })));
	AddRow(Left, MakeText(TEXT("Schnellleiste: Gegenstand auf ein Feld ziehen, oder anklicken und 1 bis 9 drücken. Rechtsklick oder Herausziehen macht ein Feld frei."), 11), 0.f);
	AddRow(Left, SNew(STextBlock).Text(this, &SOWGInventoryMenu::GetSummaryText).Font(GetTextFont(13)));
	AddRow(Left, MakeWrappedText([this] { return GetSelectedText(); }, 13, SlotsPerRow * (SlotSize + 4.f)));
	AddRow(Left, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInventoryMenu::UseSelected)[MakeText(TEXT("Benutzen oder anlegen"), 13)]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInventoryMenu::RepairAll)[MakeText(TEXT("Alles reparieren"), 13)]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInventoryMenu::DropSelected)[MakeText(TEXT("Fallen lassen"), 13)]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(4.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInventoryMenu::Close)[MakeText(TEXT("Schließen"), 13)]
		]);
	AddRow(Left, SNew(STextBlock).Text(InArgs._Notice).Font(GetTextFont(14)));

	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	AddRow(Middle, MakeText(TEXT("Ausrüstung"), 20));
	AddRow(Middle, MakeEquipment());

	const TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	AddRow(Right, MakeText(TEXT("Handwerk"), 20));
	AddRow(Right, SNew(SBox).WidthOverride(420.f).HeightOverride(620.f)[MakeRecipes()]);

	ChildSlot
	[
		MakeWindow(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(20.f)
			[
				Left
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(20.f)
			[
				Middle
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(20.f)
			[
				Right
			])
	];
}

TSharedRef<SWidget> SOWGInventoryMenu::MakeSlots()
{
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (int32 Row = 0; Row * SlotsPerRow < UOWGInventoryComponent::MaxSlots; ++Row)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		for (int32 Slot = Row * SlotsPerRow; Slot < FMath::Min((Row + 1) * SlotsPerRow, UOWGInventoryComponent::MaxSlots); ++Slot)
		{
			Line->AddSlot()
				.AutoWidth()
				.Padding(2.f)
				[
					SNew(SOWGItemSlot)
					.Size(SlotSize)
					.Icon(TFunction<const FSlateBrush*()>([this, Slot] { return GetSlotIcon(Slot); }))
					.FrameColor(TFunction<FLinearColor()>([this, Slot] { return GetSlotColor(Slot); }))
					.Tip(TFunction<FText()>([this, Slot] { return GetSlotTip(Slot); }))
					.OnPressed(TFunction<void(bool)>([this, Slot](bool bRight) { PressSlot(Slot, bRight); }))
					.OnDragged(TFunction<TSharedPtr<FOWGItemDrag>()>([this, Slot] { return DragSlot(Slot); }))
					.OnDropped(TFunction<bool(const FOWGItemDrag&)>([this, Slot](const FOWGItemDrag& Dropped) { return DropOnSlot(Slot, Dropped); }))
					.Overlay(TSharedPtr<SWidget>(SNew(SOverlay)
						+ SOverlay::Slot().VAlign(VAlign_Bottom)
						[
							SNew(STextBlock)
							.Text(this, &SOWGInventoryMenu::GetSlotText, Slot)
							.Font(GetTextFont(9))
							.ShadowOffset(FVector2D(1.0, 1.0))
							.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f))
							.AutoWrapText(true)
						]))
				];
		}
		AddRow(Rows, Line, 0.f);
	}
	return Rows;
}

TSharedRef<SWidget> SOWGInventoryMenu::MakeEquipment()
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (int32 Index = 1; Index < int32(EOWGEquipSlot::Count); ++Index)
	{
		const EOWGEquipSlot Slot = EOWGEquipSlot(Index);
		AddRow(List,
			SNew(SBox).WidthOverride(260.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
				[
					SNew(SOWGItemSlot)
					.Size(60.f)
					.Icon(TFunction<const FSlateBrush*()>([this, Slot] { return GetEquipmentIcon(Slot); }))
					.Tip(TFunction<FText()>([this, Slot] { return GetEquipmentText(Slot); }))
					.OnPressed(TFunction<void(bool)>([this, Slot](bool) { Unequip(Slot); }))
					.OnDragged(TFunction<TSharedPtr<FOWGItemDrag>()>([this, Slot] { return DragEquipment(Slot); }))
					.OnDropped(TFunction<bool(const FOWGItemDrag&)>([this, Slot](const FOWGItemDrag& Dropped) { return DropOnEquipment(Slot, Dropped); }))
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(this, &SOWGInventoryMenu::GetEquipmentText, Slot)
					.Font(GetTextFont(12))
					.ColorAndOpacity(OWGArt::Cream)
				]
			], 3.f);
	}
	AddRow(List, MakeText(TEXT("Hierher ziehen legt an, ein Klick legt ab"), 10));
	return List;
}

TSharedRef<SWidget> SOWGInventoryMenu::MakeRecipes()
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const bool bCanWrite = GetInventory() && GetInventory()->CountItem(TEXT("Paper")) > 0 && GetInventory()->CountItem(TEXT("Ink")) > 0;
	// Nach Geraet geordnet, so wie man sie der Reihe nach braucht: erst von Hand, dann in der Reihenfolge der Bauteile
	TArray<FName> Stations = { FName() };
	Stations.Append(Data.Buildables->GetRowNames());
	for (const FName StationId : Stations)
	{
		bool bTitled = false;
		for (const FName Id : Data.Recipes->GetRowNames())
		{
			const FOWGRecipeRow* Row = Data.Find<FOWGRecipeRow>(Data.Recipes, Id);
			if (Row->Station != StationId || !Player.IsValid() || !Player->KnowsRecipe(Id, *Row) || !Player->HasSeenAll(Row->Ingredients))
			{
				continue;
			}
			if (!bTitled)
			{
				bTitled = true;
				AddRow(List, MakeText(StationId.IsNone() ? FString(TEXT("Von Hand")) : Data.Find<FOWGBuildableRow>(Data.Buildables, StationId)->DisplayName, 15));
			}
			const float Seconds = FMath::Max(1.f, Row->Seconds * OWGSettings::Get(TEXT("WorkTimeFactor")));
			const FString Label = FString::Printf(TEXT("%d x %s%s\n%s"), Row->Count, *GetItemName(Row->Output),
				Row->Seconds > 0.f ? *FString::Printf(TEXT("   %d Sekunden"), int32(Seconds)) : TEXT(""), *DescribeCost(Row->Ingredients)) + DescribeNeeds(*Row);
			AddRow(List,
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.ButtonColorAndOpacity(this, &SOWGInventoryMenu::GetRecipeColor, Id)
				.OnClicked(this, &SOWGInventoryMenu::Craft, Id)
				[
					MakeWithIcon(TEXT("Items"), Row->Output, GetEpoch(Player), 40.f, MakeText(Label, 11))
				], 2.f);
			// Was nur das eigene Volk weiss, laesst sich am Schreibpult fuer andere festhalten.
			if (!Row->Epoch.IsNone() && bCanWrite)
			{
				AddRow(List, SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInventoryMenu::Write, Id, false)[MakeText(TEXT("Auf Rolle schreiben"), 10)]
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInventoryMenu::Write, Id, true)[MakeText(TEXT("In Buch schreiben"), 10)]
					], 1.f);
			}
		}
	}
	if (List->GetChildren()->Num() == 0)
	{
		AddRow(List, MakeText(TEXT("Sammle Material, dann erscheinen hier Rezepte."), 12));
	}
	return SNew(SScrollBox) + SScrollBox::Slot()[List];
}

// ---------------------------------------------------------------- Anzeige

const UOWGInventoryComponent* SOWGInventoryMenu::GetInventory() const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UOWGInventoryComponent>() : nullptr;
}

const FOWGItemStack* SOWGInventoryMenu::GetStack(int32 Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	return Inventory && Inventory->GetStacks().IsValidIndex(Slot) ? &Inventory->GetStacks()[Slot] : nullptr;
}

const FOWGItemStack* SOWGInventoryMenu::GetSelected() const
{
	return GetStack(Selected);
}

FText SOWGInventoryMenu::GetSlotText(int32 Slot) const
{
	const FOWGItemStack* Stack = GetStack(Slot);
	if (!Stack)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(GetSlotIcon(Slot) ? FString::Printf(TEXT("%d"), Stack->Count)
		: FString::Printf(TEXT("%s\n%d"), *GetItemName(Stack->Item), Stack->Count));
}

FText SOWGInventoryMenu::GetSlotTip(int32 Slot) const
{
	const FOWGItemStack* Stack = GetStack(Slot);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Stack ? Data.Find<FOWGItemRow>(Data.Items, Stack->Item) : nullptr;
	return Row ? FText::FromString(Row->Description.IsEmpty() ? Row->DisplayName : Row->DisplayName + TEXT("\n") + Row->Description) : FText::GetEmpty();
}

const FSlateBrush* SOWGInventoryMenu::GetSlotIcon(int32 Slot) const
{
	const FOWGItemStack* Stack = GetStack(Slot);
	return Stack ? OWGArt::FindIcon(TEXT("Items"), Stack->Item, GetEpoch(Player)) : nullptr;
}

FLinearColor SOWGInventoryMenu::GetSlotColor(int32 Slot) const
{
	if (Slot == Selected && GetStack(Slot))
	{
		return FLinearColor(1.f, 0.85f, 0.4f);
	}
	const FOWGItemStack* Stack = GetStack(Slot);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Stack ? Data.Find<FOWGItemRow>(Data.Items, Stack->Item) : nullptr;
	return Row ? FMath::Lerp(FLinearColor::White, GetCategoryColor(Row->Category), 0.6f) : FLinearColor(0.6f, 0.6f, 0.6f);
}

FText SOWGInventoryMenu::GetEquipmentText(EOWGEquipSlot Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	const int32 Index = int32(Slot);
	const bool bWorn = Inventory && Inventory->GetEquipment().IsValidIndex(Index) && Inventory->GetEquipment()[Index].Count > 0;
	return FText::FromString(FString::Printf(TEXT("%s: %s"), GetSlotName(Slot),
		bWorn ? *GetItemName(Inventory->GetEquipment()[Index].Item) : TEXT("leer")));
}

const FSlateBrush* SOWGInventoryMenu::GetEquipmentIcon(EOWGEquipSlot Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	const int32 Index = int32(Slot);
	const bool bWorn = Inventory && Inventory->GetEquipment().IsValidIndex(Index) && Inventory->GetEquipment()[Index].Count > 0;
	const FSlateBrush* Icon = bWorn ? OWGArt::FindIcon(TEXT("Items"), Inventory->GetEquipment()[Index].Item, GetEpoch(Player)) : nullptr;
	return Icon;
}

FText SOWGInventoryMenu::GetSummaryText() const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	if (!Inventory)
	{
		return FText::GetEmpty();
	}
	const int32 Armor = Inventory->SumEquipped([](const FOWGItemRow& Row) { return Row.Armor; });
	const int32 Warmth = Inventory->SumEquipped([](const FOWGItemRow& Row) { return Row.Warmth; });
	return FText::FromString(FString::Printf(TEXT("Gewicht %.0f / %.0f kg%s     Rüstung %d %%     Wärme %d Grad     Schaden %d"),
		Inventory->GetWeight(), Inventory->GetCarryLimit(), Inventory->GetWeight() > Inventory->GetCarryLimit() ? TEXT(" ÜBERLADEN") : TEXT(""),
		Armor, Warmth, Inventory->GetAttackDamage()));
}

FText SOWGInventoryMenu::GetSelectedText() const
{
	const FOWGItemStack* Stack = GetSelected();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Stack ? Data.Find<FOWGItemRow>(Data.Items, Stack->Item) : nullptr;
	if (!Row)
	{
		return FText::FromString(TEXT("Ziehen verschiebt, Rechtsklick benutzt oder legt an, Klick wählt aus."));
	}
	FString Text = FString::Printf(TEXT("%s: %.1f kg"), *Row->DisplayName, Row->Weight * Stack->Count);
	auto Add = [&](int32 Value, const TCHAR* Format)
	{
		if (Value != 0)
		{
			Text += FString::Printf(TEXT(",  %s %d"), Format, Value);
		}
	};
	Add(Row->Food, TEXT("Essen"));
	Add(Row->Water, TEXT("Wasser"));
	Add(Row->Damage, TEXT("Schaden"));
	Add(Row->Armor, TEXT("Rüstung"));
	Add(Row->Warmth, TEXT("Wärme"));
	Add(Stack->SpoilIn / 60, TEXT("haltbar in Minuten:"));
	Add(Row->Block, TEXT("Block"));
	Add(Row->Tier, TEXT("Stufe"));
	Add(Row->Heat, TEXT("Brennstoff bis Hitze-Stufe"));
	Add(Row->Heal, TEXT("Heilung"));
	Add(FMath::RoundToInt32(Row->EffectMinutes), TEXT("wirkt Minuten:"));
	if (Row->Durability > 0)
	{
		Text += FString::Printf(TEXT(",  Zustand %d %%"), FMath::Max(0, 100 - Stack->Wear * 100 / Row->Durability));
	}
	if (const FOWGRecipeRow* Written = Data.Find<FOWGRecipeRow>(Data.Recipes, Stack->Note))
	{
		Text += FString::Printf(TEXT("\nDarauf steht: %s"), *GetItemName(Written->Output));
	}
	if (!Row->Description.IsEmpty())
	{
		Text += TEXT("\n") + Row->Description;
	}
	return FText::FromString(Text);
}

FString SOWGInventoryMenu::DescribeNeeds(const FOWGRecipeRow& Row) const
{
	static const TCHAR* const Heats[] = { TEXT(""), TEXT("Holz"), TEXT("Hartholz, Torf oder Kohle"), TEXT("Holz- oder Steinkohle"), TEXT("Steinkohle") };
	FString Text;
	auto Add = [&](const FString& Need) { Text += (Text.IsEmpty() ? TEXT("\n") : TEXT("  |  ")) + Need; };
	if (Row.Fuel > 0)
	{
		Add(FString::Printf(TEXT("Brennstoff: %d x %s"), Row.Fuel, Heats[FMath::Clamp(Row.Heat, 0, 4)]));
	}
	if (Row.Tool != EOWGToolType::None)
	{
		Add(FString::Printf(TEXT("Werkzeug: %s"), GetToolTypeName(Row.Tool)));
	}
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	if (const FOWGSkillRow* Profession = Data.Find<FOWGSkillRow>(Data.Skills, Row.Profession))
	{
		Add(FString::Printf(TEXT("%s ab Stufe %d"), *Profession->DisplayName, FMath::Max(1, Row.ProfessionLevel)));
	}
	return Text;
}

FSlateColor SOWGInventoryMenu::GetRecipeColor(FName Recipe) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGRecipeRow* Row = Data.Find<FOWGRecipeRow>(Data.Recipes, Recipe);
	const bool bSkilled = Row->Profession.IsNone() || (Player.IsValid() && Player->GetProfessionLevel(Row->Profession) >= Row->ProfessionLevel);
	return Inventory && bSkilled && Inventory->HasItems(Row->Ingredients) && (Row->Fuel <= 0 || Inventory->CountFuel(Row->Heat) >= Row->Fuel)
		&& (Row->Tool == EOWGToolType::None || Inventory->GetToolTier(Row->Tool) > 0) ? AvailableColor : MissingColor;
}

// ---------------------------------------------------------------- Aktionen

void SOWGInventoryMenu::PressSlot(int32 Slot, bool bRight)
{
	const FOWGItemStack* Stack = GetStack(Slot);
	if (!Player.IsValid())
	{
		return;
	}
	if (bRight)
	{
		if (Stack)
		{
			Player->ServerUseItem(Stack->Item);
		}
		return;
	}
	Selected = Stack && Slot != Selected ? Slot : INDEX_NONE;
	if (GetSelected())
	{
		Player->SelectedItem = GetSelected()->Item;
	}
}

TSharedPtr<FOWGItemDrag> SOWGInventoryMenu::DragSlot(int32 Slot) const
{
	const FOWGItemStack* Stack = GetStack(Slot);
	if (!Stack)
	{
		return nullptr;
	}
	const TSharedRef<FOWGItemDrag> Operation = MakeShared<FOWGItemDrag>();
	Operation->Item = Stack->Item;
	Operation->InventorySlot = Slot;
	Operation->Icon = GetSlotIcon(Slot);
	Operation->Start();
	return Operation;
}

TSharedPtr<FOWGItemDrag> SOWGInventoryMenu::DragEquipment(EOWGEquipSlot Slot) const
{
	const UOWGInventoryComponent* Inventory = GetInventory();
	const int32 Index = int32(Slot);
	if (!Inventory || !Inventory->GetEquipment().IsValidIndex(Index) || Inventory->GetEquipment()[Index].Count <= 0)
	{
		return nullptr;
	}
	const TSharedRef<FOWGItemDrag> Operation = MakeShared<FOWGItemDrag>();
	Operation->Item = Inventory->GetEquipment()[Index].Item;
	Operation->EquipSlot = Slot;
	Operation->Icon = GetEquipmentIcon(Slot);
	Operation->Start();
	return Operation;
}

bool SOWGInventoryMenu::DropOnSlot(int32 Slot, const FOWGItemDrag& Dropped)
{
	if (!Player.IsValid())
	{
		return false;
	}
	if (Dropped.InventorySlot != INDEX_NONE && Dropped.InventorySlot != Slot)
	{
		Player->ServerMoveSlot(Dropped.InventorySlot, Slot);
		Selected = INDEX_NONE;
	}
	else if (Dropped.EquipSlot != EOWGEquipSlot::None)
	{
		Player->ServerUnequip(Dropped.EquipSlot);
	}
	else if (Dropped.HotbarSlot != INDEX_NONE)
	{
		Player->AssignHotbar(Dropped.HotbarSlot, FName());
	}
	return true;
}

bool SOWGInventoryMenu::DropOnEquipment(EOWGEquipSlot Slot, const FOWGItemDrag& Dropped)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Dropped.Item);
	const bool bFits = Player.IsValid() && Row && Row->Slot == Slot;
	if (bFits && Dropped.EquipSlot != Slot)
	{
		Player->ServerUseItem(Dropped.Item);
	}
	// Auch was nicht passt, ist hier gut aufgehoben: Von der Schnellleiste soll es deshalb nicht verschwinden.
	return true;
}

void SOWGInventoryMenu::AssignHotbar(int32 Field)
{
	if (Player.IsValid() && GetSelected())
	{
		Player->AssignHotbar(Field, GetSelected()->Item);
		Selected = INDEX_NONE;
	}
}

FReply SOWGInventoryMenu::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 Field = 0; Field < FOWGHotbar::SlotCount; ++Field)
	{
		if (Event.GetKey() == Digits[Field] && GetSelected())
		{
			AssignHotbar(Field);
			return FReply::Handled();
		}
	}
	return FReply::Unhandled();
}

FReply SOWGInventoryMenu::UseSelected()
{
	const FOWGItemStack* Stack = GetSelected();
	if (Stack && Player.IsValid())
	{
		Player->ServerUseItem(Stack->Item);
	}
	return FReply::Handled();
}

FReply SOWGInventoryMenu::RepairAll()
{
	if (Player.IsValid())
	{
		Player->ServerRepair();
	}
	return FReply::Handled();
}

FReply SOWGInventoryMenu::DropSelected()
{
	const FOWGItemStack* Stack = GetSelected();
	if (Stack && Player.IsValid())
	{
		Player->ServerDropItem(Stack->Item);
		Selected = INDEX_NONE;
	}
	return FReply::Handled();
}

void SOWGInventoryMenu::Unequip(EOWGEquipSlot Slot)
{
	if (Player.IsValid() && GetEquipmentIcon(Slot))
	{
		Player->ServerUnequip(Slot);
	}
}

FReply SOWGInventoryMenu::Craft(FName Recipe)
{
	if (Player.IsValid())
	{
		Player->ServerCraft(Recipe);
	}
	return FReply::Handled();
}

FReply SOWGInventoryMenu::Write(FName Recipe, bool bBook)
{
	if (Player.IsValid())
	{
		Player->ServerWriteRecipe(Recipe, bBook);
	}
	return FReply::Handled();
}

FReply SOWGInventoryMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
