#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AOWGPlayerController;

/** Zeichnet die aufgedeckte Karte mit eigener Position, Aufwachort und Grab. */
class SOWGMap : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGMap) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TWeakObjectPtr<AOWGPlayerController> Player;
};

/** Kartenfenster mit Legende (M) */
class SOWGMapMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGMapMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Close();

	FSimpleDelegate OnClose;
};
