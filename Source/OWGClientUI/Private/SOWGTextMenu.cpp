#include "SOWGTextMenu.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGPlayerController.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"

using namespace OWGSlate;

void SOWGTextMenu::Construct(const FArguments& InArgs)
{
	constexpr float Width = 640.f;
	Player = InArgs._Player;
	Profession = InArgs._Profession;
	OnClose = InArgs._OnClose;

	const TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	const FText Body = FText::FromString(InArgs._Text);
	AddRow(Box, MakeText(InArgs._Title, 24));
	AddRow(Box, MakeWrappedText([Body] { return Body; }, 17, Width), 14.f);

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGSkillRow* Skill = Data.Find<FOWGSkillRow>(Data.Skills, Profession);
	if (Skill)
	{
		const FText Info = FText::FromString(FString::Printf(TEXT("%s: %s\nDie Wahl ist endgültig."), *Skill->DisplayName, *Skill->Info));
		AddRow(Box, MakeWrappedText([Info] { return Info; }, 14, Width));
		AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGTextMenu::Learn)[MakeText(TEXT("Diesen Beruf erlernen"), 16)]);
	}
	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGTextMenu::Close)[MakeText(Skill ? TEXT("Noch nicht") : TEXT("Weiter"), 16)]);

	ChildSlot
	[
		MakeWindow(Box)
	];
}

FReply SOWGTextMenu::Learn()
{
	if (Player.IsValid())
	{
		Player->ServerChooseProfession(Profession);
	}
	return Close();
}

FReply SOWGTextMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}
