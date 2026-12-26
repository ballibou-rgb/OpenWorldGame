#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SBox;
class SEditableTextBox;
enum class EOWGAccountState : uint8;

/** Fragt beim ersten Start nach dem Key und prueft ihn danach bei jedem Start. */
class SOWGKeyMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGKeyMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		/** Weiter zum Hauptmenue */
		SLATE_EVENT(FSimpleDelegate, OnReady)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	void ShowMessage(const FString& Title, const FString& Text, bool bCanContinue);
	void ShowKey(const FString& Message);
	void HandleState(EOWGAccountState State, const FString& Message);
	/** Fuer die Antwort der Zentrale. Tut nichts mehr, wenn das Fenster inzwischen zu ist. */
	TFunction<void(EOWGAccountState, const FString&)> MakeHandler();
	FReply SendKey();
	FReply SendLogin();
	FReply Continue();
	FReply Quit();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnReady;
	TSharedPtr<SBox> Content;
	TSharedPtr<SEditableTextBox> Key;
	TSharedPtr<SEditableTextBox> Email;
	TSharedPtr<SEditableTextBox> Password;
};
