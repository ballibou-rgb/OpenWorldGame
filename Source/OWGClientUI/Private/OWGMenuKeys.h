#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "InputCoreTypes.h"

/**
 * Schliesst das offene Menue mit Esc oder der Taste, die es geoeffnet hat.
 * Sitzt vor allen Fenstern, weil in einem Menue je nach letztem Klick ganz verschiedene Teile die Tasten bekommen.
 */
class FOWGMenuKeys : public IInputProcessor
{
public:
	/** Ohne OnClose laesst sich das Fenster nicht mit Tasten schliessen. Esc gilt immer, Keys nur ausserhalb von Textfeldern. */
	void Set(const FSimpleDelegate& InOnClose, const TArray<FKey>& InKeys);

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& Event) override;

private:
	bool IsCloseKey(const FKey& Key, FSlateApplication& SlateApp) const;

	FSimpleDelegate OnClose;
	TArray<FKey> Keys;
	/** Gedrueckt, waehrend das Menue schon offen war */
	FKey PressedKey;
};
