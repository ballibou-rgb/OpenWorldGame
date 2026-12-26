#include "SOWGMenus.h"

#include "HAL/PlatformTime.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "OWGAccount.h"
#include "OWGBuildSettings.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGPlayerController.h"
#include "OWGServerList.h"
#include "OWGSlateHelpers.h"
#include "OWGSystemInfo.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SOverlay.h"

using namespace OWGSlate;

namespace
{
	const FLinearColor ChosenColor(1.f, 0.92f, 0.7f);
	const FLinearColor OtherColor(0.6f, 0.6f, 0.6f);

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

	FString GetStageName(const FOWGCharacterSummary& Character)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Character.Epoch);
		const int32 StageIndex = Character.Stage - 1;
		return Row && Row->Stages.IsValidIndex(StageIndex) ? Row->Stages[StageIndex] : FString();
	}

	/** Name des Spiels mit Zierlinie, oben auf jedem Startbildschirm */
	TSharedRef<SWidget> MakeLogo(const FString& Subtitle)
	{
		const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
		Box->AddSlot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(OWGBuildSettings::GameTitle))
				.Font(OWGArt::GetTitleFont(54))
				.ColorAndOpacity(OWGArt::Gold)
				.ShadowOffset(FVector2D(3.0, 4.0))
				.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f))
			];
		Box->AddSlot().AutoHeight().HAlign(HAlign_Center)
			[
				MakePicture(TEXT("Divider"), 640.f, 32.f)
			];
		Box->AddSlot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeText(Subtitle, 20)
			];
		return Box;
	}

	/** Eine Karte zum Anklicken: links das Wappen der Epoche, rechts Text */
	TSharedRef<SWidget> MakeEpochCard(FName Epoch, const FString& Title, const FString& Text)
	{
		const TSharedRef<SVerticalBox> Lines = SNew(SVerticalBox);
		AddRow(Lines, MakeText(Title, 18), 1.f);
		AddRow(Lines, MakeText(Text, 14), 1.f);
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				MakePicture(TEXT("Emblem_") + Epoch.ToString(), 64.f, 64.f)
			]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(12.f)
			[
				Lines
			];
	}
}

void SOWGConnectMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnSettings = InArgs._OnSettings;
	OnInfo = InArgs._OnInfo;
	OnConnecting = InArgs._OnConnecting;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	if (!InArgs._Message.IsEmpty())
	{
		AddRow(Box, MakeText(InArgs._Message, 15));
	}
	AddRow(Box, SAssignNew(ServerBox, SVerticalBox));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGConnectMenu::LoadList)[MakeText(TEXT("Liste neu laden"), 14)]);
	AddRow(Box, MakePicture(TEXT("Divider"), 520.f, 26.f));
	AddRow(Box, MakeText(TEXT("Eigene Adresse"), 15));
	AddRow(Box, SAssignNew(Address, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(16))
		.Text(FText::FromString(OWGBuildSettings::DefaultServerAddress)));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGConnectMenu::Connect)[MakeText(TEXT("Verbinden"), 20)]);
	AddRow(Box, SNew(SBox).WidthOverride(520.f)
		[
			SNew(STextBlock)
			.Font(OWGArt::GetFont(14))
			.ColorAndOpacity(OWGArt::Cream)
			.AutoWrapText(true)
			.Text_Lambda([this] { return FText::FromString(Status); })
		]);

	const TSharedRef<SVerticalBox> Corner = SNew(SVerticalBox);
	AddRow(Corner, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGConnectMenu::OpenInfo)[MakeText(OWGSystemInfo::GetDriverHint().IsEmpty() ? TEXT("Infos") : TEXT("Infos (1 Hinweis)"), 16)]);
	AddRow(Corner, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGConnectMenu::OpenSettings)[MakeText(TEXT("Einstellungen"), 16)]);
	AddRow(Corner, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGConnectMenu::Quit)[MakeText(TEXT("Spiel beenden"), 16)]);

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(48.f)
		[
			MakeLogo(TEXT("Wähle deine Welt"))
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(70.f)
		[
			MakePanel(Box)
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(32.f)
		[
			Corner
		]
	];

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
		AddRow(ServerBox.ToSharedRef(), SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGConnectMenu::ConnectTo, Target)[Lines], 3.f);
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
		Status = FString::Printf(TEXT("Deine Anmeldung für %s wird geprüft ..."), *Target);
		if (!FOWGAccount::IsNeeded())
		{
			Travel(Target);
			return FReply::Handled();
		}
		const TWeakPtr<SWidget> Weak = AsShared();
		FOWGAccount::Get().RequestTicket(Target, [this, Weak, Target](bool bReady, const FString& Message)
		{
			const TSharedPtr<SWidget> Alive = Weak.Pin();
			if (!Alive)
			{
				return;
			}
			if (bReady && Player.IsValid())
			{
				Travel(Target);
			}
			else
			{
				Status = Message;
				NextConnectTime = 0.0;
			}
		});
	}
	return FReply::Handled();
}

void SOWGConnectMenu::Travel(const FString& Target)
{
	Player->ClientTravel(Target, TRAVEL_Absolute);
	OnConnecting.ExecuteIfBound(Target); // Danach ist dieses Fenster zu.
}

FReply SOWGConnectMenu::OpenInfo()
{
	OnInfo.ExecuteIfBound();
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
	OnInfo = InArgs._OnInfo;
	OnStaff = InArgs._OnStaff;
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Pause"), 30));
	AddRow(Box, MakeText(TEXT("Die Welt läuft weiter, deine Figur ist nicht geschützt."), 14));
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGPauseMenu::Close)[MakeText(TEXT("Weiterspielen"), 18)]);
	if (OnStaff.IsBound())
	{
		AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGPauseMenu::OpenStaff)[MakeText(TEXT("Moderation"), 18)]);
	}
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGPauseMenu::OpenInfo)[MakeText(TEXT("Infos"), 18)]);
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGPauseMenu::OpenSettings)[MakeText(TEXT("Einstellungen"), 18)]);
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGPauseMenu::Quit)[MakeText(TEXT("Spiel beenden"), 18)]);
	AddRow(Box, MakePicture(TEXT("Divider"), 520.f, 26.f));
	AddRow(Box, MakeText(TEXT("Tab  Inventar     B  Bauen     J  Aufgaben und Gruppe     M  Karte     P  Spielerliste"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("Dieselbe Taste oder Esc schließt jedes Fenster wieder."), 14), 2.f);
	AddRow(Box, MakeText(TEXT("Enter  Chat mit allen     V  Chat mit Gruppe und Verbündeten     F10  FPS und Ping"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("E  benutzen, füttern     F  essen, anlegen     X  abreißen     G  Begleiter"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("E mit Bauhammer in der Hand  Bauteil reparieren     E mit Schloss oder Dietrich  Tür und Truhe"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("Im Chat  @Name Nachricht  schickt eine Brieftaube"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("Links  schlagen, spannen, graben     Mitte  schwerer Schlag"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("Rechts  blocken, aufschütten     Rechts + Leertaste  ausweichen"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("1 bis 9  Schnellleiste, noch einmal legt weg     0  Hand leeren     Q  nächster Gegenstand"), 14), 2.f);
	AddRow(Box, MakeText(TEXT("Beim Bauen: Esc, Rechtsklick oder 1 bis 9 beendet, B wählt ein anderes Teil     Umschalt  rennen     Strg  schleichen     C  absteigen     Mausrad  Kamera heran und weg"), 14), 2.f);
	ChildSlot[MakeWindow(Box)];
}

FReply SOWGPauseMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGPauseMenu::OpenStaff()
{
	OnStaff.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGPauseMenu::OpenInfo()
{
	OnInfo.ExecuteIfBound();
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
	Characters = InArgs._Characters;
	Epochs = InArgs._Epochs;
	Message = InArgs._Message;
	OnEpochShown = InArgs._OnEpochShown;
	// Ohne Anmeldung schickt der Server keine Epochen, dann gibt es nichts zu erstellen.
	if (Characters.IsEmpty() && !Epochs.IsEmpty())
	{
		ShowCreation();
	}
	else
	{
		ShowSelection();
	}
}

void SOWGCharacterMenu::Show(const FString& Title, const TSharedRef<SWidget>& Side, const TSharedRef<SWidget>& Middle, const TSharedRef<SWidget>& Bottom)
{
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(36.f)
		[
			MakeLogo(Title)
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			Middle
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(36.f)
		[
			MakePanel(SNew(SBox).WidthOverride(400.f)[Side])
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(40.f)
		[
			Bottom
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(32.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGCharacterMenu::Quit)[MakeText(TEXT("Spiel beenden"), 16)]
		]
	];
}

TSharedRef<SWidget> SOWGCharacterMenu::MakeFigure(FName Epoch, bool bWoman) const
{
	// Figure_Roman_Male.png und so weiter. Bis es diese Bilder gibt, steht hier das Wappen.
	const FString Figure = FString::Printf(TEXT("Figure_%s_%s"), *Epoch.ToString(), bWoman ? TEXT("Female") : TEXT("Male"));
	return OWGArt::Find(Figure) ? MakePicture(Figure, 480.f, 720.f) : MakePicture(TEXT("Emblem_") + Epoch.ToString(), 340.f, 340.f);
}

FReply SOWGCharacterMenu::ShowSelection()
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	AddRow(List, MakeText(TEXT("Deine Charaktere"), 20));
	if (!Message.IsEmpty())
	{
		AddRow(List, MakeText(Message, 14));
	}
	for (int32 Index = 0; Index < Characters.Num(); ++Index)
	{
		const FOWGCharacterSummary& Character = Characters[Index];
		AddRow(List,
			SNew(SButton)
			.ButtonStyle(&OWGArt::GetButtonStyle())
			.ButtonColorAndOpacity(this, &SOWGCharacterMenu::GetCharacterColor, Index)
			.OnClicked(this, &SOWGCharacterMenu::Pick, Index)
			[
				MakeEpochCard(Character.Epoch, Character.Name, FString::Printf(TEXT("%s, %s"), *GetStageName(Character), *GetEpochName(Character.Epoch)))
			], 3.f);
	}
	if (!Epochs.IsEmpty())
	{
		AddRow(List, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGCharacterMenu::ShowCreation)[MakeText(TEXT("Neuer Charakter"), 16)]);
	}

	const TSharedRef<SVerticalBox> Middle = SNew(SVerticalBox);
	const TSharedRef<SVerticalBox> Bottom = SNew(SVerticalBox);
	if (Characters.IsValidIndex(Selected))
	{
		const FOWGCharacterSummary& Character = Characters[Selected];
		OnEpochShown.ExecuteIfBound(Character.Epoch);
		Middle->AddSlot().AutoHeight().HAlign(HAlign_Center)[MakeFigure(Character.Epoch, Character.bFemale)];
		Middle->AddSlot().AutoHeight().HAlign(HAlign_Center)[MakeText(Character.Name, 34)];
		AddRow(Bottom, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGCharacterMenu::Enter)[MakeText(TEXT("Welt betreten"), 26)]);
	}
	Show(TEXT("Wähle deinen Charakter"), List, Middle, Bottom);
	return FReply::Handled();
}

FReply SOWGCharacterMenu::ShowCreation()
{
	const FString OldName = Name.IsValid() ? Name->GetText().ToString() : FString();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FName Epoch = Epochs[EpochIndex];
	OnEpochShown.ExecuteIfBound(Epoch);

	const TSharedRef<SVerticalBox> Side = SNew(SVerticalBox);
	AddRow(Side, MakeText(TEXT("Epoche"), 20));
	for (int32 Index = 0; Index < Epochs.Num(); ++Index)
	{
		const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Epochs[Index]);
		const FOWGBiomeRow* Biome = Row ? Data.Find<FOWGBiomeRow>(Data.Biomes, Row->StartBiome) : nullptr;
		AddRow(Side,
			SNew(SButton)
			.ButtonStyle(&OWGArt::GetButtonStyle())
			.ButtonColorAndOpacity(this, &SOWGCharacterMenu::GetEpochColor, Index)
			.OnClicked(this, &SOWGCharacterMenu::PickEpoch, Index)
			[
				MakeEpochCard(Epochs[Index], GetEpochName(Epochs[Index]), Biome ? FString(TEXT("Start: ")) + Biome->DisplayName : FString())
			], 3.f);
	}
	if (const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Epoch))
	{
		AddRow(Side,
			SNew(STextBlock)
			.Text(FText::FromString(Row->Description))
			.Font(OWGArt::GetFont(15))
			.ColorAndOpacity(OWGArt::Cream)
			.AutoWrapText(true));
	}
	AddRow(Side, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(3.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).ButtonColorAndOpacity(this, &SOWGCharacterMenu::GetGenderColor, false).OnClicked(this, &SOWGCharacterMenu::PickGender, false)[MakeText(TEXT("Mann"), 16)]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(3.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).ButtonColorAndOpacity(this, &SOWGCharacterMenu::GetGenderColor, true).OnClicked(this, &SOWGCharacterMenu::PickGender, true)[MakeText(TEXT("Frau"), 16)]
		]);
	if (!Characters.IsEmpty())
	{
		AddRow(Side, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGCharacterMenu::ShowSelection)[MakeText(TEXT("Zurück"), 16)]);
	}

	const TSharedRef<SVerticalBox> Bottom = SNew(SVerticalBox);
	if (!Message.IsEmpty())
	{
		AddRow(Bottom, MakeText(Message, 16));
	}
	AddRow(Bottom, SNew(SBox).WidthOverride(420.f)
		[
			SAssignNew(Name, SEditableTextBox)
			.Style(&OWGArt::GetTextBoxStyle())
			.Font(OWGArt::GetFont(20))
			.HintText(FText::FromString(TEXT("Name deines Charakters")))
			.Text(FText::FromString(OldName))
		]);
	AddRow(Bottom, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGCharacterMenu::Create)[MakeText(TEXT("Charakter erschaffen"), 22)]);
	Show(TEXT("Erschaffe deinen Charakter"), Side, MakeFigure(Epoch, bFemale), Bottom);
	return FReply::Handled();
}

FReply SOWGCharacterMenu::Pick(int32 Index)
{
	Selected = Index;
	return ShowSelection();
}

FReply SOWGCharacterMenu::PickEpoch(int32 Index)
{
	EpochIndex = Index;
	return ShowCreation();
}

FReply SOWGCharacterMenu::PickGender(bool bInFemale)
{
	bFemale = bInFemale;
	return ShowCreation();
}

FReply SOWGCharacterMenu::Enter()
{
	if (Player.IsValid() && Characters.IsValidIndex(Selected))
	{
		Player->ServerSelectCharacter(Characters[Selected].Id);
	}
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

FReply SOWGCharacterMenu::Quit()
{
	return QuitGame(Player);
}

FSlateColor SOWGCharacterMenu::GetCharacterColor(int32 Index) const
{
	return Index == Selected ? ChosenColor : OtherColor;
}

FSlateColor SOWGCharacterMenu::GetEpochColor(int32 Index) const
{
	return Index == EpochIndex ? ChosenColor : OtherColor;
}

FSlateColor SOWGCharacterMenu::GetGenderColor(bool bWoman) const
{
	return bWoman == bFemale ? ChosenColor : OtherColor;
}
