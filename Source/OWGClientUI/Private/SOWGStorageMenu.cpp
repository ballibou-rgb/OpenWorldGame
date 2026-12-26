#include "SOWGStorageMenu.h"

#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"

using namespace OWGSlate;

void SOWGStorageMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> StorageList = MakeList(InArgs._Title, InArgs._Contents, /*bStore*/ false);
	const TSharedRef<SVerticalBox> OwnList = MakeList(TEXT("Dein Inventar"), InArgs._Own, /*bStore*/ true);
	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGStorageMenu::Close)[MakeText(TEXT("Schließen"), 16)]);
	AddRow(Box, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(20.f)
		[
			StorageList
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(20.f)
		[
			OwnList
		]);

	ChildSlot
	[
		MakeWindow(Box)
	];
}

TSharedRef<SVerticalBox> SOWGStorageMenu::MakeList(const FString& Title, const TArray<FOWGItemStack>& Stacks, bool bStore)
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	AddRow(List, MakeText(Title, 18));
	for (const FOWGItemStack& Stack : Stacks)
	{
		const FString Label = FString::Printf(TEXT("%d x %s"), Stack.Count, *GetItemName(Stack.Item));
		AddRow(List, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGStorageMenu::Move, Stack.Item, bStore)[MakeWithIcon(TEXT("Items"), Stack.Item, GetEpoch(Player), 32.f, MakeText(Label, 12))], 2.f);
	}
	return List;
}

FReply SOWGStorageMenu::Move(FName Item, bool bStore)
{
	if (Player.IsValid())
	{
		Player->ServerMoveStorage(Item, bStore);
	}
	return FReply::Handled();
}

FReply SOWGStorageMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
