#pragma once

#include "CoreMinimal.h"

struct FOWGBiomeRow;

/** Wetter an einem Ort. Alle Werte von 0 bis 1. */
struct FOWGWeather
{
	float Clouds = 0.f;
	/** Regen oder, bei bSnow, Schneefall */
	float Rain = 0.f;
	bool bSnow = false;
	float Storm = 0.f;
	float Wind = 0.f;
	float Fog = 0.f;
	float Sand = 0.f;

	OWGWORLD_API const TCHAR* GetName() const;
};

/**
 * Das Wetter zieht als Fronten ueber die Karte. Es folgt allein aus Weltcode, Weltzeit und Ort:
 * Server und Client rechnen es getrennt und kommen zum selben Ergebnis, uebertragen wird nichts.
 */
namespace OWGWeather
{
	/** Season: 0 Fruehling, 1 Sommer, 2 Herbst, 3 Winter */
	OWGWORLD_API float GetAirTemperature(const FOWGBiomeRow& Biome, int32 Season, bool bNight);
	OWGWORLD_API FOWGWeather Get(uint32 Seed, double WorldTime, const FVector& Location, const FOWGBiomeRow& Biome, int32 Season, float Hour);
	OWGWORLD_API uint32 MakeSeed(const FString& WorldCode);

	/** Glattes Zufallsfeld von 0 bis 1, auf lange Sicht gleichmaessig verteilt */
	OWGWORLD_API double Noise(uint32 Seed, double X, double Y, double Time);
}
