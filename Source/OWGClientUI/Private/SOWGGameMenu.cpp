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
	FString DescribeCost(const TMap<FName, int32>& Cost)
	{
		FString Text;
		for (const TPair<FName, int32>& Pair : Cost)
		{
			Text += FString::Printf(TEXT("%s%d %s"), Text.IsEmpty() ? TEXT("") : TEXT(", "), Pair.Value, *GetItemName(Pair.Key));
		}
		return Text.IsEmpty() ? FString(TEXT("kostenlos")) : Text;
	}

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
}

void SOWGGameMenu::Construct(const FArguments& InArgs)
{
	Player = InArgs._Player;
	OnClose = InArgs._OnClose;

	const TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	if (Player.IsValid())
	{
		AddRecipes(AddColumn(Columns, TEXT("Handwerk")));
		AddBuildables(AddColumn(Columns, TEXT("Bauen")));
		const TSharedRef<SVerticalBox> Society = AddColumn(Columns, TEXT("Ausrüstung"));
		AddEquipment(Society);
		AddRow(Society, MakeText(TEXT("Aufgaben"), 18));
		AddQuests(Society);
		AddPlayers(Society);
		AddGroups(Society);
		AddDiplomacy(Society);
	}

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.03f, 0.85f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(10.f)
			[
				SNew(SButton).OnClicked(this, &SOWGGameMenu::Close)[MakeText(TEXT("Zurück zum Spiel"), 16)]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(10.f)
			[
				SNew(STextBlock).Text(InArgs._Notice).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.f)
			[
				Columns
			]
		]
	];
}

void SOWGGameMenu::AddRecipes(const TSharedRef<SVerticalBox>& Box)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	for (const FName Id : Data.Recipes->GetRowNames())
	{
		const FOWGRecipeRow* Row = Data.Find<FOWGRecipeRow>(Data.Recipes, Id);
		if (Player->KnowsRecipe(Id, *Row))
		{
			const FOWGBuildableRow* Station = Data.Find<FOWGBuildableRow>(Data.Buildables, Row->Station);
			const FString Label = FString::Printf(TEXT("%d x %s (%s)%s%s"), Row->Count, *GetItemName(Row->Output),
				*DescribeCost(Row->Ingredients), Station ? TEXT(" bei: ") : TEXT(""), Station ? *Station->DisplayName : TEXT(""));
			AddRow(Box, SNew(SButton).OnClicked(this, &SOWGGameMenu::Craft, Id)[MakeText(Label, 11)], 2.f);
		}
	}
}

void SOWGGameMenu::AddBuildables(const TSharedRef<SVerticalBox>& Box)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	for (const FName Id : Data.Buildables->GetRowNames())
	{
		const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, Id);
		if (Player->CanUse(Row->Epoch, Row->Stage))
		{
			const FString Label = FString::Printf(TEXT("%s (%s)"), *Row->DisplayName, *DescribeCost(Row->Cost));
			AddRow(Box, SNew(SButton).OnClicked(this, &SOWGGameMenu::Build, Id)[MakeText(Label, 11)], 2.f);
		}
	}
}

void SOWGGameMenu::AddEquipment(const TSharedRef<SVerticalBox>& Box)
{
	const TCHAR* const SlotNames[] = { TEXT(""), TEXT("Kopf"), TEXT("Körper"), TEXT("Beine"), TEXT("Füße"), TEXT("Umhang"), TEXT("Haupthand"), TEXT("Nebenhand") };
	static_assert(UE_ARRAY_COUNT(SlotNames) == int32(EOWGEquipSlot::Count), "Fuer jeden Platz ein Name");

	const APawn* Pawn = Player->GetPawn();
	const UOWGInventoryComponent* Inventory = Pawn ? Pawn->FindComponentByClass<UOWGInventoryComponent>() : nullptr;
	if (!Inventory)
	{
		return;
	}
	for (int32 Index = 1; Index < Inventory->GetEquipment().Num(); ++Index)
	{
		const FOWGItemStack& Worn = Inventory->GetEquipment()[Index];
		if (Worn.Count > 0)
		{
			const FString Label = FString::Printf(TEXT("%s: %s (ablegen)"), SlotNames[Index], *GetItemName(Worn.Item));
			AddRow(Box, SNew(SButton).OnClicked(this, &SOWGGameMenu::Unequip, EOWGEquipSlot(Index))[MakeText(Label, 11)], 2.f);
		}
		else
		{
			AddRow(Box, MakeText(FString::Printf(TEXT("%s: leer"), SlotNames[Index]), 11), 2.f);
		}
	}
	const int32 Armor = Inventory->SumEquipped([](const FOWGItemRow& Row) { return Row.Armor; });
	const int32 Warmth = Inventory->SumEquipped([](const FOWGItemRow& Row) { return Row.Warmth; });
	AddRow(Box, MakeText(FString::Printf(TEXT("Rüstung %d %%, Wärme %d Grad, Schaden %d"), Armor, Warmth, Inventory->GetAttackDamage()), 11), 2.f);
}

void SOWGGameMenu::AddQuests(const TSharedRef<SVerticalBox>& Box)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGProgress& Progress = Player->GetProgress();
	Data.Quests->ForeachRow<FOWGQuestRow>(TEXT("AddQuests"), [&](const FName& Id, const FOWGQuestRow& Quest)
	{
		if (Quest.Epoch == Progress.Epoch && Quest.Stage == Progress.Stage)
		{
			const FOWGQuestProgress* Entry = Progress.Quests.FindByPredicate(
				[&](const FOWGQuestProgress& Candidate) { return Candidate.Quest == Id; });
			AddRow(Box, MakeText(FString::Printf(TEXT("%s: %d / %d"), *Quest.Description, Entry ? Entry->Count : 0, Quest.Count), 11), 2.f);
		}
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
				SNew(SButton).OnClicked(this, &SOWGGameMenu::Give, Target)[MakeText(TEXT("Gegenstand geben"), 11)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).OnClicked(this, &SOWGGameMenu::Teach, Target)[MakeText(TEXT("Wissen lehren"), 11)]
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton).OnClicked(this, &SOWGGameMenu::Invite, Target)[MakeText(TEXT("In Gruppe einladen"), 11)]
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
		AddRow(Box, SAssignNew(GroupName, SEditableTextBox).HintText(FText::FromString(TEXT("Name der neuen Gruppe"))), 2.f);
		AddRow(Box, SNew(SButton).OnClicked(this, &SOWGGameMenu::CreateGroup)[MakeText(TEXT("Gruppe gründen"), 11)], 2.f);
		AddRow(Box, SNew(SButton).OnClicked(this, &SOWGGameMenu::AcceptInvite)[MakeText(TEXT("Einladung annehmen"), 11)], 2.f);
		return;
	}

	AddRow(Box, SNew(SButton).OnClicked(this, &SOWGGameMenu::LeaveGroup)[MakeText(TEXT("Gruppe verlassen"), 11)], 2.f);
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

	AddRow(Box, MakeText(TEXT("Diplomatie"), 18));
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
					SNew(SButton).OnClicked(this, &SOWGGameMenu::Propose, Party.Key, Relation)[MakeText(GetRelationName(Relation), 11)]
				];
		}
		AddRow(Box, Buttons, 2.f);
	}
}

FReply SOWGGameMenu::Close()
{
	OnClose.ExecuteIfBound();
	return FReply::Handled();
}

FReply SOWGGameMenu::Craft(FName Recipe)
{
	if (Player.IsValid())
	{
		Player->ServerCraft(Recipe);
	}
	return FReply::Handled();
}

FReply SOWGGameMenu::Unequip(EOWGEquipSlot Slot)
{
	if (Player.IsValid())
	{
		Player->ServerUnequip(Slot);
	}
	return Close();
}

FReply SOWGGameMenu::Build(FName Buildable)
{
	if (Player.IsValid())
	{
		Player->PendingBuildable = Buildable;
	}
	return Close();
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
