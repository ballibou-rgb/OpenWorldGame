#pragma once

#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "OWGGlobe.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"

class AOWGPlayerController;

/** Die aufgedeckte Welt als Kugel. Ziehen dreht, Mausrad zoomt, Doppelklick zeigt die eigene Stelle. */
class SOWGGlobe : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGGlobe) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void LookAtPlayer();

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& OutElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event) override;
	virtual FReply OnMouseButtonDoubleClick(const FGeometry& Geometry, const FPointerEvent& Event) override;

private:
	/** Faerbt einige Zeilen der flachen Karte. Sie wird nur einmal je Welt gerechnet. */
	static bool PaintMapRows();
	void Render();

	TWeakObjectPtr<AOWGPlayerController> Player;
	OWGGlobe::FView View;
	TArray<FColor> Pixels;
	TStrongObjectPtr<UTexture2D> Texture;
	FSlateBrush Brush;
	bool bChanged = true;
};
