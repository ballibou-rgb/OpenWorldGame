#pragma once

#include "CoreMinimal.h"
#include "OWGPlayerController.h"
#include "Widgets/SCompoundWidget.h"

class SVerticalBox;

/** Tausch von Hand zu Hand: links das eigene Inventar, daneben beide Angebote. Gilt erst, wenn beide zusagen. */
class SOWGTradeMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGTradeMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FOWGTradeView, View)
		SLATE_ATTRIBUTE(FText, Notice)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SVerticalBox> MakeOffer(const FString& Title, const TArray<FOWGItemStack>& Stacks, bool bOwn, bool bAccepted);
	FReply Change(FName Item, int32 Amount);
	FReply Accept();
	FReply Cancel();

	TWeakObjectPtr<AOWGPlayerController> Player;
	int32 Revision = 0;
};
