#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "OWGTypes.h"
#include "OWGPlayerController.generated.h"

/**
 * Leitung zwischen einem Client und dem Server: Anmeldung, Charakterwahl, Meldungen.
 * Alle Regeln prueft AOWGGameMode, die Oberflaeche haengt sich an die Events.
 */
UCLASS()
class OPENWORLDGAME_API AOWGPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	// --- Server -> Client
	UFUNCTION(Client, Reliable)
	void ClientRequestKey();

	UFUNCTION(Client, Reliable)
	void ClientShowCharacters(const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message);

	UFUNCTION(Client, Reliable)
	void ClientNotify(const FString& Message);

	// --- Client -> Server
	UFUNCTION(Server, Reliable)
	void ServerAuthenticate(const FString& Key);

	UFUNCTION(Server, Reliable)
	void ServerCreateCharacter(const FString& Name, FName Epoch, bool bFemale);

	UFUNCTION(Server, Reliable)
	void ServerSelectCharacter(FGuid CharacterId);

	// --- Events fuer die Oberflaeche, nur auf dem Client
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnShowCharacters, const TArray<FOWGCharacterSummary>&, const TArray<FName>&, const FString&);
	FOnShowCharacters OnShowCharacters;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnNotify, const FString&);
	FOnNotify OnNotify;

	FSimpleMulticastDelegate OnEnterWorld;

	virtual void AcknowledgePossession(APawn* P) override;
	virtual void PawnLeavingGame() override;

	// --- Nur Server
	/** Leer, solange der Spieler nicht angemeldet ist */
	FString Account;

	/** Gesetzt, sobald ein Charakter gewaehlt ist */
	TOptional<FOWGCharacterRecord> ActiveCharacter;
};
