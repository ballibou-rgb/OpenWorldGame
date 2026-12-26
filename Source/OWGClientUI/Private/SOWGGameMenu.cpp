#include "SOWGGameMenu.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Misc/DateTime.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGPlayerState.h"
#include "OWGSlateHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"

using namespace OWGSlate;

namespace
{
	const TCHAR* GetRelationName(EOWGRelation Relation)
	{
		switch (Relation)
		{
		case EOWGRelation::Trade: return TEXT("Handel");
		case EOWGRelation::Alliance: return TEXT("Bündnis");
		case EOWGRelation::War: return TEXT("Krieg");
		default: return TEXT("Neutral");
		}
	}

	TSharedRef<SVerticalBox> AddColumn(const TSharedRef<SHorizontalBox>& Columns, const FString& Title)
	{
		const TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
		Columns->AddSlot()
			.FillWidth(1.f)
			.Padding(10.f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					Content
				]
			];
		AddRow(Content, MakeText(Title, 18));
		return Content;
	}

	void AddParagraph(const TSharedRef<SVerticalBox>& Box, const FString& Text, int32 Size)
	{
		const FText Body = FText::FromString(Text);
		AddRow(Box, MakeWrappedText([Body] { return Body; }, Size, 480.f), 2.f);
	}
}

void SOWGGameMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;

	const TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	if (Player.IsValid())
	{
		const TSharedRef<SVerticalBox> Personal = AddColumn(Columns, TEXT("Aufgaben"));
		AddQuests(Personal);
		AddProfessions(Personal);
		AddSkills(Personal);
		const TSharedRef<SVerticalBox> Community = AddColumn(Columns, TEXT("Gemeinschaft"));
		AddPlayers(Community);
		AddGroups(Community);
		AddDiplomacy(AddColumn(Columns, TEXT("Diplomatie")));
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(OWGArt::GetBrush(TEXT("Panel_Dark"), 32.f / 512.f, 32.f / 512.f))
		.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.96f))
		.Padding(FMargin(36.f, 28.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(10.f)
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::Close)[MakeText(TEXT("Zurück zum Spiel"), 16)]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(10.f)
			[
				SNew(STextBlock).Text(InArgs._Notice).Font(GetTextFont(14))
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			[
				Columns
			]
		]
	];
}

void SOWGGameMenu::AddProfessions(const TSharedRef<SVerticalBox>& Box)
{
	const FOWGProgress& Progress = Player->GetProgress();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const bool bChoose = Progress.bFreeChoice && Progress.FreeProfessions > 0;
	AddRow(Box, MakeText(bChoose ? TEXT("Beruf wählen (endgültig)") : TEXT("Berufe"), 18));
	if (!bChoose)
	{
		AddParagraph(Box, Progress.Stage < 2 ? TEXT("Den ersten Beruf lernst du ab der zweiten Stufe, und nur bei einem Meister. Zwölf von ihnen leben verstreut in der Welt.")
			: Progress.FreeProfessions > 0 ? TEXT("Ein Meister würde dich jetzt nehmen. Such die Rauchfahnen, eine Karte zu ihnen gibt es nicht. Man erzählt sich:")
			: TEXT("Mehr Berufe kannst du auf dieser Stufe nicht lernen."), 12);
	}
	Data.Skills->ForeachRow<FOWGSkillRow>(TEXT("AddProfessions"), [&](const FName& Id, const FOWGSkillRow& Row)
	{
		if (!Row.bProfession)
		{
			return;
		}
		const int32 Level = Player->GetProfessionLevel(Id);
		const FOWGMasterRow* Master = Data.Find<FOWGMasterRow>(Data.Masters, Id);
		if (Level >= 0)
		{
			const TCHAR* Rank = Level > 95 ? TEXT("Großmeister") : Level > 75 ? TEXT("Meister") : Level > 50 ? TEXT("Fachmann") : Level > 25 ? TEXT("Geselle") : TEXT("Lehrling");
			AddRow(Box, MakeText(FString::Printf(TEXT("%s  %d, %s"), *Row.DisplayName, Level, Rank), 14), 2.f);
		}
		else if (bChoose)
		{
			AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::ChooseProfession, Id)
				[MakeText(FString::Printf(TEXT("%s\n%s"), *Row.DisplayName, *Row.Info), 11)], 2.f);
		}
		else if (Master && Progress.FreeProfessions > 0)
		{
			AddRow(Box, MakeText(Row.DisplayName, 13), 2.f);
			AddParagraph(Box, Master->Rumor, 12);
		}
	});
}

void SOWGGameMenu::AddQuests(const TSharedRef<SVerticalBox>& Box)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGProgress& Progress = Player->GetProgress();
	const FOWGEpochRow* Epoch = Data.Find<FOWGEpochRow>(Data.Epochs, Progress.Epoch);
	if (Epoch && Epoch->StageExperience.IsValidIndex(Progress.Stage - 1))
	{
		AddRow(Box, MakeText(FString::Printf(TEXT("Erfahrung für den Aufstieg: %lld / %d"), Progress.Experience, Epoch->StageExperience[Progress.Stage - 1]), 13), 2.f);
	}
	auto Add = [&](bool bCommon)
	{
		Data.Quests->ForeachRow<FOWGQuestRow>(TEXT("AddQuests"), [&](const FName& Id, const FOWGQuestRow& Quest)
		{
			if (bCommon ? !Quest.Epoch.IsNone() : Quest.Epoch != Progress.Epoch || Quest.Stage != Progress.Stage)
			{
				return;
			}
			if (!Quest.Title.IsEmpty())
			{
				AddRow(Box, MakeText(Quest.Title, 15), 4.f);
				AddParagraph(Box, Quest.Text, 12);
			}
			const FOWGQuestProgress* Entry = Progress.Quests.FindByPredicate([&](const FOWGQuestProgress& Candidate) { return Candidate.Quest == Id; });
			const int32 Count = Entry ? Entry->Count : 0;
			AddRow(Box, MakeText(FString::Printf(TEXT("    %s  %s: %d / %d"), Count >= Quest.Count ? TEXT("[x]") : TEXT("[  ]"), *Quest.Description, Count, Quest.Count), 12), 2.f);
		});
	};
	Add(false);
	AddRow(Box, MakeText(TEXT("Spuren der Vorgänger"), 18));
	Add(true);
}

void SOWGGameMenu::AddSkills(const TSharedRef<SVerticalBox>& Box)
{
	AddRow(Box, MakeText(TEXT("Fertigkeiten"), 18));
	const FOWGProgress& Progress = Player->GetProgress();
	UOWGDataSubsystem::Get().Skills->ForeachRow<FOWGSkillRow>(TEXT("AddSkills"), [&](const FName& Id, const FOWGSkillRow& Row)
	{
		if (Row.bProfession)
		{
			return;
		}
		const FOWGSkill* Known = Progress.Skills.FindByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Id; });
		AddRow(Box, MakeText(FString::Printf(TEXT("%s  %d   (%s)"), *Row.DisplayName, Known ? FMath::FloorToInt32(Known->Level) : 0, *Row.Info), 12), 1.f);
	});
}

void SOWGGameMenu::AddPlayers(const TSharedRef<SVerticalBox>& Box)
{
	AddRow(Box, MakeText(TEXT("Mitspieler"), 18));
	const AGameStateBase* State = Player->GetWorld()->GetGameState();
	for (APlayerState* Entry : State->PlayerArray)
	{
		AOWGPlayerState* Other = Cast<AOWGPlayerState>(Entry);
		if (!Other || Other == Player->PlayerState || Other->CharacterName.IsEmpty())
		{
			continue;
		}
		const TWeakObjectPtr<AOWGPlayerState> Target(Other);
		AddRow(Box, MakeText(Other->CharacterName, 13), 2.f);
		AddRow(Box, SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::Give, Target)[MakeText(TEXT("Gegenstand geben"), 11)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::Trade, Target)[MakeText(TEXT("Handeln"), 11)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::Teach, Target)[MakeText(TEXT("Wissen lehren"), 11)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::Invite, Target)[MakeText(TEXT("In Gruppe einladen"), 11)]
			], 2.f);
	}
}

void SOWGGameMenu::AddGroups(const TSharedRef<SVerticalBox>& Box)
{
	const AOWGGameState* State = Player->GetWorld()->GetGameState<AOWGGameState>();
	const AOWGPlayerState* Self = Player->GetPlayerState<AOWGPlayerState>();
	const FOWGGroup* Own = State && Self ? State->FindGroup(Self->GroupId) : nullptr;
	AddRow(Box, MakeText(Own ? FString::Printf(TEXT("Gruppe: %s"), *Own->Name) : FString(TEXT("Gruppe")), 18));
	if (!Own)
	{
		AddRow(Box, SAssignNew(GroupName, SEditableTextBox).Style(&OWGArt::GetTextBoxStyle()).Font(OWGArt::GetFont(15)).HintText(FText::FromString(TEXT("Name der neuen Gruppe"))), 2.f);
		AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::CreateGroup)[MakeText(TEXT("Gruppe gründen"), 11)], 2.f);
		AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::AcceptInvite)[MakeText(TEXT("Einladung annehmen"), 11)], 2.f);
		return;
	}

	AddRow(Box, SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::LeaveGroup)[MakeText(TEXT("Gruppe verlassen"), 11)], 2.f);
}

void SOWGGameMenu::AddDiplomacy(const TSharedRef<SVerticalBox>& Box)
{
	const AOWGGameState* State = Player->GetWorld()->GetGameState<AOWGGameState>();
	const AOWGPlayerState* Self = Player->GetPlayerState<AOWGPlayerState>();
	if (!State || !Self)
	{
		return;
	}

	// Alle Gruppen, alle Einzelspieler, die gerade da sind, und alle, zu denen es schon ein Verhaeltnis gibt
	const FGuid Own = Self->GetPartyId();
	TMap<FGuid, FString> Parties;
	for (const FOWGGroup& Group : State->Groups)
	{
		Parties.Add(Group.Id, Group.Name);
	}
	for (APlayerState* Entry : State->PlayerArray)
	{
		const AOWGPlayerState* Other = Cast<AOWGPlayerState>(Entry);
		if (Other && Other->CharacterId.IsValid() && !Other->GroupId.IsValid())
		{
			Parties.Add(Other->CharacterId, Other->CharacterName);
		}
	}
	for (const FOWGRelationEntry& Entry : State->Relations)
	{
		if (Entry.Involves(Own))
		{
			Parties.Add(Entry.PartyA == Own ? Entry.PartyB : Entry.PartyA, Entry.GetOtherName(Own));
		}
	}
	Parties.Remove(Own);

	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	for (const TPair<FGuid, FString>& Party : Parties)
	{
		const FOWGRelationEntry* Entry = State->FindRelation(Own, Party.Key);
		FString Label = FString::Printf(TEXT("%s: %s"), *Party.Value, GetRelationName(Entry ? Entry->Relation : EOWGRelation::Neutral));
		if (Entry && Entry->Relation == EOWGRelation::War && Entry->WarStartsAt > Now)
		{
			Label += FString::Printf(TEXT(" (beginnt in %d min)"), int32((Entry->WarStartsAt - Now) / 60 + 1));
		}
		if (Entry && Entry->ProposedBy == Party.Key)
		{
			Label += FString::Printf(TEXT(" (schlägt vor: %s)"), GetRelationName(Entry->Proposal));
		}
		AddRow(Box, MakeText(Label, 13), 2.f);

		const TSharedRef<SHorizontalBox> Buttons = SNew(SHorizontalBox);
		for (const EOWGRelation Relation : { EOWGRelation::Neutral, EOWGRelation::Trade, EOWGRelation::Alliance, EOWGRelation::War })
		{
			Buttons->AddSlot()
				.AutoWidth()
				[
					SNew(SButton).ButtonStyle(&OWGArt::GetButtonStyle()).HAlign(HAlign_Center).VAlign(VAlign_Center).OnClicked(this, &SOWGGameMenu::Propose, Party.Key, Relation)[MakeText(GetRelationName(Relation), 11)]
				];
		}
		AddRow(Box, Buttons, 2.f);
	}
}

FReply SOWGGameMenu::ChooseProfession(FName Profession)
{
	if (Player.IsValid())
	{
		Player->ServerChooseProfession(Profession);
	}
	return Close(); // Beim naechsten Oeffnen steht er in der Liste.
}

FReply SOWGGameMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGGameMenu::Give(TWeakObjectPtr<AOWGPlayerState> Target)
{
	const APawn* Pawn = Player.IsValid() ? Player->GetPawn() : nullptr;
	const UOWGInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UOWGInventoryComponent>() : nullptr;
	if (Inventory && Target.IsValid() && Inventory->GetStacks().IsValidIndex(Player->SelectedSlot))
	{
		Player->ServerGive(Target.Get(), Inventory->GetStacks()[Player->SelectedSlot].Item);
	}
	return FReply::Handled();
}

FReply SOWGGameMenu::Trade(TWeakObjectPtr<AOWGPlayerState> Target)
{
	if (Player.IsValid() && Target.IsValid())
	{
		Player->ServerRequestTrade(Target.Get());
	}
	return FReply::Handled();
}

FReply SOWGGameMenu::Teach(TWeakObjectPtr<AOWGPlayerState> Target)
{
	if (Player.IsValid() && Target.IsValid())
	{
		Player->ServerTeach(Target.Get());
	}
	return FReply::Handled();
}

FReply SOWGGameMenu::Invite(TWeakObjectPtr<AOWGPlayerState> Target)
{
	if (Player.IsValid() && Target.IsValid())
	{
		Player->ServerInvite(Target.Get());
	}
	return FReply::Handled();
}

FReply SOWGGameMenu::CreateGroup()
{
	if (Player.IsValid())
	{
		Player->ServerCreateGroup(GroupName->GetText().ToString());
	}
	return Close();
}

FReply SOWGGameMenu::AcceptInvite()
{
	if (Player.IsValid())
	{
		Player->ServerAcceptInvite();
	}
	return Close();
}

FReply SOWGGameMenu::LeaveGroup()
{
	if (Player.IsValid())
	{
		Player->ServerLeaveGroup();
	}
	return Close();
}

FReply SOWGGameMenu::Propose(FGuid Party, EOWGRelation Relation)
{
	if (Player.IsValid())
	{
		Player->ServerProposeRelation(Party, Relation);
	}
	return Close();
}
