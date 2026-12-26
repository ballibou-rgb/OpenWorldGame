#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

struct FOWGRecipeRow;
struct FSlateBrush;
class AOWGPlayerController;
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
	FSlateColor GetSlotColor(int32 Slot) const;
	const FSlateBrush* GetEquipmentIcon(EOWGEquipSlot Slot) const;
	FText GetEquipmentText(EOWGEquipSlot Slot) const;
	FText GetSummaryText() const;
	FText GetSelectedText() const;
	FSlateColor GetRecipeColor(FName Recipe) const;

	FReply ClickSlot(int32 Slot);
	/** Legt den gewaehlten Gegenstand auf ein Feld der Schnellleiste. Ist nichts gewaehlt, wird das Feld frei. */
	void AssignHotbar(int32 Field);
	FReply UseSelected();
	FReply DropSelected();
	FReply RepairAll();
	FReply Unequip(EOWGEquipSlot Slot);
	FReply Craft(FName Recipe);
	FReply Write(FName Recipe, bool bBook);
	FReply Close();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnClose;
	/** Angeklicktes Feld. Ein Klick auf ein anderes verschiebt den Inhalt dorthin. */
	int32 Selected = INDEX_NONE;
};
