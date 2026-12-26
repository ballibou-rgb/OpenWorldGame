#pragma once

#include "CoreMinimal.h"
#include "Input/DragAndDrop.h"
#include "Styling/SlateColor.h"
#include "Widgets/SCompoundWidget.h"

struct FSlateBrush;
enum class EOWGEquipSlot : uint8;

/** Ein Gegenstand, der gerade mit der Maus gezogen wird. Genau eine der drei Herkuenfte ist gesetzt. */
class FOWGItemDrag : public FDragDropOperation
{
public:
	DRAG_DROP_OPERATOR_TYPE(FOWGItemDrag, FDragDropOperation)

	FName Item;
	/** Fach im Inventar */
	int32 InventorySlot = INDEX_NONE;
	/** Feld der Schnellleiste */
	int32 HotbarSlot = INDEX_NONE;
	/** Angelegt, sonst EOWGEquipSlot::None */
	EOWGEquipSlot EquipSlot = EOWGEquipSlot(0);
	const FSlateBrush* Icon = nullptr;
	/** Auf keinem Feld losgelassen */
	TFunction<void()> OnLost;

	/** Nach dem Setzen der Werte aufrufen: Dann entsteht das Bild am Mauszeiger. */
	void Start() { Construct(); }
	virtual TSharedPtr<SWidget> GetDefaultDecorator() const override;
	virtual void OnDrop(bool bDropWasHandled, const FPointerEvent& MouseEvent) override;
};

/** Ein Feld, aus dem und in das man Gegenstaende zieht. Klicken geht weiterhin. */
class SOWGItemSlot : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGItemSlot) : _Size(64.f) {}
		SLATE_ARGUMENT(float, Size)
		/** nullptr = leer */
		SLATE_ARGUMENT(TFunction<const FSlateBrush*()>, Icon)
		SLATE_ARGUMENT(TFunction<FLinearColor()>, FrameColor)
		SLATE_ARGUMENT(TFunction<FLinearColor()>, IconColor)
		SLATE_ARGUMENT(TFunction<FText()>, Tip)
		/** Text auf dem Bild */
		SLATE_ARGUMENT(TSharedPtr<SWidget>, Overlay)
		/** true = rechte Maustaste */
		SLATE_ARGUMENT(TFunction<void(bool)>, OnPressed)
		/** Was herausgezogen wird. nullptr = nichts */
		SLATE_ARGUMENT(TFunction<TSharedPtr<FOWGItemDrag>()>, OnDragged)
		/** false = gehoert hier nicht hin */
		SLATE_ARGUMENT(TFunction<bool(const FOWGItemDrag&)>, OnDropped)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnDragDetected(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual void OnDragEnter(const FGeometry& Geometry, const FDragDropEvent& Event) override;
	virtual void OnDragLeave(const FDragDropEvent& Event) override;
	virtual FReply OnDrop(const FGeometry& Geometry, const FDragDropEvent& Event) override;

private:
	TFunction<void(bool)> OnPressed;
	TFunction<TSharedPtr<FOWGItemDrag>()> OnDragged;
	TFunction<bool(const FOWGItemDrag&)> OnDropped;
	/** Gerade haengt ein Gegenstand darueber */
	bool bDropHere = false;
};
