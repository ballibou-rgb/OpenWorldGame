#include "OWGUISubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGPlayerSettings.h"
#include "OWGVitalsComponent.h"
#include "SOWGBuildMenu.h"
#include "SOWGEventMenu.h"
#include "SOWGGameMenu.h"
#include "SOWGInventoryMenu.h"
#include "SOWGMapMenu.h"
#include "SOWGMenus.h"
#include "SOWGSettingsMenu.h"
#include "SOWGStorageMenu.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

void UOWGUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GEngine->OnNetworkFailure().AddUObject(this, &UOWGUISubsystem::HandleNetworkFailure);
}

void UOWGUISubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
	}
	SetWidget(nullptr, false);
	Super::Deinitialize();
}

void UOWGUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	Player = Cast<AOWGPlayerController>(NewPlayerController);
	bInWorld = false;
	SetWidget(nullptr, false);
	if (!Player.IsValid())
	{
		return;
	}

	Player->OnShowCharacters.AddUObject(this, &UOWGUISubsystem::ShowCharacters);
	Player->OnEnterWorld.AddUObject(this, &UOWGUISubsystem::ShowHud);
	Player->OnNotify.AddUObject(this, &UOWGUISubsystem::Notify);
	Player->OnShowStorage.AddUObject(this, &UOWGUISubsystem::ShowStorage);
	Player->OnShowEvents.AddUObject(this, &UOWGUISubsystem::ShowEvents);
	Player->OnToggleInventory.AddUObject(this, &UOWGUISubsystem::ShowInventory);
	Player->OnToggleBuildMenu.AddUObject(this, &UOWGUISubsystem::ShowBuildMenu);
	Player->OnToggleMap.AddUObject(this, &UOWGUISubsystem::ShowMap);
	Player->OnTogglePause.AddUObject(this, &UOWGUISubsystem::ShowPause);
	Player->OnToggleMenu.AddUObject(this, &UOWGUISubsystem::ShowGameMenu);

	ApplyPlayerSettings();

	// Ohne Server gibt es nichts zu spielen, also nach einem fragen.
	if (Player->GetNetMode() == NM_Standalone)
	{
		ShowConnect();
	}
}

void UOWGUISubsystem::HandleNetworkFailure(UWorld*, UNetDriver*, ENetworkFailure::Type, const FString& Error)
{
	LastError = FString::Printf(TEXT("Verbindung fehlgeschlagen: %s"), *Error);
}

void UOWGUISubsystem::ShowConnect()
{
	SetWidget(
		SNew(SOWGConnectMenu)
		.Player(Player)
		.Message(LastError)
		.OnSettings(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowSettings)),
		true);
	LastError.Reset();
}

void UOWGUISubsystem::ShowCharacters(
	const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message)
{
	SetWidget(SNew(SOWGCharacterMenu).Player(Player).Characters(Characters).Epochs(Epochs).Message(Message), true);
}

void UOWGUISubsystem::ShowGameMenu()
{
	SetWidget(
		SNew(SOWGGameMenu)
		.Player(Player)
		.Notice_UObject(this, &UOWGUISubsystem::GetNoticeText)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowStorage(const FString& Title, const TArray<FOWGItemStack>& Contents, const TArray<FOWGItemStack>& Own)
{
	SetWidget(
		SNew(SOWGStorageMenu)
		.Player(Player)
		.Title(Title)
		.Contents(Contents)
		.Own(Own)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowInventory()
{
	SetWidget(
		SNew(SOWGInventoryMenu)
		.Player(Player)
		.Notice_UObject(this, &UOWGUISubsystem::GetNoticeText)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowBuildMenu()
{
	SetWidget(
		SNew(SOWGBuildMenu)
		.Player(Player)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowMap()
{
	SetWidget(
		SNew(SOWGMapMenu)
		.Player(Player)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowPause()
{
	SetWidget(
		SNew(SOWGPauseMenu)
		.Player(Player)
		.OnSettings(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowSettings))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowSettings()
{
	SetWidget(
		SNew(SOWGSettingsMenu)
		.OnChanged(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ApplyPlayerSettings))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::CloseSettings)),
		true);
}

void UOWGUISubsystem::CloseSettings()
{
	if (bInWorld)
	{
		ShowPause();
	}
	else
	{
		ShowConnect();
	}
}

void UOWGUISubsystem::ApplyPlayerSettings()
{
	const UOWGPlayerSettings& Settings = UOWGPlayerSettings::Get();
	FApp::SetVolumeMultiplier(FMath::Clamp(Settings.MasterVolume, 0.f, 1.f));
	if (Player.IsValid() && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->SetFOV(FMath::Clamp(Settings.FieldOfView, 60.f, 120.f));
	}
}

void UOWGUISubsystem::ShowEvents(const TArray<FString>& Lines)
{
	if (!bInWorld)
	{
		PendingEvents = Lines;
		return;
	}
	SetWidget(
		SNew(SOWGEventMenu)
		.Lines(Lines)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowHud()
{
	bInWorld = true;
	if (!PendingEvents.IsEmpty())
	{
		const TArray<FString> Lines = MoveTemp(PendingEvents);
		PendingEvents.Reset();
		ShowEvents(Lines);
		return;
	}
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 14);
	SetWidget(
		SNew(SVerticalBox)
		.Visibility(EVisibility::HitTestInvisible)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(20.f)
		[
			SNew(STextBlock).Font(Font).Text_UObject(this, &UOWGUISubsystem::GetStatusText)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(20.f)
		[
			SNew(STextBlock).Font(Font).Text_UObject(this, &UOWGUISubsystem::GetInventoryText)
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(60.f)
		[
			SNew(STextBlock).Font(Font).Text_UObject(this, &UOWGUISubsystem::GetNoticeText)
		],
		false);
}

void UOWGUISubsystem::SetWidget(const TSharedPtr<SWidget>& NewWidget, bool bMenu)
{
	UGameViewportClient* Viewport = GetLocalPlayer()->ViewportClient;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget = NewWidget;
	if (!Widget || !Viewport)
	{
		return;
	}

	Viewport->AddViewportWidgetContent(Widget.ToSharedRef());
	if (Player.IsValid())
	{
		Player->SetShowMouseCursor(bMenu);
		if (bMenu)
		{
			Player->SetInputMode(FInputModeUIOnly());
		}
		else
		{
			Player->SetInputMode(FInputModeGameOnly());
		}
	}
}

void UOWGUISubsystem::Notify(const FString& Message)
{
	Notice = Message;
	NoticeTime = FPlatformTime::Seconds();
}

FText UOWGUISubsystem::GetNoticeText() const
{
	constexpr double VisibleSeconds = 3.0;
	return FPlatformTime::Seconds() - NoticeTime < VisibleSeconds ? FText::FromString(Notice) : FText::GetEmpty();
}

FText UOWGUISubsystem::GetInventoryText() const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	const UOWGInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UOWGInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return FText::GetEmpty();
	}

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const TArray<FOWGItemStack>& Stacks = Inventory->GetStacks();
	// Im Spiel nur das Noetigste: gewaehlter Gegenstand und Tasten. Alles andere zeigt das Inventar.
	const bool bBuilding = !Player->PendingBuildable.IsNone();
	FString Text = bBuilding
		? FString::Printf(TEXT("Bauen: Linksklick setzt | Mausrad oder R dreht | Alt: Einrasten %s | Rechtsklick beendet\n"), Player->bSnapping ? TEXT("an") : TEXT("aus"))
		: FString(TEXT("Tab: Inventar | B: Bauen | J: Aufgaben und Gruppe | M: Karte | E: benutzen, füttern | Links: schlagen, spannen, graben | Mitte: schwerer Schlag | Rechts: blocken, aufschütten | Rechts + Leertaste: ausweichen | G: Begleiter | F: essen, anlegen | X: abreißen | C: absteigen | Strg: schleichen | Esc: beenden\n"));
	if (!bBuilding && Stacks.IsValidIndex(Player->SelectedSlot))
	{
		const FOWGItemStack& Stack = Stacks[Player->SelectedSlot];
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
		Text += FString::Printf(TEXT("Gewählt (Mausrad): %d x %s\n"), Stack.Count, Row ? *Row->DisplayName : *Stack.Item.ToString());
	}
	Text += FString::Printf(TEXT("Gewicht: %.0f von %.0f kg%s\n"), Inventory->GetWeight(), Inventory->GetCarryLimit(),
		Inventory->GetWeight() > Inventory->GetCarryLimit() ? TEXT("  ÜBERLADEN") : TEXT(""));
	return FText::FromString(Text);
}

FText UOWGUISubsystem::GetStatusText() const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	const UOWGVitalsComponent* Component = Pawn ? Pawn->FindComponentByClass<UOWGVitalsComponent>() : nullptr;
	const AOWGGameState* State = Pawn ? Pawn->GetWorld()->GetGameState<AOWGGameState>() : nullptr;
	if (!Component || !State)
	{
		return FText::GetEmpty();
	}

	static const TCHAR* SeasonNames[] = { TEXT("Frühling"), TEXT("Sommer"), TEXT("Herbst"), TEXT("Winter") };
	const FOWGVitals& Vitals = Component->GetVitals();
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Pawn->GetActorLocation()));
	const float Hour = State->GetHour();
	return FText::FromString(FString::Printf(
		TEXT("Leben %d   Essen %d   Wasser %d   Ausdauer %d   %d °C%s\n%s, Tag %d, %s, %02d:%02d Uhr, %s"),
		FMath::CeilToInt32(Vitals.Health), FMath::CeilToInt32(Vitals.Food), FMath::CeilToInt32(Vitals.Water),
		FMath::CeilToInt32(Vitals.Stamina), FMath::RoundToInt32(Component->GetTemperature()),
		Component->IsInSmoke() ? TEXT("   RAUCH!") : TEXT(""),
		Biome ? *Biome->DisplayName : TEXT("?"), State->GetDay(), SeasonNames[uint8(State->GetSeason())],
		int32(Hour), int32(Hour * 60.f) % 60, State->GetWeather(Pawn->GetActorLocation()).GetName()));
}
