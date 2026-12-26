#include "SOWGTradeMenu.h"

#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace OWGSlate;

namespace
{
	constexpr int32 WholeStack = 100000;

	FString DescribeStack(const FOWGItemStack& Stack)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item);
		FString Text = FString::Printf(TEXT("%d x %s"), Stack.Count, *GetItemName(Stack.Item));
		if (Row && Row->Durability > 0)
		{
			Text += FString::Printf(TEXT("  (Zustand %d %%)"), FMath::Max(0, 100 - Stack.Wear * 100 / Row->Durability));
		}
		if (Stack.SpoilIn > 0)
		{
			Text += FString::Printf(TEXT("  (hält %d min)"), Stack.SpoilIn / 60);
		}
		return Text;
	}

	TSharedRef<SWidget> MakeScroll(const TSharedRef<SVerticalBox>& List)
	{
		return SNew(SBox).WidthOverride(430.f).HeightOverride(480.f)[SNew(SScrollBox) + SScrollBox::Slot()[List]];
	}
}

void SOWGTradeMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	const FOWGTradeView& View = InArgs._View;
	Revision = View.Revision;

	const TSharedRef<SVerticalBox> Own = SNew(SVerticalBox);
	AddRow(Own, MakeText(TEXT("Dein Inventar"), 18));
	for (const FOWGItemStack& Stack : View.Own)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[MakeWithIcon(TEXT("Items"), Stack.Item, GetEpoch(Player), 32.f, MakeText(DescribeStack(Stack), 13))];
		for (const int32 Amount : { 1, 10, WholeStack })
		{
			Line->AddSlot().AutoWidth()
				[
					SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).OnClicked(this, &SOWGTradeMenu::Change, Stack.Item, Amount)
					[
						MakeText(Amount == WholeStack ? FString(TEXT("alle")) : FString::Printf(TEXT("%d"), Amount), 12)
					]
				];
		}
		AddRow(Own, Line, 1.f);
	}

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	AddRow(Box, MakeText(FString::Printf(TEXT("Handel mit %s"), *View.Partner), 24));
	AddRow(Box, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f)[MakeScroll(Own)]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f)[MakeScroll(MakeOffer(TEXT("Du gibst"), View.OwnOffer, /*bOwn*/ true, View.bOwnAccepted))]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f)[MakeScroll(MakeOffer(TEXT("Du bekommst"), View.PartnerOffer, /*bOwn*/ false, View.bPartnerAccepted))]);
	AddRow(Box, MakeText(TEXT("Getauscht wird erst, wenn beide zusagen. Jede Änderung hebt die Zusagen wieder auf."), 13));
	AddRow(Box, SNew(STextBlock).Text(InArgs._Notice).Font(GetTextFont(14)).ColorAndOpacity(OWGArt::Gold));
	AddRow(Box, SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(4.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGTradeMenu::Accept)[MakeText(TEXT("Zusagen"), 20)]
		]
		+ SHorizontalBox::Slot().FillWidth(1.f).Padding(4.f)
		[
			SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGTradeMenu::Cancel)[MakeText(TEXT("Abbrechen"), 20)]
		]);
	ChildSlot[MakeWindow(Box)];
}

TSharedRef<SVerticalBox> SOWGTradeMenu::MakeOffer(const FString& Title, const TArray<FOWGItemStack>& Stacks, bool bOwn, bool bAccepted)
{
	const TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	AddRow(List, MakeText(Title, 18));
	AddRow(List, MakeText(bAccepted ? TEXT("Zugesagt") : TEXT("Noch nicht zugesagt"), 13));
	for (const FOWGItemStack& Stack : Stacks)
	{
		const TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[MakeWithIcon(TEXT("Items"), Stack.Item, GetEpoch(Player), 32.f, MakeText(DescribeStack(Stack), 13))];
		if (bOwn)
		{
			Line->AddSlot().AutoWidth()
				[
					SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).OnClicked(this, &SOWGTradeMenu::Change, Stack.Item, -Stack.Count)[MakeText(TEXT("zurück"), 12)]
				];
		}
		AddRow(List, Line, 1.f);
	}
	return List;
}

FReply SOWGTradeMenu::Change(FName Item, int32 Amount)
{
	if (Player.IsValid())
	{
		Player->ServerChangeOffer(Item, Amount);
	}
	return FReply::Handled();
}

FReply SOWGTradeMenu::Accept()
{
	if (Player.IsValid())
	{
		Player->ServerAcceptTrade(Revision);
	}
	return FReply::Handled();
}

FReply SOWGTradeMenu::Cancel()
{
	if (Player.IsValid())
	{
		Player->ServerEndTrade();
	}
	return FReply::Handled();
}
