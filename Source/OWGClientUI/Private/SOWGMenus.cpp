#include "SOWGMenus.h"

#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "OWGBuildSettings.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGPlayerController.h"
#include "OWGServerList.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"

using namespace OWGSlate;

namespace
{
	/** Dunkler Vollbild-Hintergrund mit mittig gestapeltem Inhalt */
	TSharedRef<SWidget> MakeScreen(const TSharedRef<SVerticalBox>& Content)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				Content
			];
	}

	FReply QuitGame(const TWeakObjectPtr<AOWGPlayerController>& Player)
	{
		if (Player.IsValid())
		{
			Player->ConsoleCommand(TEXT("quit"));
		}
		return FReply::Handled();
	}

	FString GetEpochName(FName Epoch)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Epoch);
		return Row ? Row->DisplayName : Epoch.ToString();
	}

	FString DescribeCharacter(const FOWGCharacterSummary& Character)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Character.Epoch);
		const int32 StageIndex = Character.Stage - 1;
		const FString Stage = Row && Row->Stages.IsValidIndex(StageIndex) ? Row->Stages[StageIndex] : FString();
		return FString::Printf(TEXT("%s (%s, %s)"), *Character.Name, *GetEpochName(Character.Epoch), *Stage);
	}
}

void SOWGConnectMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnSettings = InArgs._OnSettings;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Server wählen"), 24));
	if (!InArgs._Message.IsEmpty())
	{
		AddRow(Box, MakeText(InArgs._Message, 14));
	}
	AddRow(Box, SAssignNew(ServerBox, SVerticalBox));
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGConnectMenu::LoadList)[MakeText(TEXT("Liste neu laden"), 12)]);
	AddRow(Box, MakeText(TEXT("Oder Adresse eingeben"), 16));
	AddRow(Box, SAssignNew(Address, SEditableTextBox).Text(FText::FromString(OWGBuildSettings::DefaultServerAddress)));
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGConnectMenu::Connect)[MakeText(TEXT("Verbinden"), 16)]);
	AddRow(Box,
		SNew(STextBlock)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
		.Text_Lambda([this] { return FText::FromString(Status); }));
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGConnectMenu::OpenSettings)[MakeText(TEXT("Einstellungen"), 16)]);
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGConnectMenu::Quit)[MakeText(TEXT("Spiel beenden"), 16)]);
	ChildSlot[MakeScreen(Box)];

	LoadList();
}

FReply SOWGConnectMenu::LoadList()
{
	const FString Url = OWGBuildSettings::ServerListUrl;
	if (Url.IsEmpty())
	{
		ShowListMessage(TEXT("Keine Serverliste eingestellt."));
		return FReply::Handled();
	}

	ShowListMessage(TEXT("Serverliste wird geladen ..."));
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(10.f);
	Request->OnProcessRequestComplete().BindSP(this, &SOWGConnectMenu::HandleListLoaded);
	Request->ProcessRequest();
	return FReply::Handled();
}

void SOWGConnectMenu::HandleListLoaded(FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
{
	constexpr int32 MaxBytes = 1024 * 1024;
	TArray<FOWGServerInfo> Servers;
	if (!bConnected || !Response.IsValid() || Response->GetResponseCode() != 200)
	{
		ShowListMessage(TEXT("Die Serverliste ist gerade nicht erreichbar."));
	}
	else if (Response->GetContent().Num() > MaxBytes || !OWGServerList::Parse(Response->GetContentAsString(), Servers))
	{
		ShowListMessage(TEXT("Die Serverliste ist fehlerhaft."));
	}
	else if (Servers.IsEmpty())
	{
		ShowListMessage(TEXT("Zurzeit sind keine Server eingetragen."));
	}
	else
	{
		ShowServers(Servers);
	}
}

void SOWGConnectMenu::ShowListMessage(const FString& Text)
{
	ServerBox->ClearChildren();
	AddRow(ServerBox.ToSharedRef(), MakeText(Text, 14));
}

void SOWGConnectMenu::ShowServers(const TArray<FOWGServerInfo>& Servers)
{
	ServerBox->ClearChildren();
	for (const FOWGServerInfo& Server : Servers)
	{
		const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
		AddRow(Lines, MakeText(Server.Name, 16), 2.f);
		if (!Server.Details.IsEmpty())
		{
			AddRow(Lines, MakeText(Server.Details, 11), 1.f);
		}
		if (!Server.Description.IsEmpty())
		{
			AddRow(Lines, MakeText(Server.Description, 11), 1.f);
		}
		const FString Target = FString::Printf(TEXT("%s:%d"), *Server.Address, Server.Port);
		AddRow(ServerBox.ToSharedRef(), SNew(SButton).OnClicked(this, &SOWGConnectMenu::ConnectTo, Target)[Lines], 3.f);
	}
}

FReply SOWGConnectMenu::Connect()
{
	return ConnectTo(Address->GetText().ToString().TrimStartAndEnd());
}

FReply SOWGConnectMenu::ConnectTo(FString Target)
{
	// Jeder weitere Klick wuerde den laufenden Versuch abbrechen und von vorn beginnen.
	constexpr double RetrySeconds = 5.0;
	const double Now = FPlatformTime::Seconds();
	if (Player.IsValid() && !Target.IsEmpty() && Now >= NextConnectTime)
	{
		NextConnectTime = Now + RetrySeconds;
		Status = FString::Printf(TEXT("Verbinde mit %s ... Ohne Antwort meldet sich das Spiel nach etwa einer Minute."), *Target);
		Player->ClientTravel(Target, TRAVEL_Absolute);
	}
	return FReply::Handled();
}

FReply SOWGConnectMenu::OpenSettings()
{
	OnSettings.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGConnectMenu::Quit()
{
	return QuitGame(Player);
}

void SOWGPauseMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnSettings = InArgs._OnSettings;
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Pause"), 24));
	AddRow(Box, MakeText(TEXT("Die Welt läuft weiter, deine Figur ist nicht geschützt."), 14));
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGPauseMenu::Close)[MakeText(TEXT("Weiterspielen"), 16)]);
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGPauseMenu::OpenSettings)[MakeText(TEXT("Einstellungen"), 16)]);
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGPauseMenu::Quit)[MakeText(TEXT("Spiel beenden"), 16)]);
	ChildSlot[MakeScreen(Box)];
}

FReply SOWGPauseMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGPauseMenu::OpenSettings()
{
	OnSettings.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGPauseMenu::Quit()
{
	return QuitGame(Player);
}

void SOWGCharacterMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	Epochs = InArgs._Epochs;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Charakter wählen"), 24));
	if (!InArgs._Message.IsEmpty())
	{
		AddRow(Box, MakeText(InArgs._Message, 14));
	}
	for (const FOWGCharacterSummary& Character : InArgs._Characters)
	{
		AddRow(Box, SNew(SButton).OnClicked(this, &SOWGCharacterMenu::Select, Character.Id)[MakeText(DescribeCharacter(Character), 16)]);
	}

	// Ohne Anmeldung schickt der Server keine Epochen, dann gibt es nichts zu erstellen.
	if (!Epochs.IsEmpty())
	{
		AddRow(Box, MakeText(TEXT("Neuer Charakter"), 18));
		AddRow(Box, SAssignNew(Name, SEditableTextBox).HintText(FText::FromString(TEXT("Name"))));
		AddRow(Box, SNew(SButton).OnClicked(this, &SOWGCharacterMenu::NextEpoch)[SNew(STextBlock).Text(this, &SOWGCharacterMenu::GetEpochText)]);
		AddRow(Box, SNew(SButton).OnClicked(this, &SOWGCharacterMenu::ToggleGender)[SNew(STextBlock).Text(this, &SOWGCharacterMenu::GetGenderText)]);
		AddRow(Box, SNew(SButton).OnClicked(this, &SOWGCharacterMenu::Create)[MakeText(TEXT("Erstellen"), 16)]);
	}
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGCharacterMenu::Quit)[MakeText(TEXT("Spiel beenden"), 16)]);
	ChildSlot[MakeScreen(Box)];
}

FReply SOWGCharacterMenu::Select(FGuid CharacterId)
{
	if (Player.IsValid())
	{
		Player->ServerSelectCharacter(CharacterId);
	}
	return FReply::Handled();
}

FReply SOWGCharacterMenu::Quit()
{
	return QuitGame(Player);
}

FReply SOWGCharacterMenu::NextEpoch()
{
	EpochIndex = (EpochIndex + 1) % Epochs.Num();
	return FReply::Handled();
}

FReply SOWGCharacterMenu::ToggleGender()
{
	bFemale = !bFemale;
	return FReply::Handled();
}

FReply SOWGCharacterMenu::Create()
{
	if (Player.IsValid())
	{
		Player->ServerCreateCharacter(Name->GetText().ToString(), Epochs[EpochIndex], bFemale);
	}
	return FReply::Handled();
}

FText SOWGCharacterMenu::GetEpochText() const
{
	return FText::FromString(FString::Printf(TEXT("Epoche: %s (klicken zum Wechseln)"), *GetEpochName(Epochs[EpochIndex])));
}

FText SOWGCharacterMenu::GetGenderText() const
{
	return FText::FromString(FString::Printf(TEXT("Geschlecht: %s (klicken zum Wechseln)"), bFemale ? TEXT("weiblich") : TEXT("männlich")));
}
