#pragma once

#include "CoreMinimal.h"
#include "GenericPlatform/GenericWindow.h"
#include "Widgets/SCompoundWidget.h"

class SBox;
class SVerticalBox;

/** Grafik, Ton und Steuerung. Grafik gilt erst nach "Übernehmen", alles andere sofort. */
class SOWGSettingsMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGSettingsMenu) {}
		/** Ton oder Sichtfeld wurden geaendert. */
		SLATE_EVENT(FSimpleDelegate, OnChanged)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Speichert und verwirft nicht uebernommene Grafikwerte. */
	FReply Close();

private:
	FReply ShowGraphics();
	FReply ShowSound();
	FReply ShowControls();
	FReply DetectGraphics();
	FReply ApplyGraphics();
	FReply KeepDisplay();
	FReply RevertDisplay();
	EActiveTimerReturnType HandleRevertTimer(double CurrentTime, float DeltaTime);

	/** Ueberschrift, Pfeile und aktueller Wert. Step bekommt -1 oder +1. */
	void AddChoice(const TSharedRef<SVerticalBox>& Box, const FString& Label, TFunction<FString()> GetText, TFunction<void(int32)> Step);
	/** Schieberegler fuer einen Wert zwischen Min und Max */
	void AddSlider(const TSharedRef<SVerticalBox>& Box, const FString& Label, float Min, float Max, const FString& Unit,
		TFunction<float()> GetValue, TFunction<void(float)> SetValue);
	/** Regler fuer eine Einstellung, die sofort gilt */
	void AddPlayerSlider(const TSharedRef<SVerticalBox>& Box, const FString& Label, float Min, float Max, float Scale, const FString& Unit, float& Value);

	FSimpleDelegate OnChanged;
	FSimpleDelegate OnClose;
	TSharedPtr<SBox> Content;
	TArray<FIntPoint> Resolutions;
	/** Anzeige vor dem Uebernehmen. Bestaetigt niemand die neue, kommt sie zurueck. */
	FIntPoint OldResolution = FIntPoint::ZeroValue;
	EWindowMode::Type OldMode = EWindowMode::WindowedFullscreen;
	bool bConfirming = false;
	double RevertTime = 0.0;
};
