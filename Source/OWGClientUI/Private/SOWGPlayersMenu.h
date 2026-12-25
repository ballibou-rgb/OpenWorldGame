#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

/** Alle Charaktere dieser Welt, auch wer gerade nicht spielt (P) */
class SOWGPlayersMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGPlayersMenu) {}
		SLATE_ARGUMENT(TArray<FOWGPlayerListEntry>, Entries)
		/** Kann groesser sein als die Liste. */
		SLATE_ARGUMENT(int32, Total)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Close();

	FSimpleDelegate OnClose;
};
