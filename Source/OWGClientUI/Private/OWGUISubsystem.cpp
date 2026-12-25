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
#include "SOWGBackdrop.h"
#include "SOWGBuildMenu.h"
#include "SOWGEventMenu.h"
#include "SOWGGameMenu.h"
#include "SOWGHud.h"
#include "SOWGInfoMenu.h"
#include "SOWGInventoryMenu.h"
#include "SOWGMapMenu.h"
#include "SOWGMenus.h"
#include "SOWGSettingsMenu.h"
#include "SOWGStorageMenu.h"
#include "SOWGTradeMenu.h"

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
	ShowBackdrop(false);
	Super::Deinitialize();
}

void UOWGUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	Player = Cast<AOWGPlayerController>(NewPlayerController);
	bInWorld = false;
	ShownServerMessage.Reset();
	SetWidget(nullptr, false);
	if (!Player.IsValid())
	{
		return;
	}

	Player->OnShowCharacters.AddUObject(this, &UOWGUISubsystem::ShowCharacters);
	Player->OnEnterWorld.AddUObject(this, &UOWGUISubsystem::ShowHud);
	Player->OnNotify.AddUObject(this, &UOWGUISubsystem::Notify);
	Player->OnShowStorage.AddUObject(this, &UOWGUISubsystem::ShowStorage);
	Player->OnShowTrade.AddUObject(this, &UOWGUISubsystem::ShowTrade);
	Player->OnCloseTrade.AddUObject(this, &UOWGUISubsystem::ShowHud);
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
	ShowBackdrop(true);
	ShowEpoch(FName());
	SetWidget(
		SNew(SOWGConnectMenu)
		.Player(Player)
		.Message(LastError)
		.OnInfo(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowInfo))
		.OnSettings(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowSettings)),
		true);
	LastError.Reset();
}

void UOWGUISubsystem::ShowCharacters(
	const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message)
{
	ShowBackdrop(true);
	SetWidget(
		SNew(SOWGCharacterMenu)
		.Player(Player)
		.Characters(Characters)
		.Epochs(Epochs)
		.Message(Message)
		.OnEpochShown(FOWGOnEpochShown::CreateUObject(this, &UOWGUISubsystem::ShowEpoch)),
		true);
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

void UOWGUISubsystem::ShowTrade(const FOWGTradeView& View)
{
	SetWidget(SNew(SOWGTradeMenu).Player(Player).View(View).Notice_UObject(this, &UOWGUISubsystem::GetNoticeText), true);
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
		.OnInfo(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowInfo))
		.OnSettings(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowSettings))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
}

void UOWGUISubsystem::ShowSettings()
{
	SetWidget(
		SNew(SOWGSettingsMenu)
		.OnChanged(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ApplyPlayerSettings))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu)),
		true);
}

void UOWGUISubsystem::ShowInfo()
{
	const TWeakObjectPtr<UOWGUISubsystem> Self(this);
	TFunction<FText()> Message;
	if (bInWorld)
	{
		Message = [Self] { return Self.IsValid() ? Self->GetServerMessage() : FText::GetEmpty(); };
	}
	SetWidget(
		SNew(SOWGInfoMenu)
		.ServerMessage(Message)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu)),
		true);
}

void UOWGUISubsystem::ShowPreviousMenu()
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
	ShowBackdrop(false);
	if (!PendingEvents.IsEmpty())
	{
		const TArray<FString> Lines = MoveTemp(PendingEvents);
		PendingEvents.Reset();
		ShowEvents(Lines);
		return;
	}
	const TWeakObjectPtr<UOWGUISubsystem> Self(this);
	auto Bind = [Self](FText (UOWGUISubsystem::*Get)() const)
	{
		return TFunction<FText()>([Self, Get] { return Self.IsValid() ? (Self.Get()->*Get)() : FText::GetEmpty(); });
	};
	SetWidget(
		SNew(SOWGHud)
		.Vital(TFunction<float(int32)>([Self](int32 Index) { return Self.IsValid() ? Self->GetVital(Index) : 0.f; }))
		.World(Bind(&UOWGUISubsystem::GetWorldText))
		.Body(Bind(&UOWGUISubsystem::GetBodyText))
		.Hand(Bind(&UOWGUISubsystem::GetInventoryText))
		.ServerMessage(Bind(&UOWGUISubsystem::GetNewServerMessage))
		.Notice(Bind(&UOWGUISubsystem::GetNoticeText)),
		false);
}

void UOWGUISubsystem::ShowBackdrop(bool bShow)
{
	constexpr int32 BehindMenus = -10;
	UGameViewportClient* Viewport = GetLocalPlayer()->ViewportClient;
	if (!Viewport || bShow == Backdrop.IsValid())
	{
		return;
	}
	if (bShow)
	{
		Backdrop = SNew(SOWGBackdrop);
		Viewport->AddViewportWidgetContent(Backdrop.ToSharedRef(), BehindMenus);
	}
	else
	{
		Viewport->RemoveViewportWidgetContent(Backdrop.ToSharedRef());
		Backdrop.Reset();
	}
}

void UOWGUISubsystem::ShowEpoch(FName Epoch)
{
	if (Backdrop.IsValid())
	{
		Backdrop->SetEpoch(Epoch);
	}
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

FText UOWGUISubsystem::GetServerMessage() const
{
	const AOWGGameState* State = Player.IsValid() ? Player->GetWorld()->GetGameState<AOWGGameState>() : nullptr;
	return State ? FText::FromString(State->ServerMessage) : FText::GetEmpty();
}

FText UOWGUISubsystem::GetNewServerMessage() const
{
	constexpr double VisibleSeconds = 20.0;
	const FText Message = GetServerMessage();
	const FString Text = Message.ToString();
	if (Text != ShownServerMessage)
	{
		ShownServerMessage = Text;
		ServerMessageTime = FPlatformTime::Seconds();
	}
	return FPlatformTime::Seconds() - ServerMessageTime < VisibleSeconds ? Message : FText::GetEmpty();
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
		? FString::Printf(TEXT("Linksklick setzt, Mausrad dreht\nAlt: Einrasten %s, Rechtsklick beendet\n"), Player->bSnapping ? TEXT("an") : TEXT("aus"))
		: FString();
	if (!bBuilding && Stacks.IsValidIndex(Player->SelectedSlot))
	{
		const FOWGItemStack& Stack = Stacks[Player->SelectedSlot];
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
		Text += FString::Printf(TEXT("%d x %s\n"), Stack.Count, Row ? *Row->DisplayName : *Stack.Item.ToString());
	}
	Text += FString::Printf(TEXT("%.0f von %.0f kg%s\nEsc: Menü und Tasten"), Inventory->GetWeight(), Inventory->GetCarryLimit(),
		Inventory->GetWeight() > Inventory->GetCarryLimit() ? TEXT("  ÜBERLADEN") : TEXT(""));
	return FText::FromString(Text);
}

const UOWGVitalsComponent* UOWGUISubsystem::FindVitals() const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	return Pawn ? Pawn->FindComponentByClass<UOWGVitalsComponent>() : nullptr;
}

float UOWGUISubsystem::GetVital(int32 Index) const
{
	const UOWGVitalsComponent* Component = FindVitals();
	if (!Component)
	{
		return 0.f;
	}
	const FOWGVitals& Vitals = Component->GetVitals();
	const float Values[] = { Vitals.Health, Vitals.Food, Vitals.Water, Vitals.Stamina };
	return Values[Index] / 100.f;
}

FText UOWGUISubsystem::GetBodyText() const
{
	const UOWGVitalsComponent* Component = FindVitals();
	return Component ? FText::FromString(FString::Printf(TEXT("%d °C%s"), FMath::RoundToInt32(Component->GetTemperature()),
		Component->IsInSmoke() ? TEXT("   RAUCH!") : TEXT(""))) : FText::GetEmpty();
}

FText UOWGUISubsystem::GetWorldText() const
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	const AOWGGameState* State = Pawn ? Pawn->GetWorld()->GetGameState<AOWGGameState>() : nullptr;
	if (!State)
	{
		return FText::GetEmpty();
	}
	static const TCHAR* SeasonNames[] = { TEXT("Frühling"), TEXT("Sommer"), TEXT("Herbst"), TEXT("Winter") };
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Pawn->GetActorLocation()));
	const float Hour = State->GetHour();
	return FText::FromString(FString::Printf(TEXT("%s\nTag %d, %s, %02d:%02d Uhr\n%s"),
		Biome ? *Biome->DisplayName : TEXT("?"), State->GetDay(), SeasonNames[uint8(State->GetSeason())],
		int32(Hour), int32(Hour * 60.f) % 60, State->GetWeather(Pawn->GetActorLocation()).GetName()));
}
