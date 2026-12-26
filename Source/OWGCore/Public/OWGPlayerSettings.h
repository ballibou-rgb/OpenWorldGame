#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "OWGPlayerSettings.generated.h"

/** Persoenliche Einstellungen des Spielers. Aufloesung und Grafikstufen verwaltet Unreal selbst in UGameUserSettings. */
UCLASS(Config = GameUserSettings)
class OWGCORE_API UOWGPlayerSettings : public UObject
{
	GENERATED_BODY()

public:
	static UOWGPlayerSettings& Get();

	/** Lautstaerken von 0 bis 1. Bis es Ton im Spiel gibt, wirkt nur die Gesamtlautstaerke. */
	UPROPERTY(Config)
	float MasterVolume = 1.f;

	UPROPERTY(Config)
	float MusicVolume = 0.7f;

	UPROPERTY(Config)
	float EffectsVolume = 1.f;

	UPROPERTY(Config)
	float AmbienceVolume = 0.8f;

	UPROPERTY(Config)
	float InterfaceVolume = 0.8f;

	/** 1 = normal */
	UPROPERTY(Config)
	float MouseSensitivity = 1.f;

	UPROPERTY(Config)
	bool bInvertMouseY = false;

	/** Bildrate, Ping und Serverleistung oben links (F10) */
	UPROPERTY(Config)
	bool bShowStats = false;

	/** Abstand der Kamera in cm, Mausrad */
	UPROPERTY(Config)
	float CameraDistance = 400.f;

	/** Schnellleisten, ein Eintrag je Charakter. Aufbau siehe OWGHotbar.cpp */
	UPROPERTY(Config)
	TArray<FString> Hotbars;

	/** Sichtfeld in Grad */
	UPROPERTY(Config)
	float FieldOfView = 90.f;
};
