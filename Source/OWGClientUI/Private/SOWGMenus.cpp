#include "SOWGMenus.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGPlayerController.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	TSharedRef<SWidget> MakeText(const FString& Text, int32 Size)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(Text))
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}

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

	void AddRow(const TSharedRef<SVerticalBox>& Box, const TSharedRef<SWidget>& Row)
	{
		Box->AddSlot()
			.AutoHeight()
			.Padding(6.f)
			[
				Row
			];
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

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(TEXT("Mit Server verbinden"), 24));
	if (!InArgs._Message.IsEmpty())
	{
		AddRow(Box, MakeText(InArgs._Message, 14));
	}
	AddRow(Box, SAssignNew(Address, SEditableTextBox).Text(FText::FromString(TEXT("127.0.0.1:7777"))));
	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGConnectMenu::Connect)[MakeText(TEXT("Verbinden"), 16)]);
	ChildSlot[MakeScreen(Box)];
}

FReply SOWGConnectMenu::Connect()
{
	const FString Target = Address->GetText().ToString().TrimStartAndEnd();
	if (Player.IsValid() && !Target.IsEmpty())
	{
		Player->ClientTravel(Target, TRAVEL_Absolute);
	}
	return FReply::Handled();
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
