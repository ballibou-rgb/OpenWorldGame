#include "OWGPlayerController.h"

#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "OWGGameMode.h"

namespace
{
	/** Schluessel des Spielers: Startparameter, sonst Datei, sonst wird einmalig einer erzeugt. */
	FString LoadOrCreateKey()
	{
		FString Key;
		if (FParse::Value(FCommandLine::Get(), TEXT("OWGKey="), Key))
		{
			return Key;
		}

		const FString Path = FPaths::ProjectSavedDir() / TEXT("OWGKey.txt");
		if (!FFileHelper::LoadFileToString(Key, *Path))
		{
			Key = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
			FFileHelper::SaveStringToFile(Key, *Path);
		}
		return Key.TrimStartAndEnd();
	}
}

void AOWGPlayerController::ClientRequestKey_Implementation()
{
	ServerAuthenticate(LoadOrCreateKey());
}

void AOWGPlayerController::ClientShowCharacters_Implementation(
	const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message)
{
	OnShowCharacters.Broadcast(Characters, Epochs, Message);
}

void AOWGPlayerController::ClientNotify_Implementation(const FString& Message)
{
	OnNotify.Broadcast(Message);
}

void AOWGPlayerController::ServerAuthenticate_Implementation(const FString& Key)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Authenticate(this, Key);
}

void AOWGPlayerController::ServerCreateCharacter_Implementation(const FString& Name, FName Epoch, bool bFemale)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->CreateCharacter(this, Name, Epoch, bFemale);
}

void AOWGPlayerController::ServerSelectCharacter_Implementation(FGuid CharacterId)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SelectCharacter(this, CharacterId);
}

void AOWGPlayerController::AcknowledgePossession(APawn* P)
{
	Super::AcknowledgePossession(P);
	if (P && IsLocalController())
	{
		OnEnterWorld.Broadcast();
	}
}

void AOWGPlayerController::PawnLeavingGame()
{
	// Letzte Gelegenheit zum Speichern: Super zerstoert die Figur samt Inventar.
	if (AOWGGameMode* GameMode = GetWorld()->GetAuthGameMode<AOWGGameMode>())
	{
		GameMode->SavePlayer(this);
	}
	Super::PawnLeavingGame();
}
