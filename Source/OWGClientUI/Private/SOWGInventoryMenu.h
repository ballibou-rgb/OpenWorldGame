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
	FText GetEquipmentText(EOWGEquipSlot Slot) const;
	FText GetSummaryText() const;
	FText GetSelectedText() const;
	FSlateColor GetRecipeColor(FName Recipe) const;

	FReply ClickSlot(int32 Slot);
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
