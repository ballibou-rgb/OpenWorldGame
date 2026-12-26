#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

struct FOWGItemRow;
struct FSlateBrush;
class AOWGPlayerController;
class UOWGInventoryComponent;

/** Die neun Felder der Schnellleiste. Im Spiel nur Anzeige, im Inventar zum Belegen anklickbar. */
class SOWGHotbar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGHotbar) : _Vertical(true) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(bool, Vertical)
		/** Bekommt das angeklickte Feld, 0 bis 8 */
		SLATE_ARGUMENT(TFunction<void(int32)>, OnSlot)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> MakeSlot(int32 Slot);
	const UOWGInventoryComponent* GetInventory() const;
	FName GetItem(int32 Slot) const;
	const FOWGItemRow* GetRow(int32 Slot) const;
	/** In der Hand oder am Koerper */
	bool IsWorn(int32 Slot) const;
	bool IsMissing(int32 Slot) const;
	FText GetText(int32 Slot) const;
	FText GetTip(int32 Slot) const;
	FSlateColor GetFrameColor(int32 Slot) const;
	const FSlateBrush* GetIcon(int32 Slot) const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	TFunction<void(int32)> OnSlot;
};
