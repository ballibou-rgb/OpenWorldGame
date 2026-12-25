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

UENUM()
enum class EOWGPvpMode : uint8
{
	Off,   // Spieler koennen sich nie verletzen
	War,   // nur Gruppen, die miteinander im Krieg sind
	Always // jeder gegen jeden, ausser Verbuendeten und der eigenen Gruppe
};

/** Einstellungen einer Server-Instanz: Standard aus DefaultGame.ini, Startparameter haben Vorrang. */
UCLASS(Config = Game, DefaultConfig)
class OWGCORE_API UOWGServerConfig : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(Config)
	EOWGEpochMode EpochMode = EOWGEpochMode::Mixed;

	/** ID aus Epochs.json. Nur im Modus Fixed von Bedeutung. */
	UPROPERTY(Config)
	FName FixedEpoch = TEXT("Roman");

	UPROPERTY(Config)
	int32 MaxPlayers = 16;

	/** Ertrag beim Abbauen, 1 = normal. */
	UPROPERTY(Config)
	float ResourceMultiplier = 1.f;

	UPROPERTY(Config)
	EOWGPvpMode PvpMode = EOWGPvpMode::War;

	/** Echte Minuten fuer einen Spieltag */
	UPROPERTY(Config)
	float DayMinutes = 40.f;

	UPROPERTY(Config)
	int32 DaysPerSeason = 7;

	UPROPERTY(Config)
	float AutosaveSeconds = 60.f;

	/** Jede Instanz braucht eine eigene Welt, sonst schreiben zwei Server in dieselbe Datei. */
	UPROPERTY(Config)
	FString WorldName = TEXT("World");

	/** Leer = Saved/Worlds */
	UPROPERTY(Config)
	FString SaveDir;

	/** Uebernimmt die Startparameter und prueft alle Werte. Bei false steht der Grund in OutError. */
	bool ApplyCommandLine(FString& OutError);

	bool IsEpochAllowed(FName Epoch) const;
	FString GetDatabasePath() const;
};
