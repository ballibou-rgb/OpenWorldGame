#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OWGTypes.h"
#include "Templates/Function.h"
#include "OWGInventoryComponent.generated.h"

enum class EOWGEquipSlot : uint8;
enum class EOWGToolType : uint8;
struct FOWGItemRow;

/** Inventar eines Charakters. Nur der Server aendert es, nur der Besitzer bekommt es zu sehen. */
UCLASS()
class OWGSURVIVAL_API UOWGInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxSlots = 48;

	UOWGInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const TArray<FOWGItemStack>& GetStacks() const { return Stacks; }

	/** Nur Server */
	void SetStacks(const TArray<FOWGItemStack>& NewStacks);

	/** Nur Server. Fuegt alles hinzu oder, wenn der Platz nicht reicht, nichts. */
	bool AddItem(FName Item, int32 Count);

	/** Alle Mengenangaben hier duerfen auch eine Gattung nennen, etwa Wood fuer jedes Holz. */
	int32 CountItem(FName Item) const;
	bool HasItems(const TMap<FName, int32>& Items) const;

	/** Nur Server. Gleiche Ware wird zusammengelegt, sonst tauschen die Plaetze. Leere Ziele: ans Ende. */
	void MoveSlot(int32 From, int32 To);

	/** Nur Server. Entfernt alles oder, wenn etwas fehlt, nichts. */
	bool RemoveItems(const TMap<FName, int32>& Items);
	/** Nur Server. Tauscht Zutaten gegen ein Ergebnis. Bei Mangel oder vollem Inventar aendert sich nichts. */
	bool Exchange(const TMap<FName, int32>& Remove, FName AddedItem, int32 AddedCount);

	/** Nur Server. Verschiebt Gegenstaende samt Haltbarkeit. Passt nicht alles, aendert sich nichts. */
	static bool Move(TArray<FOWGItemStack>& From, TArray<FOWGItemStack>& To, FName Item, int32 Count);
	/** Nur Server. Laesst Zeit vergehen, Verdorbenes wird zu Kompost. true, wenn etwas verdorben ist. */
	static bool Spoil(TArray<FOWGItemStack>& Target, int32 Seconds);
	TArray<FOWGItemStack>& GetMutableStacks() { return Stacks; }

	/** Nur Server. Wie Exchange, verbraucht dazu Brennstoff ab dieser Hitze-Stufe. Ohne AddedItem nur bezahlen. */
	bool Pay(const TMap<FName, int32>& Remove, int32 Heat, int32 Fuel, FName AddedItem = FName(), int32 AddedCount = 0);
	/** Stueck Brennstoff, der diese Hitze-Stufe schafft */
	int32 CountFuel(int32 Heat) const;
	/** Stufe des besten heilen Werkzeugs dieser Art, egal wo es steckt. 0 = keins dabei */
	int32 GetToolTier(EOWGToolType ToolType) const;
	/** Nur Server. Nutzt das beste Werkzeug dieser Art ab. true, wenn es dabei kaputtgegangen ist. */
	bool WearTool(EOWGToolType ToolType, int32 Amount);
	/** Nur Server. Gute Arbeit haelt laenger: Das zuletzt hinzugefuegte Teil bekommt so viel mehr Haltbarkeit, 0.3 = 30 Prozent. */
	void ImproveLast(FName Item, float Share);
	/** So viele Portionen Wasser passen noch in Eimer, Schlaeuche und Kruege. */
	int32 GetFreeVessels() const;
	/** Abgenutzt bis auf den Rest aus BluntBelow */
	bool IsBlunt(EOWGEquipSlot Slot) const;

	/** Bestes Werkzeug dieser Art, egal ob in der Hand oder im Gepaeck. 0 = keins dabei. */
	int32 GetToolPower(EOWGToolType ToolType) const;

	// --- Ausruestung
	/** Angelegte Teile, Index ist EOWGEquipSlot. Count 0 = Platz leer. */
	const TArray<FOWGItemStack>& GetEquipment() const { return Equipment; }
	/** Summe eines Werts ueber alles, was angelegt ist */
	int32 SumEquipped(TFunctionRef<int32(const FOWGItemRow&)> GetValue) const;
	/** Schaden der Waffe in der Hand, sonst der Faeuste */
	int32 GetAttackDamage() const;
	/** nullptr, wenn der Platz leer oder das Teil kaputt ist */
	const FOWGItemRow* GetWorn(EOWGEquipSlot Slot) const;
	/** Traegt die Figur genau diesen Gegenstand am Koerper oder in der Hand? */
	bool IsWearing(FName Item) const;
	/** Angelegt oder sonst das erste Fach damit. nullptr = nicht dabei */
	const FOWGItemStack* FindStack(FName Item) const;
	static bool IsBroken(const FOWGItemStack& Stack);
	/** Nur Server. Nutzt ein angelegtes Teil ab. true, wenn es dabei kaputtgegangen ist. */
	bool WearDown(EOWGEquipSlot Slot, int32 Amount);
	/** Nur Server. Macht heil, wofuer Material da ist, und liefert, was gefehlt hat. bAnvil: auch Metall ab Stufe 3 */
	TArray<FName> RepairAll(bool bAnvil, int32& OutRepaired);
	/** Nur Server. Nimmt ein Stueck Munition dieser Gattung und liefert, welches. */
	FName TakeAmmo(FName Ammo);
	/** Nur Server. Leert die Haupthand, etwa beim Werfen. */
	FOWGItemStack TakeMainHand();

	/** Nur Server */
	void SetEquipment(const TArray<FOWGItemStack>& NewEquipment);
	/** Nur Server. Legt einen Gegenstand aus dem Inventar an, das bisherige Teil wandert zurueck. */
	bool Equip(FName Item);
	/** Nur Server. false, wenn im Inventar kein Platz ist */
	bool Unequip(EOWGEquipSlot Slot);
	/** Nur Server. Nimmt das in die Hand, was den groessten Wert hat, und liefert diesen Wert. */
	int32 TakeInHand(TFunctionRef<int32(const FOWGItemRow&)> GetValue);
	/** Nur Server. Leert Inventar und Ausruestung. */
	TArray<FOWGItemStack> TakeEverything();

	// --- Gewicht in Kilo
	float GetWeight() const;
	float GetCarryLimit() const { return CarryLimit; }
	void SetCarryLimit(float Limit) { CarryLimit = Limit; }
	/** 1 = normales Tempo. Ab CarryFreeShare wird man langsamer, ueber der Grenze kommt man kaum noch voran. */
	float GetSpeedFactor() const;

private:
	/** SpoilIn < 0: frische Ware nach Items.json */
	static bool AddToStacks(TArray<FOWGItemStack>& Target, FName Item, int32 Count, int32 SpoilIn);

	UPROPERTY(Replicated)
	TArray<FOWGItemStack> Stacks;

	/** Fuer alle sichtbar, damit andere die Ruestung sehen */
	UPROPERTY(Replicated)
	TArray<FOWGItemStack> Equipment;

	UPROPERTY(Replicated)
	float CarryLimit = 100.f;
};
