#include "OWGUISubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/PlatformTime.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "SOWGMenus.h"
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
	SetWidget(nullptr, false);
	if (!Player.IsValid())
	{
		return;
	}

	Player->OnShowCharacters.AddUObject(this, &UOWGUISubsystem::ShowCharacters);
	Player->OnEnterWorld.AddUObject(this, &UOWGUISubsystem::ShowHud);
	Player->OnNotify.AddUObject(this, &UOWGUISubsystem::Notify);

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
	SetWidget(SNew(SOWGConnectMenu).Player(Player).Message(LastError), true);
	LastError.Reset();
}

void UOWGUISubsystem::ShowCharacters(
	const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message)
{
	SetWidget(SNew(SOWGCharacterMenu).Player(Player).Characters(Characters).Epochs(Epochs).Message(Message), true);
}

void UOWGUISubsystem::ShowHud()
{
	const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Regular", 14);
	SetWidget(
		SNew(SVerticalBox)
		.Visibility(EVisibility::HitTestInvisible)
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
	FString Text = TEXT("Inventar   [E oder linke Maustaste: abbauen]\n");
	for (const FOWGItemStack& Stack : Inventory->GetStacks())
	{
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
		Text += FString::Printf(TEXT("%d x %s\n"), Stack.Count, Row ? *Row->DisplayName : *Stack.Item.ToString());
	}
	return FText::FromString(Text);
}
