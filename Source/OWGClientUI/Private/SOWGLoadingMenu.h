#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/** Fortschritt beim Verbinden, Anmelden und Laden der Welt */
class SOWGLoadingMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGLoadingMenu) {}
		SLATE_ARGUMENT(TFunction<FText()>, Title)
		SLATE_ARGUMENT(TFunction<FText()>, Details)
		/** 0 bis 1 */
		SLATE_ARGUMENT(TFunction<float()>, Progress)
		/** Nicht gesetzt = laesst sich nicht abbrechen */
		SLATE_EVENT(FSimpleDelegate, OnCancel)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Cancel();

	FSimpleDelegate OnCancel;
};
