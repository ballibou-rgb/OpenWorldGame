#include "OWGUISubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformTime.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OWGAccount.h"
#include "OWGBiomeMap.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGMenuKeys.h"
#include "OWGPlayerController.h"
#include "OWGPlayerSettings.h"
#include "OWGTestArena.h"
#include "OWGVitalsComponent.h"
#include "SOWGBackdrop.h"
#include "SOWGBuildMenu.h"
#include "SOWGChatInput.h"
#include "SOWGEventMenu.h"
#include "SOWGGameMenu.h"
#include "SOWGHud.h"
#include "SOWGInfoMenu.h"
#include "SOWGInventoryMenu.h"
#include "SOWGKeyMenu.h"
#include "SOWGLoadingMenu.h"
#include "SOWGMapMenu.h"
#include "SOWGMenus.h"
#include "SOWGPlayersMenu.h"
#include "SOWGSettingsMenu.h"
#include "SOWGStaffMenu.h"
#include "SOWGStorageMenu.h"
#include "SOWGTextMenu.h"
#include "SOWGTradeMenu.h"
#include "TimerManager.h"
#include "UnrealEngine.h"
#include "Widgets/SOverlay.h"

void UOWGUISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	GEngine->OnNetworkFailure().AddUObject(this, &UOWGUISubsystem::HandleNetworkFailure);
	MenuKeys = MakeShared<FOWGMenuKeys>();
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().RegisterInputPreProcessor(MenuKeys);
	}
}

void UOWGUISubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
	}
	SetWidget(nullptr, false);
	ShowBackdrop(false);
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(MenuKeys);
	}
	Super::Deinitialize();
}

void UOWGUISubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	Player = Cast<AOWGPlayerController>(NewPlayerController);
	bInWorld = false;
	ShownServerMessage.Reset();
	ChatLines.Reset();
	StoryTexts.Reset();
	bReading = false;
	SetWidget(nullptr, false);
	if (!Player.IsValid())
	{
		return;
	}

	Player->OnShowCharacters.AddUObject(this, &UOWGUISubsystem::ShowCharacters);
	Player->OnEnterWorld.AddUObject(this, &UOWGUISubsystem::EnterWorld);
	Player->OnNotify.AddUObject(this, &UOWGUISubsystem::Notify);
	Player->OnShowStorage.AddUObject(this, &UOWGUISubsystem::ShowStorage);
	Player->OnShowText.AddUObject(this, &UOWGUISubsystem::ShowText);
	Player->OnShowTrade.AddUObject(this, &UOWGUISubsystem::ShowTrade);
	Player->OnCloseTrade.AddUObject(this, &UOWGUISubsystem::ShowHud);
	Player->OnShowEvents.AddUObject(this, &UOWGUISubsystem::ShowEvents);
	Player->OnToggleInventory.AddUObject(this, &UOWGUISubsystem::ShowInventory);
	Player->OnToggleBuildMenu.AddUObject(this, &UOWGUISubsystem::ShowBuildMenu);
	Player->OnToggleMap.AddUObject(this, &UOWGUISubsystem::ShowMap);
	Player->OnTogglePause.AddUObject(this, &UOWGUISubsystem::ShowPause);
	Player->OnChat.AddUObject(this, &UOWGUISubsystem::AddChatLine);
	Player->OnOpenChat.AddUObject(this, &UOWGUISubsystem::ShowChat);
	Player->OnShowPlayers.AddUObject(this, &UOWGUISubsystem::ShowPlayers);
	Player->OnShowStaff.AddUObject(this, &UOWGUISubsystem::ShowStaff);
	Player->OnDisconnected.AddUObject(this, &UOWGUISubsystem::HandleDisconnected);
	Player->OnToggleStats.AddUObject(this, &UOWGUISubsystem::ToggleStats);
	Player->OnToggleMenu.AddUObject(this, &UOWGUISubsystem::ShowGameMenu);

	ApplyPlayerSettings();

	// Ohne Server gibt es nichts zu spielen, also nach einem fragen.
	if (Player->GetNetMode() == NM_Standalone)
	{
		ShowConnect();
		if (!bWindowChecked)
		{
			// Kurz warten, bis das Fenster wirklich steht
			bWindowChecked = true;
			Player->GetWorldTimerManager().SetTimer(WindowTimer, this, &UOWGUISubsystem::ApplyWindowMode, 0.5f, /*bLoop*/ false);
		}
	}
	else
	{
		// Verbunden. Als Naechstes schickt der Server die Charaktere.
		ShowLoading(TEXT("Anmeldung"), TEXT("Verbunden. Der Server prüft deinen Zugang und schickt deine Charaktere."), 0.35f, 0.6f, /*bCancel*/ true);
	}
}

void UOWGUISubsystem::HandleNetworkFailure(UWorld*, UNetDriver*, ENetworkFailure::Type, const FString& Error)
{
	// Den Grund, den der Server genannt hat, nicht durch "Verbindung verloren" ersetzen
	if (LastError.IsEmpty())
	{
		LastError = FString::Printf(TEXT("Verbindung fehlgeschlagen: %s"), *Error);
	}
}

void UOWGUISubsystem::HandleDisconnected(const FString& Reason)
{
	LastError = Reason;
}

void UOWGUISubsystem::ApplyWindowMode()
{
	const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
	// Wer beim Start -windowed angibt, will das Fenster.
	if (!Settings || FParse::Param(FCommandLine::Get(), TEXT("windowed")) || GSystemResolution.WindowMode == Settings->GetFullscreenMode())
	{
		return;
	}
	const bool bDesktop = Settings->GetFullscreenMode() == EWindowMode::WindowedFullscreen;
	const FIntPoint Size = bDesktop ? Settings->GetDesktopResolution() : Settings->GetScreenResolution();
	FSystemResolution::RequestResolutionChange(Size.X, Size.Y, Settings->GetFullscreenMode());
}

void UOWGUISubsystem::ShowKey()
{
	SetWidget(
		SNew(SOWGKeyMenu)
		.Player(Player)
		.OnReady(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::AcceptKey)),
		true);
}

void UOWGUISubsystem::AcceptKey()
{
	bKeyAccepted = true;
	ShowConnect();
}

void UOWGUISubsystem::ShowConnect()
{
	ShowBackdrop(true);
	ShowEpoch(FName());
	if (!bKeyAccepted && FOWGAccount::IsNeeded())
	{
		ShowKey();
		return;
	}
	SetWidget(
		SNew(SOWGConnectMenu)
		.Player(Player)
		.Message(LastError)
		.OnInfo(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowInfo))
		.OnConnecting(FOWGOnConnecting::CreateUObject(this, &UOWGUISubsystem::ShowConnecting))
		.OnSettings(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowSettings)),
		true);
	LastError.Reset();
}

void UOWGUISubsystem::ShowLoading(const FString& Title, const FString& Details, float Start, float End, bool bCancel)
{
	LoadingDetails = Details;
	LoadingStart = Start;
	LoadingEnd = End;
	LoadingSince = FPlatformTime::Seconds();
	bLoadingWorld = false;
	ShowBackdrop(true);
	const TWeakObjectPtr<UOWGUISubsystem> Self(this);
	SetWidget(
		SNew(SOWGLoadingMenu)
		.Title(TFunction<FText()>([Title] { return FText::FromString(Title); }))
		.Details(TFunction<FText()>([Self] { return Self.IsValid() ? Self->GetLoadingDetails() : FText::GetEmpty(); }))
		.Progress(TFunction<float()>([Self] { return Self.IsValid() ? Self->GetLoadingProgress() : 0.f; }))
		.OnCancel(bCancel ? FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::CancelConnection) : FSimpleDelegate()),
		true);
	if (bCancel)
	{
		SetCloseKeys(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::CancelConnection));
	}
}

void UOWGUISubsystem::ShowConnecting(const FString& Target)
{
	ShowLoading(TEXT("Verbindung"), FString::Printf(TEXT("Verbinde mit %s ..."), *Target), 0.f, 0.35f, /*bCancel*/ true);
}

float UOWGUISubsystem::GetWorldProgress() const
{
	if (Player.IsValid())
	{
		const TActorIterator<AOWGTestArena> Ground(Player->GetWorld());
		return Ground ? Ground->GetProgress() : 0.f;
	}
	return 0.f;
}

float UOWGUISubsystem::GetLoadingProgress() const
{
	// Die Landschaft wird gezaehlt. Beim Warten auf den Server weiss niemand, wie lange es dauert, der Balken wird dort immer langsamer.
	const double Waiting = FPlatformTime::Seconds() - LoadingSince;
	const float Share = bLoadingWorld ? GetWorldProgress() : float(Waiting / (Waiting + 4.0));
	return FMath::Lerp(LoadingStart, LoadingEnd, Share);
}

FText UOWGUISubsystem::GetLoadingDetails() const
{
	constexpr int32 PatienceSeconds = 8;
	const int32 Waiting = int32(FPlatformTime::Seconds() - LoadingSince);
	FString Text = LoadingDetails;
	if (bLoadingWorld)
	{
		Text += FString::Printf(TEXT(" %d %%"), FMath::RoundToInt32(GetWorldProgress() * 100.f));
	}
	else if (Waiting >= PatienceSeconds)
	{
		Text += FString::Printf(TEXT("\nNoch keine Antwort seit %d Sekunden. Nach etwa einer Minute gibt das Spiel auf."), Waiting);
	}
	return FText::FromString(Text);
}

void UOWGUISubsystem::CancelConnection()
{
	if (Player.IsValid())
	{
		Player->ConsoleCommand(TEXT("disconnect"));
	}
}

void UOWGUISubsystem::EnterWorld()
{
	if (GetWorldProgress() >= 1.f || !Player.IsValid())
	{
		ShowHud();
		return;
	}
	ShowLoading(TEXT("Die Welt entsteht"), TEXT("Berge, Täler und Wasser werden aufgebaut:"), 0.6f, 1.f, /*bCancel*/ false);
	bLoadingWorld = true;
	Player->GetWorldTimerManager().SetTimer(WorldTimer, this, &UOWGUISubsystem::WaitForWorld, 0.1f, /*bLoop*/ true);
}

void UOWGUISubsystem::WaitForWorld()
{
	// Lieber eine halbfertige Landschaft zeigen als jemanden ewig warten lassen
	constexpr double MaxSeconds = 45.0;
	if (!Player.IsValid() || (GetWorldProgress() < 1.f && FPlatformTime::Seconds() - LoadingSince < MaxSeconds))
	{
		return;
	}
	Player->GetWorldTimerManager().ClearTimer(WorldTimer);
	ShowHud();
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
	CloseToGame({ EKeys::J });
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
	CloseToGame({ EKeys::E });
}

void UOWGUISubsystem::ShowTrade(const FOWGTradeView& View)
{
	SetWidget(SNew(SOWGTradeMenu).Player(Player).View(View).Notice_UObject(this, &UOWGUISubsystem::GetNoticeText), true);
	// Der Server beendet den Handel fuer beide und meldet das zurueck.
	const TWeakObjectPtr<AOWGPlayerController> Trader = Player;
	SetCloseKeys(FSimpleDelegate::CreateLambda([Trader]
	{
		if (Trader.IsValid())
		{
			Trader->ServerEndTrade();
		}
	}));
}

void UOWGUISubsystem::ShowInventory()
{
	const TSharedRef<SOWGInventoryMenu> Menu = SNew(SOWGInventoryMenu)
		.Player(Player)
		.Notice_UObject(this, &UOWGUISubsystem::GetNoticeText)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud));
	SetWidget(Menu, true, Menu);
	CloseToGame({ EKeys::I, EKeys::Tab });
}

void UOWGUISubsystem::ShowBuildMenu()
{
	SetWidget(
		SNew(SOWGBuildMenu)
		.Player(Player)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
	CloseToGame({ EKeys::B });
}

void UOWGUISubsystem::ShowMap()
{
	SetWidget(
		SNew(SOWGMapMenu)
		.Player(Player)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
	CloseToGame({ EKeys::M });
}

void UOWGUISubsystem::ShowPause()
{
	const bool bStaff = Player.IsValid() && Player->StaffRole != EOWGStaffRole::None;
	SetWidget(
		SNew(SOWGPauseMenu)
		.Player(Player)
		.OnStaff(bStaff ? FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::RequestStaff) : FSimpleDelegate())
		.OnInfo(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowInfo))
		.OnSettings(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowSettings))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
	CloseToGame();
}

void UOWGUISubsystem::ShowSettings()
{
	const TSharedRef<SOWGSettingsMenu> Menu = SNew(SOWGSettingsMenu)
		.OnChanged(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ApplyPlayerSettings))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu));
	SetWidget(Menu, true);
	const TWeakPtr<SOWGSettingsMenu> Weak = Menu;
	SetCloseKeys(FSimpleDelegate::CreateLambda([Weak]
	{
		if (const TSharedPtr<SOWGSettingsMenu> Open = Weak.Pin())
		{
			Open->Close();
		}
	}));
}

void UOWGUISubsystem::RequestStaff()
{
	if (Player.IsValid())
	{
		Player->ServerRequestStaff();
	}
}

void UOWGUISubsystem::ShowStaff(const FOWGStaffView& View)
{
	if (StaffMenu.IsValid())
	{
		StaffMenu->SetView(View);
		return;
	}
	const TWeakObjectPtr<UOWGUISubsystem> Self(this);
	const TSharedRef<SOWGStaffMenu> Menu = SNew(SOWGStaffMenu)
		.Player(Player)
		.View(View)
		.Notice(TFunction<FText()>([Self] { return Self.IsValid() ? Self->GetNoticeText() : FText::GetEmpty(); }))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu));
	SetWidget(Menu, true);
	StaffMenu = Menu;
	SetCloseKeys(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu));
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
		.AccountNumber(Player.IsValid() ? Player->AccountNumber : FString())
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu)),
		true);
	SetCloseKeys(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowPreviousMenu));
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
	CloseToGame();
}

void UOWGUISubsystem::ShowText(const FString& Title, const FString& Text, FName Profession)
{
	StoryTexts.Add({ Title, Text, Profession });
	if (bInWorld && !bReading)
	{
		ShowNextText();
	}
}

void UOWGUISubsystem::ShowNextText()
{
	const FStoryText Next = StoryTexts[0];
	StoryTexts.RemoveAt(0);
	SetWidget(
		SNew(SOWGTextMenu)
		.Player(Player)
		.Title(Next.Title)
		.Text(Next.Text)
		.Profession(Next.Profession)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
	CloseToGame({ EKeys::E });
	bReading = true;
}

void UOWGUISubsystem::ShowHud()
{
	bInWorld = true;
	ShowBackdrop(false);
	if (PendingEvents.IsEmpty() && !StoryTexts.IsEmpty())
	{
		ShowNextText();
		return;
	}
	if (!PendingEvents.IsEmpty())
	{
		const TArray<FString> Lines = MoveTemp(PendingEvents);
		PendingEvents.Reset();
		ShowEvents(Lines);
		return;
	}
	SetWidget(MakeHud(), false);
}

TSharedRef<SWidget> UOWGUISubsystem::MakeHud()
{
	const TWeakObjectPtr<UOWGUISubsystem> Self(this);
	auto Bind = [Self](FText (UOWGUISubsystem::*Get)() const)
	{
		return TFunction<FText()>([Self, Get] { return Self.IsValid() ? (Self.Get()->*Get)() : FText::GetEmpty(); });
	};
	return SNew(SOWGHud)
		.Vital(TFunction<float(int32)>([Self](int32 Index) { return Self.IsValid() ? Self->GetVital(Index) : 0.f; }))
		.World(Bind(&UOWGUISubsystem::GetWorldText))
		.Body(Bind(&UOWGUISubsystem::GetBodyText))
		.Effects(Bind(&UOWGUISubsystem::GetEffectText))
		.Hand(Bind(&UOWGUISubsystem::GetInventoryText))
		.ServerMessage(Bind(&UOWGUISubsystem::GetNewServerMessage))
		.Notice(Bind(&UOWGUISubsystem::GetNoticeText))
		.Chat(Bind(&UOWGUISubsystem::GetChatText))
		.Stats(Bind(&UOWGUISubsystem::GetStatsText))
		.Building(Bind(&UOWGUISubsystem::GetBuildingText))
		.Player(Player);
}

void UOWGUISubsystem::ToggleStats()
{
	UOWGPlayerSettings& Settings = UOWGPlayerSettings::Get();
	Settings.bShowStats = !Settings.bShowStats;
	Settings.SaveConfig();
}

FText UOWGUISubsystem::GetStatsText() const
{
	const double Frame = FApp::GetDeltaTime();
	FrameSeconds = FrameSeconds > 0.0 ? FrameSeconds + (Frame - FrameSeconds) * 0.05 : Frame;
	const AOWGGameState* State = Player.IsValid() ? Player->GetWorld()->GetGameState<AOWGGameState>() : nullptr;
	if (!UOWGPlayerSettings::Get().bShowStats || !State || FrameSeconds <= 0.0)
	{
		return FText::GetEmpty();
	}
	const APlayerState* Self = Player->PlayerState;
	return FText::FromString(FString::Printf(TEXT("%d FPS  (%.1f ms)\nPing %d ms\nServer %d pro Sekunde\n%d online"),
		FMath::RoundToInt32(1.0 / FrameSeconds), FrameSeconds * 1000.0,
		Self ? FMath::RoundToInt32(Self->GetPingInMilliseconds()) : 0, State->ServerTicks, State->PlayerArray.Num()));
}

void UOWGUISubsystem::ShowChat(EOWGChatChannel Channel)
{
	ChatChannel = Channel;
	const TSharedRef<SOWGChatInput> Input = SNew(SOWGChatInput)
		.Channel(Channel)
		.OnEntered(FOWGOnChatEntered::CreateUObject(this, &UOWGUISubsystem::SendChat))
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud));
	SetWidget(
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			MakeHud()
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(20.f, 0.f, 0.f, 200.f))
		[
			Input
		],
		true, Input->GetFocusWidget());
	CloseToGame();
	bTyping = true;
}

void UOWGUISubsystem::SendChat(const FString& Text)
{
	if (Player.IsValid())
	{
		Player->ServerChat(ChatChannel, Text);
	}
}

void UOWGUISubsystem::AddChatLine(EOWGChatChannel Channel, const FString& Sender, const FString& Text)
{
	constexpr int32 MaxLines = 50;
	FChatLine& Line = ChatLines.AddDefaulted_GetRef();
	Line.Text = FString::Printf(TEXT("[%s] %s: %s"), Channel == EOWGChatChannel::Allies ? TEXT("Verbündete") : TEXT("Welt"), *Sender, *Text);
	Line.Time = FPlatformTime::Seconds();
	if (ChatLines.Num() > MaxLines)
	{
		ChatLines.RemoveAt(0);
	}
}

FText UOWGUISubsystem::GetChatText() const
{
	constexpr int32 VisibleLines = 8;
	constexpr double VisibleSeconds = 15.0;
	const double Now = FPlatformTime::Seconds();
	FString Text;
	for (int32 Index = FMath::Max(0, ChatLines.Num() - VisibleLines); Index < ChatLines.Num(); ++Index)
	{
		if (bTyping || Now - ChatLines[Index].Time < VisibleSeconds)
		{
			Text += ChatLines[Index].Text + TEXT("\n");
		}
	}
	return FText::FromString(Text.TrimEnd());
}

void UOWGUISubsystem::ShowPlayers(const TArray<FOWGPlayerListEntry>& Entries, int32 Total)
{
	SetWidget(
		SNew(SOWGPlayersMenu)
		.Entries(Entries)
		.Total(Total)
		.OnClose(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud)),
		true);
	CloseToGame({ EKeys::P });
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

void UOWGUISubsystem::SetWidget(const TSharedPtr<SWidget>& NewWidget, bool bMenu, const TSharedPtr<SWidget>& Focus)
{
	bTyping = false;
	bReading = false;
	StaffMenu.Reset();
	SetCloseKeys(FSimpleDelegate());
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
			FInputModeUIOnly Mode;
			if (Focus)
			{
				Mode.SetWidgetToFocus(Focus);
			}
			Player->SetInputMode(Mode);
		}
		else
		{
			Player->SetInputMode(FInputModeGameOnly());
		}
	}
}

void UOWGUISubsystem::SetCloseKeys(const FSimpleDelegate& OnClose, const TArray<FKey>& Keys)
{
	if (MenuKeys)
	{
		MenuKeys->Set(OnClose, Keys);
	}
}

void UOWGUISubsystem::CloseToGame(const TArray<FKey>& Keys)
{
	SetCloseKeys(FSimpleDelegate::CreateUObject(this, &UOWGUISubsystem::ShowHud), Keys);
}

void UOWGUISubsystem::Notify(const FString& Message)
{
	Notice = Message;
	NoticeTime = FPlatformTime::Seconds();
}

FText UOWGUISubsystem::GetNoticeText() const
{
	// Laengere Saetze bleiben laenger stehen.
	const double VisibleSeconds = FMath::Clamp(Notice.Len() * 0.06, 3.0, 12.0);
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
	// Im Spiel nur das Noetigste: gewaehlter Gegenstand und Gewicht. Alles andere zeigen Schnellleiste und Inventar.
	FString Text;
	const int32 Count = Inventory->CountItem(Player->SelectedItem);
	if (const FOWGItemRow* Row = Count > 0 ? Data.Find<FOWGItemRow>(Data.Items, Player->SelectedItem) : nullptr)
	{
		Text = FString::Printf(TEXT("%d x %s\n"), Count, *Row->DisplayName);
	}
	Text += FString::Printf(TEXT("%.0f von %.0f kg%s\nEsc: Menü und Tasten"), Inventory->GetWeight(), Inventory->GetCarryLimit(),
		Inventory->GetWeight() > Inventory->GetCarryLimit() ? TEXT("  ÜBERLADEN") : TEXT(""));
	return FText::FromString(Text);
}

FText UOWGUISubsystem::GetBuildingText() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGBuildableRow* Row = Player.IsValid() ? Data.Find<FOWGBuildableRow>(Data.Buildables, Player->PendingBuildable) : nullptr;
	return Row ? FText::FromString(FString::Printf(
		TEXT("Du baust: %s\nLinksklick setzt     Mausrad oder R dreht     Alt  Einrasten %s\nEsc oder Rechtsklick  Bauen beenden     B  anderes Teil"),
		*Row->DisplayName, Player->bSnapping ? TEXT("an") : TEXT("aus"))) : FText::GetEmpty();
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

FText UOWGUISubsystem::GetEffectText() const
{
	const AOWGCharacter* Character = Player.IsValid() ? Player->GetPawn<AOWGCharacter>() : nullptr;
	FString Text;
	if (Character)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		for (const FName Id : Character->GetShownEffects())
		{
			if (const FOWGEffectRow* Row = Data.Find<FOWGEffectRow>(Data.Effects, Id))
			{
				Text += FString::Printf(TEXT("%s %s\n"), Row->bGood ? TEXT("+") : TEXT("!"), *Row->DisplayName);
			}
		}
	}
	return FText::FromString(Text.TrimEnd());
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
