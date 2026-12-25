#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SVerticalBox;

/** Lager und Inventar nebeneinander, ein Klick verschiebt einen Stapel. */
class SOWGStorageMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGStorageMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FString, Title)
		SLATE_ARGUMENT(TArray<FOWGItemStack>, Contents)
		SLATE_ARGUMENT(TArray<FOWGItemStack>, Own)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SVerticalBox> MakeList(const FString& Title, const TArray<FOWGItemStack>& Stacks, bool bStore);
	FReply Move(FName Item, bool bStore);
	FReply Close();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnClose;
};
