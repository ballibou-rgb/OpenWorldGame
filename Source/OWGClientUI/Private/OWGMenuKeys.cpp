#include "OWGMenuKeys.h"

#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "Widgets/SWidget.h"

void FOWGMenuKeys::Set(const FSimpleDelegate& InOnClose, const TArray<FKey>& InKeys)
{
	OnClose = InOnClose;
	Keys = InKeys;
	PressedKey = FKey();
}

bool FOWGMenuKeys::IsCloseKey(const FKey& Key, FSlateApplication& SlateApp) const
{
	if (!OnClose.IsBound())
	{
		return false;
	}
	if (Key == EKeys::Escape)
	{
		return true;
	}
	if (!Keys.Contains(Key))
	{
		return false;
	}
	// Wer gerade schreibt, will den Buchstaben und nicht das Ende des Menues.
	const TSharedPtr<SWidget> Focused = SlateApp.GetKeyboardFocusedWidget();
	const FName Type = Focused.IsValid() ? Focused->GetType() : FName();
	return Type != FName(TEXT("SEditableText")) && Type != FName(TEXT("SMultiLineEditableText"));
}

bool FOWGMenuKeys::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event)
{
	if (!IsCloseKey(Event.GetKey(), SlateApp))
	{
		return false;
	}
	if (!Event.IsRepeat())
	{
		PressedKey = Event.GetKey();
	}
	return true;
}

bool FOWGMenuKeys::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& Event)
{
	// Erst beim Loslassen: Sonst oeffnet die noch gedrueckte Taste das Menue im Spiel gleich wieder.
	if (!PressedKey.IsValid() || Event.GetKey() != PressedKey)
	{
		return false;
	}
	PressedKey = FKey();
	const FSimpleDelegate Close = OnClose; // Das Schliessen setzt OnClose neu.
	Close.ExecuteIfBound();
	return true;
}
