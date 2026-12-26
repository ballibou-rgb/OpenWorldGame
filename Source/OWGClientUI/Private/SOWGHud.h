#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

struct FSlateBrush;
class AOWGPlayerController;

/** Leiste mit Rahmen, deren Fuellung einem Wert von 0 bis 1 folgt */
class SOWGBar : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGBar) {}
		SLATE_ARGUMENT(FString, Fill)
		SLATE_ARGUMENT(TFunction<float()>, Value)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& OutElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScale) const override;

private:
	const FSlateBrush* Fill = nullptr;
	TFunction<float()> Value;
};

/** Anzeige im Spiel: Leisten unten links, Zeit und Wetter oben rechts, Meldungen unten in der Mitte */
class SOWGHud : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGHud) {}
		/** Leben, Essen, Wasser, Ausdauer von 0 bis 1 */
		SLATE_ARGUMENT(TFunction<float(int32)>, Vital)
		SLATE_ARGUMENT(TFunction<FText()>, World)
		SLATE_ARGUMENT(TFunction<FText()>, Body)
		SLATE_ARGUMENT(TFunction<FText()>, Effects)
		SLATE_ARGUMENT(TFunction<FText()>, Hand)
		SLATE_ARGUMENT(TFunction<FText()>, Notice)
		/** Nachricht des Betreibers, oben in der Mitte. Leer = keine Tafel. */
		SLATE_ARGUMENT(TFunction<FText()>, ServerMessage)
		SLATE_ARGUMENT(TFunction<FText()>, Chat)
		SLATE_ARGUMENT(TFunction<FText()>, Stats)
		/** Tasten beim Bauen. Leer = man baut gerade nicht. */
		SLATE_ARGUMENT(TFunction<FText()>, Building)
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
};
