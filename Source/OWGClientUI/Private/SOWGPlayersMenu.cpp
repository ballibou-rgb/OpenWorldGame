#include "SOWGPlayersMenu.h"

#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace OWGSlate;

namespace
{
	TSharedRef<SWidget> MakeLine(const FString& Name, const FString& Epoch, const FString& Stage, const FString& Group, const FString& Online)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox);
		const TPair<const FString*, float> Cells[] = { {&Name, 220.f}, {&Epoch, 160.f}, {&Stage, 200.f}, {&Group, 200.f}, {&Online, 90.f} };
		for (const TPair<const FString*, float>& Cell : Cells)
		{
			Line->AddSlot().AutoWidth()
				[
					SNew(SBox).WidthOverride(Cell.Value)[MakeText(*Cell.Key, 14)]
				];
		}
		return Line;
	}
}

void SOWGPlayersMenu::Construct(const FArguments& InArgs)
{
	OnClose = InArgs._OnClose;

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	int32 Online = 0;
	for (const FOWGPlayerListEntry& Entry : InArgs._Entries)
	{
		const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Entry.Epoch);
		const int32 StageIndex = Entry.Stage - 1;
		AddRow(List, MakeLine(Entry.Name, Row ? Row->DisplayName : Entry.Epoch.ToString(),
			Row && Row->Stages.IsValidIndex(StageIndex) ? Row->Stages[StageIndex] : FString(),
			Entry.Group, Entry.bOnline ? TEXT("online") : TEXT("")), 2.f);
		Online += Entry.bOnline;
	}

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(FString::Printf(TEXT("Spieler: %d, davon %d online"), InArgs._Total, Online), 24));
	AddRow(Box, MakeLine(TEXT("Name"), TEXT("Epoche"), TEXT("Stufe"), TEXT("Gruppe"), TEXT("")));
	AddRow(Box, MakePicture(TEXT("Divider"), 520.f, 26.f), 0.f);
	AddRow(Box, SNew(SBox).WidthOverride(900.f).HeightOverride(480.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]]);
	if (InArgs._Entries.Num() < InArgs._Total)
	{
		AddRow(Box, MakeText(FString::Printf(TEXT("Angezeigt werden die ersten %d."), InArgs._Entries.Num()), 13));
	}
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGPlayersMenu::Close)[MakeText(TEXT("Zurück zum Spiel"), 16)]);
	ChildSlot[MakeWindow(Box)];
}

FReply SOWGPlayersMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
