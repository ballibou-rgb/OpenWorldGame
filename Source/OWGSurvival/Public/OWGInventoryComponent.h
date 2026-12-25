#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OWGTypes.h"
#include "Templates/Function.h"
#include "OWGInventoryComponent.generated.h"

enum class EOWGToolType : uint8;
struct FOWGItemRow;

/** Inventar eines Charakters. Nur der Server aendert es, nur der Besitzer bekommt es zu sehen. */
UCLASS()
class OWGSURVIVAL_API UOWGInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxSlots = 32;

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

	/** Nur Server. Entfernt alles oder, wenn etwas fehlt, nichts. */
	bool RemoveItems(const TMap<FName, int32>& Items);
	/** Nur Server. Tauscht Zutaten gegen ein Ergebnis. Bei Mangel oder vollem Inventar aendert sich nichts. */
	bool Exchange(const TMap<FName, int32>& Remove, FName AddedItem, int32 AddedCount);

	/** Nur Server. Verschiebt Gegenstaende samt Haltbarkeit. Passt nicht alles, aendert sich nichts. */
	static bool Move(TArray<FOWGItemStack>& From, TArray<FOWGItemStack>& To, FName Item, int32 Count);
	/** Nur Server. Laesst Zeit vergehen, Verdorbenes wird zu Kompost. true, wenn etwas verdorben ist. */
	static bool Spoil(TArray<FOWGItemStack>& Target, int32 Seconds);
	TArray<FOWGItemStack>& GetMutableStacks() { return Stacks; }

	/** Groesster Wert ueber alle Gegenstaende, mindestens 0. Getragen wird automatisch das Beste. */
	int32 GetBest(TFunctionRef<int32(const FOWGItemRow&)> GetValue) const;
	int32 GetToolPower(EOWGToolType ToolType) const;

private:
	/** SpoilIn < 0: frische Ware nach Items.json */
	static bool AddToStacks(TArray<FOWGItemStack>& Target, FName Item, int32 Count, int32 SpoilIn);

	UPROPERTY(Replicated)
	TArray<FOWGItemStack> Stacks;
};
