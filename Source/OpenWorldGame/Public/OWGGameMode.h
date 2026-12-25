#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OWGGameMode.generated.h"

/** Existiert nur auf dem Server: Konfiguration, Anmeldung und Spawn der Spieler. */
UCLASS()
class OPENWORLDGAME_API AOWGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOWGGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

private:
	int32 SpawnCount = 0;
};
