#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OWGWorldDatabase.h"
#include "OWGGameMode.generated.h"

class AOWGCharacter;
class AOWGPlayerController;
class AOWGResourceNode;

/** Existiert nur auf dem Server und trifft dort alle Entscheidungen: Anmeldung, Charaktere, Abbau, Speichern. */
UCLASS()
class OPENWORLDGAME_API AOWGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOWGGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	// Anfragen von Clients. Alle Werte sind ungeprueft.
	void Authenticate(AOWGPlayerController* Player, const FString& Key);
	void CreateCharacter(AOWGPlayerController* Player, const FString& Name, FName Epoch, bool bFemale);
	void SelectCharacter(AOWGPlayerController* Player, const FGuid& CharacterId);
	void Interact(AOWGCharacter* Character);

	void SavePlayer(AOWGPlayerController* Player);

private:
	/** false im Verbindungsmenue des Clients: Dort gibt es keine Welt und keine Datenbank. */
	bool IsHostingWorld() const;
	void ShutdownWithError(const FString& Reason);
	void SendCharacters(AOWGPlayerController* Player, const FString& Message = FString());
	void UpdateRecord(AOWGPlayerController* Player);
	void SaveAllPlayers();

	void SpawnResourceNodes();
	AOWGResourceNode* FindNodeInReach(const AOWGCharacter* Character) const;
	void ScheduleRespawn(AOWGResourceNode* Node, float Seconds);
	void RespawnNode(AOWGResourceNode* Node);

	FOWGWorldDatabase Database;
	FTimerHandle AutosaveTimer;
	int32 SpawnCount = 0;
};
