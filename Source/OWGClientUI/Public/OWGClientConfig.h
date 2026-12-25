#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "OWGClientConfig.generated.h"

/** Einstellungen des Clients aus DefaultGame.ini */
UCLASS(Config = Game, DefaultConfig)
class UOWGClientConfig : public UObject
{
	GENERATED_BODY()

public:
	/** Adresse der Serverliste, siehe Docs/SERVERLISTE.md */
	UPROPERTY(Config)
	FString ServerListUrl;

	/** Startparameter -OWGServerListUrl= hat Vorrang. */
	static FString GetServerListUrl();
};
