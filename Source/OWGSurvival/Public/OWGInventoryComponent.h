#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OWGTypes.h"
#include "OWGInventoryComponent.generated.h"

enum class EOWGToolType : uint8;

/** Inventar eines Charakters. Nur der Server aendert es, nur der Besitzer bekommt es zu sehen. */
UCLASS()
class OWGSURVIVAL_API UOWGInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxSlots = 24;

	UOWGInventoryComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const TArray<FOWGItemStack>& GetStacks() const { return Stacks; }

	/** Nur Server */
	void SetStacks(const TArray<FOWGItemStack>& NewStacks);

	/** Nur Server. Fuegt alles hinzu oder, wenn der Platz nicht reicht, nichts. */
	bool AddItem(FName Item, int32 Count);

	/** Schaden des besten Werkzeugs dieser Art, 0 wenn keins vorhanden ist */
	int32 GetToolPower(EOWGToolType ToolType) const;

private:
	UPROPERTY(Replicated)
	TArray<FOWGItemStack> Stacks;
};
