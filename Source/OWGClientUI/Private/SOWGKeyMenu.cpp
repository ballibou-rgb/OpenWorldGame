#include "SOWGKeyMenu.h"

#include "OWGAccount.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"

using namespace OWGSlate;

namespace
{
	constexpr float KeyMenuWidth = 620.f;

	void AddKeyButton(const TSharedRef<SVerticalBox>& Box, const FString& Text, SOWGKeyMenu* Menu, FReply (SOWGKeyMenu::*Action)())
	{
		AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(Menu, Action)[MakeText(Text, 18)]);
	}
}

void SOWGKeyMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnReady = InArgs._OnReady;
	ChildSlot[MakeWindow(SAssignNew(Content, SBox).WidthOverride(KeyMenuWidth))];

	if (FOWGAccount::Get().HasToken())
	{
		ShowMessage(TEXT("Einen Moment"), TEXT("Dein Key wird geprüft ..."), false);
		FOWGAccount::Get().Check(MakeHandler());
	}
	else
	{
		ShowKey(FString());
	}
}

TFunction<void(EOWGAccountState, const FString&)> SOWGKeyMenu::MakeHandler()
{
	const TWeakPtr<SWidget> Weak = AsShared();
	return [this, Weak](EOWGAccountState State, const FString& Message)
	{
		// Festhalten, denn bei Erfolg schliesst sich das Fenster mitten in diesem Aufruf.
		if (const TSharedPtr<SWidget> Alive = Weak.Pin())
		{
			HandleState(State, Message);
		}
	};
}

void SOWGKeyMenu::HandleState(EOWGAccountState State, const FString& Message)
{
	switch (State)
	{
	case EOWGAccountState::Ready:
		Continue();
		break;
	case EOWGAccountState::Offline:
		ShowMessage(TEXT("Keine Verbindung"), Message + TEXT(" Dein Key lässt sich gerade nicht prüfen, das holen wir beim nächsten Start nach."), true);
		break;
	case EOWGAccountState::Rejected:
		ShowKey(Message);
		break;
	case EOWGAccountState::Final:
		ShowMessage(TEXT("So geht es nicht weiter"), Message, false);
		break;
	}
}

void SOWGKeyMenu::ShowMessage(const FString& Title, const FString& Text, bool bCanContinue)
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(Title, 26));
	AddRow(Box, MakeWrappedText([Text] { return FText::FromString(Text); }, 16, KeyMenuWidth));
	if (bCanContinue)
	{
		AddKeyButton(Box, TEXT("Weiter"), this, &SOWGKeyMenu::Continue);
	}
	AddKeyButton(Box, TEXT("Spiel beenden"), this, &SOWGKeyMenu::Quit);
	Content->SetContent(Box);
}

void SOWGKeyMenu::ShowKey(const FString& Message)
{
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Dein Key"), 26));
	if (!Message.IsEmpty())
	{
		AddRow(Box, MakeWrappedText([Message] { return FText::FromString(Message); }, 16, KeyMenuWidth));
	}
	AddRow(Box, SAssignNew(Key, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(18)).HintText(FText::FromString(TEXT("OWG-XXXXX-XXXXX-XXXXX-XXXXX-XXXXX"))));
	AddKeyButton(Box, TEXT("Key prüfen"), this, &SOWGKeyMenu::SendKey);
	AddRow(Box, MakePicture(TEXT("Divider"), 520.f, 26.f));
	AddRow(Box, MakeText(TEXT("Oder mit deinem Konto anmelden"), 15));
	AddRow(Box, SAssignNew(Email, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(16)).HintText(FText::FromString(TEXT("E-Mail"))));
	AddRow(Box, SAssignNew(Password, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(16)).IsPassword(true).HintText(FText::FromString(TEXT("Passwort"))));
	AddKeyButton(Box, TEXT("Anmelden"), this, &SOWGKeyMenu::SendLogin);
	AddKeyButton(Box, TEXT("Spiel beenden"), this, &SOWGKeyMenu::Quit);
	Content->SetContent(Box);
}

FReply SOWGKeyMenu::SendKey()
{
	const FString Text = Key->GetText().ToString().TrimStartAndEnd();
	if (!Text.IsEmpty())
	{
		ShowMessage(TEXT("Einen Moment"), TEXT("Dein Key wird geprüft ..."), false);
		FOWGAccount::Get().Activate(Text, MakeHandler());
	}
	return FReply::Handled();
}

FReply SOWGKeyMenu::SendLogin()
{
	const FString Address = Email->GetText().ToString().TrimStartAndEnd();
	const FString Secret = Password->GetText().ToString();
	if (!Address.IsEmpty() && !Secret.IsEmpty())
	{
		ShowMessage(TEXT("Einen Moment"), TEXT("Du wirst angemeldet ..."), false);
		FOWGAccount::Get().Login(Address, Secret, MakeHandler());
	}
	return FReply::Handled();
}

FReply SOWGKeyMenu::Continue()
{
	OnReady.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGKeyMenu::Quit()
{
	if (Player.IsValid())
	{
		Player->ConsoleCommand(TEXT("quit"));
	}
	return FReply::Handled();
}
