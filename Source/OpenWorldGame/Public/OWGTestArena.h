#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGTestArena.generated.h"

/** Vorlaeufiger Testboden mit Licht, bis die echte Karte existiert. Wird vom Server erzeugt und repliziert. */
UCLASS()
class OPENWORLDGAME_API AOWGTestArena : public AActor
{
	GENERATED_BODY()

public:
	AOWGTestArena();
};
