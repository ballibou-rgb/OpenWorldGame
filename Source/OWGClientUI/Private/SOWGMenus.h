#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Widgets/SCompoundWidget.h"

class AOWGPlayerController;
class SEditableTextBox;

/** Eingabe der Server-Adresse */
class SOWGConnectMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SOWGConnectMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AOWGPlayerController>, Player)
		SLATE_ARGUMENT(FString, Message)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FReply Connect();

	TWeakObjectPtr<AOWGPlayerController> Player;
	TSharedPtr<SEditableTextBox> Address;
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
	FText GetEpochText() const;
	FText GetGenderText() const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	TArray<FName> Epochs;
	int32 EpochIndex = 0;
	bool bFemale = false;
	TSharedPtr<SEditableTextBox> Name;
};
