#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class SEditableTextBox;

DECLARE_DELEGATE_OneParam(FOWGOnChatEntered, const FString&);

/** Eingabezeile fuer den Chat. Enter sendet, Esc bricht ab. */
class SOWGChatInput : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGChatInput) {}
		SLATE_ARGUMENT(EOWGChatChannel, Channel)
		SLATE_EVENT(FOWGOnChatEntered, OnEntered)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	TSharedPtr<SWidget> GetFocusWidget() const;

private:
	void HandleCommitted(const FText& Text, ETextCommit::Type CommitType);

	FOWGOnChatEntered OnEntered;
	FSimpleDelegate OnClose;
	TSharedPtr<SEditableTextBox> Input;
};
