#pragma once

#include "CoreMinimal.h"

class UOWGInventoryComponent;

/**
 * Schnellleiste mit den Tasten 1 bis 9. Lebt nur auf dem eigenen Client: Jedes Feld merkt sich einen Gegenstand, kein Fach
 * im Inventar. Gespeichert wird sie je Charakter in den persoenlichen Einstellungen.
 */
class OPENWORLDGAME_API FOWGHotbar
{
public:
	static constexpr int32 SlotCount = 9;

	FName Get(int32 Slot) const { return Items.IsValidIndex(Slot) ? Items[Slot] : FName(); }
	/** Lag der Gegenstand schon auf einem anderen Feld, wandert er. None = Feld leeren */
	void Set(int32 Slot, FName Item);
	/** Laedt die Leiste des Charakters und legt neue Waffen, Werkzeuge und Schilde einmalig auf freie Felder. */
	void Update(const FGuid& Character, const UOWGInventoryComponent& Inventory);

private:
	void Load();
	void Save() const;

	/** Leer, solange kein Charakter gewaehlt ist */
	FString Owner;
	TArray<FName> Items;
	/** Schon einmal auf die Leiste gelegt. Was der Spieler danach wegnimmt, kommt nicht von selbst zurueck. */
	TArray<FName> Offered;
};
