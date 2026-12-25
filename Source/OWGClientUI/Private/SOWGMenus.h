#pragma once

#include "CoreMinimal.h"
#include "Interfaces/IHttpRequest.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SEditableTextBox;
class SVerticalBox;
struct FOWGServerInfo;

/** Auswahl aus der Serverliste oder Eingabe einer Adresse von Hand */
class SOWGConnectMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGConnectMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FString, Message)
		SLATE_EVENT(FSimpleDelegate, OnSettings)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Connect();
	FReply ConnectTo(FString Target);
	FReply LoadList();
	FReply OpenSettings();
	FReply Quit();
	void HandleListLoaded(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnected);
	void ShowServers(const TArray<FOWGServerInfo>& Servers);
	/** Ersetzt die Liste durch eine einzelne Zeile. */
	void ShowListMessage(const FString& Text);

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnSettings;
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
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Close();
	FReply OpenSettings();
	FReply Quit();

	TWeakObjectPtr<AOWGPlayerController> Player;
	FSimpleDelegate OnSettings;
	FSimpleDelegate OnClose;
};

/** Vorhandene Charaktere waehlen oder einen neuen erstellen */
class SOWGCharacterMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGCharacterMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(TArray<FOWGCharacterSummary>, Characters)
		SLATE_ARGUMENT(TArray<FName>, Epochs)
		SLATE_ARGUMENT(FString, Message)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Select(FGuid CharacterId);
	FReply NextEpoch();
	FReply ToggleGender();
	FReply Create();
	FReply Quit();
	FText GetEpochText() const;
	FText GetGenderText() const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	TArray<FName> Epochs;
	int32 EpochIndex = 0;
	bool bFemale = false;
	TSharedPtr<SEditableTextBox> Name;
};
