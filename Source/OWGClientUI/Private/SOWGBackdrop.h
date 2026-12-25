#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

/**
 * Bewegter Hintergrund der Menues: gemalte Ebenen, die sich mit Maus und Zeit gegeneinander verschieben, dazu Nebel,
 * Funken oder Schnee. Gibt es ein ganzes Bild Epoch_<Name>.png (etwa aus ComfyUI), nimmt er dieses.
 */
class SOWGBackdrop : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGBackdrop) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Epoche, zu der weich uebergeblendet wird. None = alle Epochen im Wechsel */
	void SetEpoch(FName InEpoch);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect,
		FSlateWindowElementList& OutElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScale) const override;

private:
	int32 PaintScene(FName Scene, float Opacity, double Time, const FVector2f& Look, const FGeometry& Geometry,
		FSlateWindowElementList& OutElements, int32 LayerId) const;

	FName Epoch;
	FName PreviousEpoch;
	double ChangeTime = -100.0;
};
