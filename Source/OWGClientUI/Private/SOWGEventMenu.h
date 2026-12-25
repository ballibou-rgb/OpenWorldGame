#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/** Was passiert ist, waehrend der Spieler weg war */
class SOWGEventMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGEventMenu) {}
		SLATE_ARGUMENT(TArray<FString>, Lines)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Close();

	FSimpleDelegate OnClose;
};
