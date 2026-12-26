#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "OWGTypes.h"
#include "OWGWeather.h"
#include "OWGGameState.generated.h"

enum class EOWGSeason : uint8
{
	Spring,
	Summer,
	Autumn,
	Winter
};

/** Was alle Spieler ueber die Welt wissen: Uhrzeit, Jahreszeit, Gruppen und Diplomatie. */
UCLASS()
class OPENWORLDGAME_API AOWGGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Vergangene Sekunden dieser Welt ueber alle Neustarts hinweg */
	double GetWorldTime() const;
	/** 0 bis 24 */
	float GetHour() const;
	int32 GetDay() const;
	EOWGSeason GetSeason() const;
	bool IsNight() const;

	uint32 GetWeatherSeed() const { return WeatherSeed; }
	FOWGWeather GetWeather(const FVector& Location) const;

	/** Zeigt allen einen Blitzeinschlag. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastLightning(FVector Location);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnLightning, const FVector&);
	FOnLightning OnLightning;

	const FOWGGroup* FindGroup(const FGuid& Id) const;
	const FOWGRelationEntry* FindRelation(const FGuid& First, const FGuid& Second) const;
	EOWGRelation GetRelation(const FGuid& First, const FGuid& Second) const;
	/** true erst nach Ablauf der Vorlaufzeit */
	bool IsAtWar(const FGuid& First, const FGuid& Second) const;

	/** Nur Server: erzeugt die Karte und teilt den Clients Code und Groesse mit. */
	void SetWorld(const FString& Code, int32 Side);
	const FString& GetWorldCode() const { return WorldCode; }

	// --- Setzt nur der Server
	UPROPERTY(Replicated)
	double TimeOffset = 0.0;

	UPROPERTY(Replicated)
	float DaySeconds = 2400.f;

	UPROPERTY(Replicated)
	int32 DaysPerSeason = 7;

	UPROPERTY(Replicated)
	TArray<FOWGGroup> Groups;

	UPROPERTY(Replicated)
	TArray<FOWGRelationEntry> Relations;

	/** Nachricht des Betreibers an alle Spieler, leer = keine */
	UPROPERTY(Replicated)
	FString ServerMessage;

	/** 0 am Anfang, 1 nach dem ersten Prunkbau. Oeffnet die hoechsten Rezepte. */
	UPROPERTY(Replicated)
	int32 Era = 0;

	/** Wie oft der Server gerade pro Sekunde rechnet. Weniger als NetServerMaxTickRate heisst: ueberlastet. */
	UPROPERTY(Replicated)
	int32 ServerTicks = 0;

private:
	UFUNCTION()
	void OnRep_WorldCode();

	UPROPERTY(ReplicatedUsing = OnRep_WorldCode)
	FString WorldCode;

	/** Kacheln je Seite. Kommt zusammen mit dem Code an. */
	UPROPERTY(Replicated)
	int32 WorldSide = 0;

	uint32 WeatherSeed = 0;
};
