#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

/** Nachricht des Servers und Hinweise zum eigenen Rechner */
class SOWGInfoMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGInfoMenu) {}
		/** Aendert sich mit, wenn der Server waehrenddessen eine neue Nachricht schickt. Ohne Server nicht gesetzt. */
		SLATE_ARGUMENT(TFunction<FText()>, ServerMessage)
		/** Braucht man, um auf einem Server Rechte zu bekommen. Leer ohne Server. */
		SLATE_ARGUMENT(FString, AccountNumber)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Close();

	FSimpleDelegate OnClose;
};
