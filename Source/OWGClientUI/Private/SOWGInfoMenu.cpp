#include "SOWGInfoMenu.h"

#include "OWGSlateHelpers.h"
#include "OWGSystemInfo.h"
#include "Widgets/Input/SButton.h"

using namespace OWGSlate;

void SOWGInfoMenu::Construct(const FArguments& InArgs)
{
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Infos"), 26));
	if (InArgs._ServerMessage)
	{
		const TFunction<FText()> Message = InArgs._ServerMessage;
		AddRow(Box, MakeText(TEXT("Nachricht vom Server"), 18));
		AddRow(Box, MakeWrappedText([Message]
		{
			const FText Text = Message();
			return Text.IsEmpty() ? FText::FromString(TEXT("Zurzeit keine Nachricht.")) : Text;
		}, 15, 640.f));
		AddRow(Box, MakePicture(TEXT("Divider"), 520.f, 26.f));
	}

	const FString Account = InArgs._AccountNumber;
	if (!Account.IsEmpty())
	{
		AddRow(Box, MakeText(TEXT("Deine Kontonummer"), 18));
		AddRow(Box, MakeText(Account, 17));
	}

	const FString Card = OWGSystemInfo::GetGraphicsCard();
	const FString Hint = OWGSystemInfo::GetDriverHint();
	AddRow(Box, MakeText(TEXT("Dein Rechner"), 18));
	AddRow(Box, MakeWrappedText([Card] { return FText::FromString(Card); }, 14, 640.f));
	if (!Hint.IsEmpty())
	{
		AddRow(Box, MakeWrappedText([Hint] { return FText::FromString(Hint); }, 14, 640.f));
	}
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGInfoMenu::Close)[MakeText(TEXT("Zurück"), 16)]);
	ChildSlot[MakeWindow(Box)];
}

FReply SOWGInfoMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
