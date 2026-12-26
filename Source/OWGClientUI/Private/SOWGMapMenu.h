#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AOWGPlayerController;
class SBox;
class SOWGGlobe;

/** Flache Karte mit eigener Position, Aufwachort und Grab. */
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

/** Kartenfenster (M): Weltkugel oder flache Karte */
class SOWGMapMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGMapMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	void ShowGlobe();
	FReply Toggle();
	FReply ShowPlayer();
	FReply Close();

	TWeakObjectPtr<AOWGPlayerController> Player;
	TSharedPtr<SBox> Content;
	/** Nicht gesetzt, solange die flache Karte zu sehen ist */
	TSharedPtr<SOWGGlobe> Globe;
	FSimpleDelegate OnClose;
};
