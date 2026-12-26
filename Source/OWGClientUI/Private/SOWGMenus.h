#pragma once

#include "CoreMinimal.h"
#include "Interfaces/IHttpRequest.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SEditableTextBox;
class SVerticalBox;
struct FOWGServerInfo;

DECLARE_DELEGATE_OneParam(FOWGOnConnecting, const FString&);

/** Auswahl aus der Serverliste oder Eingabe einer Adresse von Hand */
class SOWGConnectMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGConnectMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FString, Message)
		SLATE_EVENT(FSimpleDelegate, OnSettings)
		SLATE_EVENT(FSimpleDelegate, OnInfo)
		/** Die Verbindung zu dieser Adresse laeuft */
		SLATE_EVENT(FOWGOnConnecting, OnConnecting)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	void Travel(const FString& Target);
	FReply Connect();
	FReply ConnectTo(FString Target);
	FReply LoadList();
	FReply OpenSettings();
	FReply OpenInfo();
	FReply Quit();
	void HandleListLoaded(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnected);
	void ShowServers(const TArray<FOWGServerInfo>& Servers);
	/** Ersetzt die Liste durch eine einzelne Zeile. */
	void ShowListMessage(const FString& Text);

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnSettings;
	FSimpleDelegate OnInfo;
	FOWGOnConnecting OnConnecting;
	TSharedPtr<SEditableTextBox> Address;
	TSharedPtr<SVerticalBox> ServerBox;
	FString Status;
	double NextConnectTime = 0.0;
};

/** Pausenmenue (Esc). Das Spiel auf dem Server laeuft weiter. */
class SOWGPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGPauseMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_EVENT(FSimpleDelegate, OnSettings)
		SLATE_EVENT(FSimpleDelegate, OnInfo)
		/** Nur gesetzt, wenn der Spieler Rechte hat */
		SLATE_EVENT(FSimpleDelegate, OnStaff)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Close();
	FReply OpenSettings();
	FReply OpenInfo();
	FReply OpenStaff();
	FReply Quit();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnSettings;
	FSimpleDelegate OnInfo;
	FSimpleDelegate OnStaff;
	FSimpleDelegate OnClose;
};

DECLARE_DELEGATE_OneParam(FOWGOnEpochShown, FName);

/** Vorhandene Charaktere waehlen oder einen neuen erstellen */
class SOWGCharacterMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGCharacterMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(TArray<FOWGCharacterSummary>, Characters)
		SLATE_ARGUMENT(TArray<FName>, Epochs)
		SLATE_ARGUMENT(FString, Message)
		/** Der Hintergrund richtet sich nach der gezeigten Epoche. */
		SLATE_EVENT(FOWGOnEpochShown, OnEpochShown)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply ShowSelection();
	FReply ShowCreation();
	/** Gemeinsamer Aufbau: Figur in der Mitte, Tafel rechts, Hauptknopf unten */
	void Show(const FString& Title, const TSharedRef<SWidget>& Side, const TSharedRef<SWidget>& Middle, const TSharedRef<SWidget>& Bottom);
	TSharedRef<SWidget> MakeFigure(FName Epoch, bool bWoman) const;

	FReply Pick(int32 Index);
	FReply PickEpoch(int32 Index);
	FReply PickGender(bool bInFemale);
	FReply Enter();
	FReply Create();
	FReply Quit();
	FSlateColor GetCharacterColor(int32 Index) const;
	FSlateColor GetEpochColor(int32 Index) const;
	FSlateColor GetGenderColor(bool bWoman) const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	TArray<FOWGCharacterSummary> Characters;
	TArray<FName> Epochs;
	FString Message;
	FOWGOnEpochShown OnEpochShown;
	int32 Selected = 0;
	int32 EpochIndex = 0;
	bool bFemale = false;
	TSharedPtr<SEditableTextBox> Name;
};
