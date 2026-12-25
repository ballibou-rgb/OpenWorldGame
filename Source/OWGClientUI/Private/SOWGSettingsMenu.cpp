#include "SOWGSettingsMenu.h"

#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformTime.h"
#include "Kismet/KismetSystemLibrary.h"
#include "OWGPlayerSettings.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace OWGSlate;

namespace
{
	constexpr float RevertSeconds = 15.f;
	constexpr float LabelWidth = 300.f;
	constexpr float ValueWidth = 320.f;

	UGameUserSettings& Graphics()
	{
		return *UGameUserSettings::GetGameUserSettings();
	}

	/** Index um Step weiter, am Ende wieder von vorn */
	int32 Cycle(int32 Index, int32 Step, int32 Count)
	{
		return (Index + Step + Count) % Count;
	}

	FString GetQualityName(int32 Level)
	{
		static const TCHAR* Names[] = { TEXT("Niedrig"), TEXT("Mittel"), TEXT("Hoch"), TEXT("Episch"), TEXT("Kino") };
		return Level >= 0 && Level < int32(UE_ARRAY_COUNT(Names)) ? Names[Level] : TEXT("Eigene Auswahl");
	}

	const TCHAR* GetWindowModeName(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen: return TEXT("Vollbild (exklusiv)");
		case EWindowMode::Windowed: return TEXT("Fenster");
		default: return TEXT("Vollbild (randlos)");
		}
	}

	TArray<FIntPoint> FindResolutions()
	{
		TArray<FIntPoint> Found;
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(Found);
		const FIntPoint Desktop = Graphics().GetDesktopResolution();
		// Nicht jeder Linux-Treiber meldet seine Aufloesungen, deshalb die ueblichen dazunehmen.
		for (const FIntPoint& Common : { FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3840, 2160) })
		{
			if (Common.X <= Desktop.X && Common.Y <= Desktop.Y)
			{
				Found.AddUnique(Common);
			}
		}
		Found.AddUnique(Graphics().GetScreenResolution());
		if (Desktop.X > 0 && Desktop.Y > 0)
		{
			Found.AddUnique(Desktop);
		}
		Found.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
		return Found;
	}

	struct FQualityOption
	{
		const TCHAR* Label;
		int32 (UGameUserSettings::*Get)() const;
		void (UGameUserSettings::*Set)(int32);
	};

	const FQualityOption QualityOptions[] =
	{
		{ TEXT("Sichtweite"), &UGameUserSettings::GetViewDistanceQuality, &UGameUserSettings::SetViewDistanceQuality },
		{ TEXT("Texturen"), &UGameUserSettings::GetTextureQuality, &UGameUserSettings::SetTextureQuality },
		{ TEXT("Schatten"), &UGameUserSettings::GetShadowQuality, &UGameUserSettings::SetShadowQuality },
		{ TEXT("Beleuchtung"), &UGameUserSettings::GetGlobalIlluminationQuality, &UGameUserSettings::SetGlobalIlluminationQuality },
		{ TEXT("Spiegelungen"), &UGameUserSettings::GetReflectionQuality, &UGameUserSettings::SetReflectionQuality },
		{ TEXT("Shader"), &UGameUserSettings::GetShadingQuality, &UGameUserSettings::SetShadingQuality },
		{ TEXT("Gras und Pflanzen"), &UGameUserSettings::GetFoliageQuality, &UGameUserSettings::SetFoliageQuality },
		{ TEXT("Effekte"), &UGameUserSettings::GetVisualEffectQuality, &UGameUserSettings::SetVisualEffectQuality },
		{ TEXT("Kantenglättung"), &UGameUserSettings::GetAntiAliasingQuality, &UGameUserSettings::SetAntiAliasingQuality },
		{ TEXT("Nachbearbeitung"), &UGameUserSettings::GetPostProcessingQuality, &UGameUserSettings::SetPostProcessingQuality },
	};

	/** Gesamtstufe, wenn alle Einzelwerte gleich sind, sonst -1. Unreal vergleicht dabei auch Werte, die hier niemand sieht. */
	int32 GetOverallQuality()
	{
		const int32 First = (Graphics().*QualityOptions[0].Get)();
		for (const FQualityOption& Option : QualityOptions)
		{
			if ((Graphics().*Option.Get)() != First)
			{
				return INDEX_NONE;
			}
		}
		return First;
	}
}

void SOWGSettingsMenu::Construct(const FArguments& InArgs)
{
	OnChanged = InArgs._OnChanged;
	OnClose = InArgs._OnClose;
	Resolutions = FindResolutions();
	OldResolution = Graphics().GetScreenResolution();
	OldMode = Graphics().GetFullscreenMode();

	const TSharedRef<SHorizontalBox> Tabs = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(3.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::ShowGraphics)[MakeText(TEXT("Grafik"), 16)]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(3.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::ShowSound)[MakeText(TEXT("Ton"), 16)]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(3.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::ShowControls)[MakeText(TEXT("Steuerung und Sicht"), 16)]
		];

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Einstellungen"), 24));
	AddRow(Box, Tabs);
	AddRow(Box, SAssignNew(Content, SBox).WidthOverride(760.f).HeightOverride(560.f));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::Close)[MakeText(TEXT("Zurück"), 16)]);

	ChildSlot
	[
		MakeWindow(Box)
	];
	ShowGraphics();
}

FReply SOWGSettingsMenu::ShowGraphics()
{
	// Solange die neue Anzeige nicht bestaetigt ist, bleibt die Rueckfrage stehen.
	if (bConfirming)
	{
		return FReply::Handled();
	}

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddChoice(Box, TEXT("Anzeige"),
		[] { return FString(GetWindowModeName(Graphics().GetFullscreenMode())); },
		[](int32 Step)
		{
			static const EWindowMode::Type Modes[] = { EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen, EWindowMode::Windowed };
			int32 Index = 0;
			while (Index < 2 && Modes[Index] != Graphics().GetFullscreenMode())
			{
				++Index;
			}
			Graphics().SetFullscreenMode(Modes[Cycle(Index, Step, 3)]);
		});
	AddChoice(Box, TEXT("Auflösung"),
		[]
		{
			const FIntPoint Size = Graphics().GetScreenResolution();
			return FString::Printf(TEXT("%d x %d"), Size.X, Size.Y);
		},
		[this](int32 Step)
		{
			const int32 Index = FMath::Max(Resolutions.Find(Graphics().GetScreenResolution()), 0);
			Graphics().SetScreenResolution(Resolutions[Cycle(Index, Step, Resolutions.Num())]);
		});
	AddRow(Box, MakeText(TEXT("Randloses Vollbild nutzt immer die Auflösung des Desktops."), 11), 2.f);
	AddChoice(Box, TEXT("Vertikale Synchronisation"),
		[] { return FString(Graphics().IsVSyncEnabled() ? TEXT("An") : TEXT("Aus")); },
		[](int32) { Graphics().SetVSyncEnabled(!Graphics().IsVSyncEnabled()); });
	AddChoice(Box, TEXT("Höchste Bildrate"),
		[]
		{
			const int32 Limit = FMath::RoundToInt32(Graphics().GetFrameRateLimit());
			return Limit > 0 ? FString::Printf(TEXT("%d Bilder pro Sekunde"), Limit) : FString(TEXT("Unbegrenzt"));
		},
		[](int32 Step)
		{
			static const int32 Limits[] = { 0, 30, 60, 90, 120, 144, 165, 240 };
			constexpr int32 Count = int32(UE_ARRAY_COUNT(Limits));
			const int32 Current = FMath::RoundToInt32(Graphics().GetFrameRateLimit());
			int32 Index = 0;
			while (Index < Count - 1 && Limits[Index] < Current)
			{
				++Index;
			}
			Graphics().SetFrameRateLimit(float(Limits[Cycle(Index, Step, Count)]));
		});
	AddChoice(Box, TEXT("Grafikqualität gesamt"),
		[] { return GetQualityName(GetOverallQuality()); },
		[](int32 Step)
		{
			const int32 Level = GetOverallQuality();
			// "Kino" ist fuer Filme gedacht und nur einzeln waehlbar.
			Graphics().SetOverallScalabilityLevel(Level < 0 ? 2 : Cycle(FMath::Min(Level, 3), Step, 4));
		});
	AddSlider(Box, TEXT("Renderauflösung"), 25.f, 100.f, TEXT("%"),
		[]
		{
			float Normalized = 0.f, Value = 100.f, Min = 0.f, Max = 0.f;
			Graphics().GetResolutionScaleInformationEx(Normalized, Value, Min, Max);
			return Value > 0.f ? Value : 100.f; // 0 heisst bei Unreal: Vorgabe, also volle Aufloesung
		},
		[](float Value) { Graphics().SetResolutionScaleValueEx(Value); });
	for (const FQualityOption& Option : QualityOptions)
	{
		AddChoice(Box, Option.Label,
			[Option] { return GetQualityName((Graphics().*Option.Get)()); },
			[Option](int32 Step) { (Graphics().*Option.Set)(Cycle(FMath::Clamp((Graphics().*Option.Get)(), 0, 4), Step, 5)); });
	}

	const TSharedRef<SVerticalBox> Page = SNew(SVerticalBox)
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[Box]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(6.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.f)
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::ApplyGraphics)[MakeText(TEXT("Übernehmen"), 16)]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(3.f)
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::DetectGraphics)[MakeText(TEXT("Passend zum Rechner einstellen"), 16)]
			]
		];
	Content->SetContent(Page);
	return FReply::Handled();
}

FReply SOWGSettingsMenu::ShowSound()
{
	if (bConfirming)
	{
		return FReply::Handled();
	}
	UOWGPlayerSettings& Settings = UOWGPlayerSettings::Get();
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddPlayerSlider(Box, TEXT("Gesamtlautstärke"), 0.f, 100.f, 100.f, TEXT("%"), Settings.MasterVolume);
	AddPlayerSlider(Box, TEXT("Musik"), 0.f, 100.f, 100.f, TEXT("%"), Settings.MusicVolume);
	AddPlayerSlider(Box, TEXT("Geräusche"), 0.f, 100.f, 100.f, TEXT("%"), Settings.EffectsVolume);
	AddPlayerSlider(Box, TEXT("Umgebung (Wind, Wasser, Tiere)"), 0.f, 100.f, 100.f, TEXT("%"), Settings.AmbienceVolume);
	AddPlayerSlider(Box, TEXT("Menüs"), 0.f, 100.f, 100.f, TEXT("%"), Settings.InterfaceVolume);
	AddRow(Box, MakeText(TEXT("Das Spiel hat noch keinen Ton. Die Werte werden schon gespeichert."), 12));
	Content->SetContent(Box);
	return FReply::Handled();
}

FReply SOWGSettingsMenu::ShowControls()
{
	if (bConfirming)
	{
		return FReply::Handled();
	}
	UOWGPlayerSettings& Settings = UOWGPlayerSettings::Get();
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddPlayerSlider(Box, TEXT("Mausempfindlichkeit"), 10.f, 300.f, 100.f, TEXT("%"), Settings.MouseSensitivity);
	AddChoice(Box, TEXT("Maus hoch und runter umkehren"),
		[] { return FString(UOWGPlayerSettings::Get().bInvertMouseY ? TEXT("An") : TEXT("Aus")); },
		[](int32) { UOWGPlayerSettings::Get().bInvertMouseY = !UOWGPlayerSettings::Get().bInvertMouseY; });
	AddChoice(Box, TEXT("Bildrate und Ping anzeigen (F10)"),
		[] { return FString(UOWGPlayerSettings::Get().bShowStats ? TEXT("An") : TEXT("Aus")); },
		[](int32) { UOWGPlayerSettings::Get().bShowStats = !UOWGPlayerSettings::Get().bShowStats; });
	AddPlayerSlider(Box, TEXT("Sichtfeld"), 60.f, 120.f, 1.f, TEXT(" Grad"), Settings.FieldOfView);
	Content->SetContent(Box);
	return FReply::Handled();
}

FReply SOWGSettingsMenu::DetectGraphics()
{
	Graphics().RunHardwareBenchmark();
	Graphics().ApplyHardwareBenchmarkResults();
	return FReply::Handled();
}

FReply SOWGSettingsMenu::ApplyGraphics()
{
	UGameUserSettings& Settings = Graphics();
	const bool bDisplayChanged = OldResolution != Settings.GetScreenResolution() || OldMode != Settings.GetFullscreenMode();
	Settings.ApplySettings(false);
	if (!bDisplayChanged)
	{
		return FReply::Handled();
	}

	// Kann der Bildschirm die neue Anzeige nicht, sieht man diese Frage nicht und bekommt die alte von selbst zurueck.
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Neue Anzeige behalten?"), 20));
	AddRow(Box, MakeText(FString::Printf(TEXT("Ohne Antwort kommt nach %d Sekunden die alte zurück."), int32(RevertSeconds)), 14));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::KeepDisplay)[MakeText(TEXT("Behalten"), 16)]);
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGSettingsMenu::RevertDisplay)[MakeText(TEXT("Zurück zur alten Anzeige"), 16)]);
	Content->SetContent(Box);
	bConfirming = true;
	RevertTime = FPlatformTime::Seconds() + RevertSeconds - 0.5;
	RegisterActiveTimer(RevertSeconds, FWidgetActiveTimerDelegate::CreateSP(this, &SOWGSettingsMenu::HandleRevertTimer));
	return FReply::Handled();
}

FReply SOWGSettingsMenu::KeepDisplay()
{
	bConfirming = false;
	OldResolution = Graphics().GetScreenResolution();
	OldMode = Graphics().GetFullscreenMode();
	Graphics().ConfirmVideoMode();
	Graphics().SaveSettings();
	return ShowGraphics();
}

FReply SOWGSettingsMenu::RevertDisplay()
{
	bConfirming = false;
	Graphics().SetScreenResolution(OldResolution);
	Graphics().SetFullscreenMode(OldMode);
	Graphics().ApplySettings(false);
	return ShowGraphics();
}

EActiveTimerReturnType SOWGSettingsMenu::HandleRevertTimer(double, float)
{
	// Ein alter Timer darf eine spaetere Rueckfrage nicht vorzeitig beenden.
	if (bConfirming && FPlatformTime::Seconds() >= RevertTime)
	{
		RevertDisplay();
	}
	return EActiveTimerReturnType::Stop;
}

FReply SOWGSettingsMenu::Close()
{
	if (bConfirming)
	{
		RevertDisplay();
	}
	// Nicht uebernommene Grafikwerte verwerfen
	Graphics().LoadSettings(true);
	UOWGPlayerSettings::Get().SaveConfig();
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}

void SOWGSettingsMenu::AddChoice(
	const TSharedRef<SVerticalBox>& Box, const FString& Label, TFunction<FString()> GetText, TFunction<void(int32)> Step)
{
	AddRow(Box,
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(LabelWidth)[MakeText(Label, 14)]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked_Lambda([Step] { Step(-1); return FReply::Handled(); })[MakeText(TEXT("<"), 14)]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(ValueWidth).HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Font(GetTextFont(14))
				.Text_Lambda([GetText] { return FText::FromString(GetText()); })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked_Lambda([Step] { Step(1); return FReply::Handled(); })[MakeText(TEXT(">"), 14)]
		],
		3.f);
}

void SOWGSettingsMenu::AddSlider(const TSharedRef<SVerticalBox>& Box, const FString& Label, float Min, float Max, const FString& Unit,
	TFunction<float()> GetValue, TFunction<void(float)> SetValue)
{
	AddRow(Box,
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(LabelWidth)[MakeText(Label, 14)]
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(ValueWidth)
			[
				SNew(SSlider)
				.Value_Lambda([GetValue, Min, Max] { return FMath::Clamp((GetValue() - Min) / (Max - Min), 0.f, 1.f); })
				.OnValueChanged_Lambda([SetValue, Min, Max](float Position) { SetValue(FMath::RoundToFloat(Min + Position * (Max - Min))); })
			]
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Font(GetTextFont(14))
			.Text_Lambda([GetValue, Unit] { return FText::FromString(FString::Printf(TEXT("%d%s"), FMath::RoundToInt32(GetValue()), *Unit)); })
		],
		3.f);
}

void SOWGSettingsMenu::AddPlayerSlider(
	const TSharedRef<SVerticalBox>& Box, const FString& Label, float Min, float Max, float Scale, const FString& Unit, float& Value)
{
	// Value gehoert zum Standardobjekt der Einstellungen, das bis zum Spielende besteht.
	float* Target = &Value;
	AddSlider(Box, Label, Min, Max, Unit,
		[Target, Scale] { return *Target * Scale; },
		[this, Target, Scale](float NewValue)
		{
			*Target = NewValue / Scale;
			OnChanged.ExecuteIfBound();
		});
}
