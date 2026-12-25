#include "OWGWeather.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGWorldGenerator.h"

namespace
{
	uint32 Mix(uint32 Value)
	{
		Value ^= Value >> 16;
		Value *= 0x7feb352du;
		Value ^= Value >> 15;
		Value *= 0x846ca68bu;
		return Value ^ (Value >> 16);
	}

	double Corner(uint32 Seed, int32 X, int32 Y, int32 Z)
	{
		return Mix(Seed ^ Mix(uint32(X) * 73856093u ^ Mix(uint32(Y) * 19349663u ^ Mix(uint32(Z) * 83492791u)))) / 4294967295.0;
	}

	double Smooth(double Value)
	{
		return Value * Value * (3.0 - 2.0 * Value);
	}

	/** 0 unterhalb der Schwelle, danach gleichmaessig bis 1 */
	float Above(double Value, double Threshold)
	{
		return float(FMath::Clamp((Value - Threshold) / FMath::Max(0.001, 1.0 - Threshold), 0.0, 1.0));
	}
}

double OWGWeather::Noise(uint32 Seed, double X, double Y, double Time)
{
	const int32 X0 = FMath::FloorToInt32(X);
	const int32 Y0 = FMath::FloorToInt32(Y);
	const int32 Z0 = FMath::FloorToInt32(Time);
	const double FracX = Smooth(X - X0);
	const double FracY = Smooth(Y - Y0);
	const double FracZ = Smooth(Time - Z0);
	double Sum = 0.0;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const int32 DX = Index & 1;
		const int32 DY = (Index >> 1) & 1;
		const int32 DZ = Index >> 2;
		const double Weight = (DX ? FracX : 1.0 - FracX) * (DY ? FracY : 1.0 - FracY) * (DZ ? FracZ : 1.0 - FracZ);
		Sum += Weight * Corner(Seed, X0 + DX, Y0 + DY, Z0 + DZ);
	}
	// Gemittelte Zufallszahlen haeufen sich um 0.5. Diese Kurve zieht sie wieder ungefaehr gleichmaessig auseinander.
	return 1.0 / (1.0 + FMath::Exp(-(Sum - 0.5) * 9.0));
}

uint32 OWGWeather::MakeSeed(const FString& WorldCode)
{
	return uint32(FOWGWorldRandom(WorldCode + TEXT("/Wetter")).Next(MAX_int32));
}

float OWGWeather::GetAirTemperature(const FOWGBiomeRow& Biome, int32 Season, bool bNight)
{
	const float SeasonOffsets[] = { OWGSettings::Get(TEXT("SeasonSpring")), OWGSettings::Get(TEXT("SeasonSummer")),
		OWGSettings::Get(TEXT("SeasonAutumn")), OWGSettings::Get(TEXT("SeasonWinter")) };
	return Biome.Temperature + SeasonOffsets[Season & 3] + (bNight ? OWGSettings::Get(TEXT("NightTemperature")) : 0.f);
}

FOWGWeather OWGWeather::Get(uint32 Seed, double WorldTime, const FVector& Location, const FOWGBiomeRow& Biome, int32 Season, float Hour)
{
	constexpr double FrontSize = 90000.0; // 900 m
	const double Time = WorldTime / (FMath::Max(1.f, OWGSettings::Get(TEXT("WeatherMinutes"))) * 60.0);
	// Fronten ziehen mit dem Westwind.
	const double X = Location.X / FrontSize - Time * 0.6;
	const double Y = Location.Y / FrontSize;

	const float SeasonRain[] = { OWGSettings::Get(TEXT("RainSpring")), OWGSettings::Get(TEXT("RainSummer")),
		OWGSettings::Get(TEXT("RainAutumn")), OWGSettings::Get(TEXT("RainWinter")) };
	const double RainShare = FMath::Clamp(double(Biome.Rainfall * SeasonRain[Season & 3]), 0.0, 0.95);
	const double Front = Noise(Seed, X, Y, Time);
	const float Temperature = GetAirTemperature(Biome, Season, Hour < 6.f || Hour > 20.f);

	FOWGWeather Weather;
	Weather.Rain = Above(Front, 1.0 - RainShare);
	// Bewoelkt wird es schon, bevor es regnet.
	Weather.Clouds = Above(Front, FMath::Max(0.0, 0.8 - RainShare));
	Weather.Clouds = FMath::Max(Weather.Clouds, FMath::Min(1.f, Weather.Rain * 3.f));
	Weather.bSnow = Temperature <= 0.f;
	Weather.Wind = float(Noise(Seed + 1, X * 1.5, Y * 1.5, Time * 1.5));

	// Gewitter braucht starken Regen und Waerme.
	if (!Weather.bSnow && Temperature > 10.f)
	{
		Weather.Storm = Above(Weather.Rain * (0.6 + 0.4 * Weather.Wind), 0.68);
	}
	Weather.Wind = FMath::Max(Weather.Wind, Weather.Storm);
	if (Weather.Rain <= 0.f)
	{
		const bool bMorning = Hour > 3.f && Hour < 9.f;
		Weather.Fog = Above(Noise(Seed + 2, X, Y, Time), 1.0 - FMath::Clamp(double(Biome.FogShare * (bMorning ? 2.5f : 0.5f)), 0.0, 0.95));
		Weather.Sand = Above(Weather.Wind, 1.0 - FMath::Clamp(double(Biome.SandstormShare), 0.0, 0.95));
	}
	return Weather;
}

const TCHAR* FOWGWeather::GetName() const
{
	if (Storm > 0.f)
	{
		return TEXT("Gewitter");
	}
	if (Rain > 0.f)
	{
		return bSnow ? (Rain > 0.6f ? TEXT("Schneesturm") : TEXT("Schneefall")) : Rain > 0.6f ? TEXT("Starkregen") : TEXT("Regen");
	}
	if (Sand > 0.2f)
	{
		return TEXT("Sandsturm");
	}
	if (Fog > 0.2f)
	{
		return TEXT("Nebel");
	}
	return Clouds > 0.5f ? TEXT("Bewölkt") : TEXT("Klar");
}
