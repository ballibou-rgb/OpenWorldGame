#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "OWGServerConfig.generated.h"

UENUM()
enum class EOWGEpochMode : uint8
{
	Fixed, // alle Spieler in derselben Epoche
	Mixed  // alle Epochen auf derselben Karte
};

/** Einstellungen einer Server-Instanz: Standard aus DefaultGame.ini, Startparameter haben Vorrang. */
UCLASS(Config = Game, DefaultConfig)
class OWGCORE_API UOWGServerConfig : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config)
	EOWGEpochMode EpochMode = EOWGEpochMode::Mixed;

	/** Nur im Modus Fixed von Bedeutung. */
	UPROPERTY(Config)
	FName FixedEpoch = TEXT("Epoch.Roman");

	UPROPERTY(Config)
	int32 MaxPlayers = 16;

	/** Uebernimmt die Startparameter und prueft alle Werte. Bei false steht der Grund in OutError. */
	bool ApplyCommandLine(FString& OutError);
};
