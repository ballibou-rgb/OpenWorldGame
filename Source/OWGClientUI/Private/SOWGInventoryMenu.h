#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

struct FOWGRecipeRow;
struct FSlateBrush;
class AOWGPlayerController;
class FOWGItemDrag;
class SVerticalBox;
class SWrapBox;
class UOWGInventoryComponent;
enum class EOWGEquipSlot : uint8;

/**
 * Inventar mit festen Feldern, Ausruestung und Handwerk (Tab).
 * Die Felder lesen ihren Inhalt laufend aus dem Inventar, das Fenster muss also nie neu aufgebaut werden.
 */
class SOWGInventoryMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGInventoryMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ATTRIBUTE(FText, Notice)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	/** 1 bis 9 legen den gewaehlten Gegenstand auf die Schnellleiste. */
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
	TSharedRef<SWidget> MakeSlots();
	TSharedRef<SWidget> MakeEquipment();
	TSharedRef<SWidget> MakeRecipes();

	const UOWGInventoryComponent* GetInventory() const;
	/** nullptr, wenn der Platz leer ist */
	const FOWGItemStack* GetStack(int32 Slot) const;
	const FOWGItemStack* GetSelected() const;

	FText GetSlotText(int32 Slot) const;
	FText GetSlotTip(int32 Slot) const;
	/** Brennstoff, Werkzeug und Beruf eines Rezepts, sonst leer */
	FString DescribeNeeds(const FOWGRecipeRow& Row) const;
	const FSlateBrush* GetSlotIcon(int32 Slot) const;
	FLinearColor GetSlotColor(int32 Slot) const;
	const FSlateBrush* GetEquipmentIcon(EOWGEquipSlot Slot) const;
	FText GetEquipmentText(EOWGEquipSlot Slot) const;
	FText GetSummaryText() const;
	FText GetSelectedText() const;
	FSlateColor GetRecipeColor(FName Recipe) const;

	void PressSlot(int32 Slot, bool bRight);
	TSharedPtr<FOWGItemDrag> DragSlot(int32 Slot) const;
	TSharedPtr<FOWGItemDrag> DragEquipment(EOWGEquipSlot Slot) const;
	bool DropOnSlot(int32 Slot, const FOWGItemDrag& Dropped);
	bool DropOnEquipment(EOWGEquipSlot Slot, const FOWGItemDrag& Dropped);
	/** Legt den gewaehlten Gegenstand auf ein Feld der Schnellleiste. */
	void AssignHotbar(int32 Field);
	FReply UseSelected();
	FReply DropSelected();
	FReply RepairAll();
	void Unequip(EOWGEquipSlot Slot);
	FReply Craft(FName Recipe);
	FReply Write(FName Recipe, bool bBook);
	FReply Close();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnClose;
	/** Angeklicktes Feld */
	int32 Selected = INDEX_NONE;
};
