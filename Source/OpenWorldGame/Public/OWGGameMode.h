#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "OWGWorldDatabase.h"
#include "OWGGameMode.generated.h"

class AOWGAnimal;
class AOWGBuilding;
class AOWGCharacter;
class AOWGGameState;
class AOWGPlayerController;
class AOWGPlayerState;
class AOWGResourceNode;
enum class EOWGQuestType : uint8;

/**
 * Existiert nur auf dem Server und trifft dort alle Entscheidungen.
 * OWGGameMode.cpp: Start, Anmeldung, Speichern. OWGGameMode_World.cpp: Umwelt, Abbau, Bauen, Tiere, Kampf.
 * OWGGameMode_Society.cpp: Aufgaben, Wissen, Handel, Gruppen, Diplomatie.
 */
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
	void Interact(AOWGCharacter* Character, FName SelectedItem);
	void UseItem(AOWGPlayerController* Player, FName Item);
	void Craft(AOWGPlayerController* Player, FName RecipeId);
	void Build(AOWGPlayerController* Player, FName BuildableId, uint8 Rotation);
	void Dismount(AOWGPlayerController* Player);
	void MoveStorage(AOWGPlayerController* Player, FName Item, bool bStore);
	void Demolish(AOWGPlayerController* Player);
	void GiveItem(AOWGPlayerController* Player, AOWGPlayerState* Target, FName Item);
	void Teach(AOWGPlayerController* Player, AOWGPlayerState* Target);
	void CreateGroup(AOWGPlayerController* Player, const FString& Name);
	void Invite(AOWGPlayerController* Player, AOWGPlayerState* Target);
	void AcceptInvite(AOWGPlayerController* Player);
	void LeaveGroup(AOWGPlayerController* Player);
	void ProposeRelation(AOWGPlayerController* Player, const FGuid& OtherGroup, EOWGRelation Relation);

	void DamagePlayer(AOWGCharacter* Character, float Damage);
	void SavePlayer(AOWGPlayerController* Player);

private:
	// --- Start und Speichern
	/** false im Verbindungsmenue des Clients: Dort gibt es keine Welt und keine Datenbank. */
	bool IsHostingWorld() const;
	void ShutdownWithError(const FString& Reason);
	void StartWorld();
	void SendCharacters(AOWGPlayerController* Player, const FString& Message = FString());
	void UpdateRecord(AOWGPlayerController* Player);
	void SaveAll();
	/** Speichert den Spieler zusammen mit einer Aenderung an der Welt: entweder beides oder nichts. */
	void SaveWith(AOWGPlayerController* Player, TFunctionRef<bool()> SaveWorldChange);
	/** Figur eines Spielers, der gerade handeln darf, sonst nullptr. Bremst zugleich zu schnelle Anfragen. */
	AOWGCharacter* GetActingCharacter(AOWGPlayerController* Player) const;
	AOWGGameState* GetWorldState() const;

	// --- Welt
	void SpawnResourceNodes();
	void SpawnBuildings();
	void SpawnAnimals();
	AOWGBuilding* SpawnBuilding(const FOWGBuildingRecord& Record);
	AOWGAnimal* SpawnAnimal(FName Type, const FVector& Home);
	void RespawnAnimal(FName Type, FVector Home);
	void ScheduleAnimalRespawn(const AOWGAnimal* Animal);
	void ScheduleRespawn(AOWGResourceNode* Node, float Seconds);
	void RespawnNode(AOWGResourceNode* Node);
	FVector GetStartLocation(FName Epoch) const;

	void TickSurvival();
	void TickBuildings();
	/** Laesst Essen in Inventaren und Lagern altern. */
	void TickSpoilage();
	void UpdateMoveSpeed(AOWGCharacter* Character) const;
	float GetFeltTemperature(const AOWGCharacter* Character) const;
	bool IsUnderRoof(const AOWGCharacter* Character) const;
	bool IsBuildingNear(const FVector& Location, double Distance, TFunctionRef<bool(const AOWGBuilding&)> Filter) const;
	void KillPlayer(AOWGPlayerController* Player, AOWGCharacter* Character);

	AActor* FindTarget(const AOWGCharacter* Character) const;
	void HarvestNode(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGResourceNode* Node);
	void InteractWithBuilding(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item);
	void InteractWithField(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Field, FName Item);
	void InteractWithAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item);
	void AttackBuilding(AOWGPlayerController* Player, AOWGBuilding* Building, int32 Damage);
	void MountAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal);
	void MountBoat(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Boat);
	AOWGAnimal* SpawnTamedAnimal(const FOWGTamedAnimalRecord& Record);
	void ShowStorage(AOWGPlayerController* Player, const AOWGCharacter* Character, const AOWGBuilding* Storage) const;
	void RemoveBuilding(AOWGBuilding* Building);
	/** Ertrag nach dem Ressourcen-Multiplikator des Servers */
	int32 ScaleYield(float Count) const;

	// --- Gesellschaft
	FGuid GetGroupOf(const FGuid& CharacterId) const;
	/** Derselbe Charakter, dieselbe Gruppe oder verbuendet */
	bool AreFriends(const FGuid& First, const FGuid& Second) const;
	/** Nach den PvP-Regeln des Servers */
	bool CanHarm(const FGuid& Attacker, const FGuid& Victim) const;
	void AddProgress(AOWGPlayerController* Player, EOWGQuestType Type, FName Target, int32 Count);
	void SetGroup(AOWGPlayerController* Player, const FGuid& Group);
	void NotifyGroup(const FGuid& Group, const FString& Message);
	/** Spieler hinter Target, wenn er im Spiel und nah genug ist */
	AOWGPlayerController* FindNearbyPlayer(const AOWGCharacter* Character, const AOWGPlayerState* Target) const;

	FOWGWorldDatabase Database;
	FTimerHandle AutosaveTimer;
	FTimerHandle SurvivalTimer;
	FTimerHandle BuildingTimer;
	FTimerHandle SpoilageTimer;

	UPROPERTY()
	TArray<TObjectPtr<AOWGBuilding>> Buildings;

	/** Charakter -> Gruppe, auch fuer Spieler, die offline sind */
	TMap<FGuid, FGuid> Memberships;
};
