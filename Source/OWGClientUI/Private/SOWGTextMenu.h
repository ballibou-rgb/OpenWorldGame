#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;

/** Ein Text der Geschichte: Inschrift, Meister, Aufstieg. Mit Profession laesst sich der Beruf gleich erlernen. */
class SOWGTextMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGTextMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FString, Title)
		SLATE_ARGUMENT(FString, Text)
		SLATE_ARGUMENT(FName, Profession)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Learn();
	FReply Close();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FName Profession;
	FSimpleDelegate OnClose;
};
