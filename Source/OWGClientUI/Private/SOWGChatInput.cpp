#include "SOWGChatInput.h"

#include "OWGSlateHelpers.h"
#include "Widgets/Input/SEditableTextBox.h"

using namespace OWGSlate;

void SOWGChatInput::Construct(const FArguments& InArgs)
{
	OnEntered = InArgs._OnEntered;
	OnClose = InArgs._OnClose;
	const bool bAllies = InArgs._Channel == EOWGChatChannel::Allies;

	ChildSlot
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6.f)
		[
			MakeText(bAllies ? TEXT("Verbündete:") : TEXT("Welt:"), 15)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(460.f)
			[
				SAssignNew(Input, SEditableTextBox)
				.Style(&OWGArt::GetTextBoxStyle())
				.Font(OWGArt::GetFont(15))
				.HintText(FText::FromString(TEXT("Enter sendet, Esc bricht ab")))
				.OnTextCommitted(this, &SOWGChatInput::HandleCommitted)
			]
		]
	];
}

TSharedPtr<SWidget> SOWGChatInput::GetFocusWidget() const
{
	return Input;
}

void SOWGChatInput::HandleCommitted(const FText& Text, ETextCommit::Type CommitType)
{
	// Ein Klick daneben schliesst auch, sendet aber nichts.
	if (CommitType == ETextCommit::OnEnter && !Text.IsEmpty())
	{
		OnEntered.ExecuteIfBound(Text.ToString());
	}
	OnClose.ExecuteIfBound();
}
