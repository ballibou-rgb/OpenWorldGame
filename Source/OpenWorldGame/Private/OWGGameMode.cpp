#include "OWGGameMode.h"

#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "OWGCharacter.h"
#include "OWGLog.h"
#include "OWGServerConfig.h"
#include "OWGTestArena.h"

AOWGGameMode::AOWGGameMode()
{
	DefaultPawnClass = AOWGCharacter::StaticClass();
}

void AOWGGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UOWGServerConfig* ServerConfig = GetMutableDefault<UOWGServerConfig>();
	FString ConfigError;
	if (!ServerConfig->ApplyCommandLine(ConfigError))
	{
		UE_LOG(LogOWG, Error, TEXT("Server-Konfiguration ungueltig: %s"), *ConfigError);
		if (IsRunningDedicatedServer())
		{
			// Lieber gar nicht starten als mit falschen Regeln.
			FPlatformMisc::RequestExitWithStatus(false, 1);
		}
		return;
	}

	GameSession->MaxPlayers = ServerConfig->MaxPlayers;

	const bool bFixed = ServerConfig->EpochMode == EOWGEpochMode::Fixed;
	UE_LOG(LogOWG, Display, TEXT("Server-Konfiguration: Epochen=%s, MaxSpieler=%d"),
		bFixed ? *ServerConfig->FixedEpoch.ToString() : TEXT("Gemischt"), ServerConfig->MaxPlayers);
}

void AOWGGameMode::StartPlay()
{
	GetWorld()->SpawnActor<AOWGTestArena>();
	Super::StartPlay();
	UE_LOG(LogOWG, Display, TEXT("Welt bereit"));
}

void AOWGGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	UE_LOG(LogOWG, Display, TEXT("Spieler verbunden: %s (%d online)"), *GetNameSafe(NewPlayer), GetNumPlayers());
}

void AOWGGameMode::Logout(AController* Exiting)
{
	UE_LOG(LogOWG, Display, TEXT("Spieler getrennt: %s"), *GetNameSafe(Exiting));
	Super::Logout(Exiting);
}

APawn* AOWGGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	// Der goldene Winkel verteilt beliebig viele Spieler ohne Ueberlappung auf einem Ring.
	constexpr float RingRadius = 800.f;
	constexpr float GoldenAngle = 137.508f;
	const FRotator Direction(0.f, SpawnCount++ * GoldenAngle, 0.f);
	const FVector Location = Direction.Vector() * RingRadius + FVector(0.f, 0.f, 150.f);
	return SpawnDefaultPawnAtTransform(NewPlayer, FTransform(Location));
}
