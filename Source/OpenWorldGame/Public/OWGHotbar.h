#pragma once

#include "CoreMinimal.h"

class UOWGInventoryComponent;

/**
 * Schnellleiste mit den Tasten 1 bis 9. Der eigene Client fuehrt sie: Jedes Feld merkt sich einen Gegenstand, kein Fach
 * im Inventar. Der Server speichert sie beim Charakter, damit sie auf jedem Rechner dieselbe ist.
 */
class OPENWORLDGAME_API FOWGHotbar
{
public:
	static constexpr int32 SlotCount = 9;
	/** Mehr nimmt der Server nicht an */
	static constexpr int32 MaxOffered = 200;

	/** Was der Server gespeichert hat */
	void Load(const TArray<FName>& NewItems, const TArray<FName>& NewOffered);
	FName Get(int32 Slot) const { return Items.IsValidIndex(Slot) ? Items[Slot] : FName(); }
	/** Lag der Gegenstand schon auf einem anderen Feld, tauschen die beiden. None = Feld leeren */
	void Set(int32 Slot, FName Item);
	/** Legt neue Waffen, Werkzeuge und Schilde einmalig auf freie Felder. true, wenn sich etwas geaendert hat */
	bool OfferNew(const UOWGInventoryComponent& Inventory);

	const TArray<FName>& GetItems() const { return Items; }
	const TArray<FName>& GetOffered() const { return Offered; }

private:
	/** Leer, bis der Server die gespeicherte Leiste geschickt hat */
	TArray<FName> Items;
	/** Schon einmal auf die Leiste gelegt. Was der Spieler danach wegnimmt, kommt nicht von selbst zurueck. */
	TArray<FName> Offered;
};
