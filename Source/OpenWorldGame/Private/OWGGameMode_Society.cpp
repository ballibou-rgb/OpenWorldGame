#include "OWGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGLog.h"
#include "OWGPlayerController.h"
#include "OWGPlayerState.h"
#include "OWGServerConfig.h"

namespace
{
	const TCHAR* GetRelationName(EOWGRelation Relation)
	{
		switch (Relation)
		{
		case EOWGRelation::Trade: return TEXT("Handelsabkommen");
		case EOWGRelation::Alliance: return TEXT("Bündnis");
		case EOWGRelation::War: return TEXT("Krieg");
		default: return TEXT("Neutralität");
		}
	}
}

// ---------------------------------------------------------------- Aufgaben

void AOWGGameMode::AddProgress(AOWGPlayerController* Player, EOWGQuestType Type, FName Target, int32 Count)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	bool bChanged = false;
	bool bStageHasQuests = false;
	bool bStageDone = true;

	Data.Quests->ForeachRow<FOWGQuestRow>(TEXT("AddProgress"), [&](const FName& Id, const FOWGQuestRow& Quest)
	{
		if (Quest.Epoch != Record.Summary.Epoch || Quest.Stage != Record.Summary.Stage)
		{
			return;
		}
		bStageHasQuests = true;
		FOWGQuestProgress* Progress = Record.Quests.FindByPredicate([&](const FOWGQuestProgress& Entry) { return Entry.Quest == Id; });
		if (Quest.Type == Type && Quest.Target == Target && (!Progress || Progress->Count < Quest.Count))
		{
			if (!Progress)
			{
				Progress = &Record.Quests.AddDefaulted_GetRef();
				Progress->Quest = Id;
			}
			Progress->Count = FMath::Min(Progress->Count + Count, Quest.Count);
			bChanged = true;
			if (Progress->Count == Quest.Count)
			{
				Player->ClientNotify(FString::Printf(TEXT("Aufgabe erledigt: %s"), *Quest.Description));
			}
		}
		bStageDone &= Progress && Progress->Count >= Quest.Count;
	});

	if (!bChanged)
	{
		return;
	}
	if (bStageHasQuests && bStageDone)
	{
		const FOWGEpochRow* Epoch = Data.Find<FOWGEpochRow>(Data.Epochs, Record.Summary.Epoch);
		if (Record.Summary.Stage < Epoch->Stages.Num())
		{
			++Record.Summary.Stage;
			Player->ClientNotify(FString::Printf(TEXT("Aufstieg! Du bist jetzt %s."), *Epoch->Stages[Record.Summary.Stage - 1]));
		}
	}
	Player->SyncProgress();
}

// ---------------------------------------------------------------- Beziehungen

FGuid AOWGGameMode::GetGroupOf(const FGuid& CharacterId) const
{
	const FGuid* Group = Memberships.Find(CharacterId);
	return Group ? *Group : FGuid();
}

bool AOWGGameMode::AreFriends(const FGuid& First, const FGuid& Second) const
{
	const FGuid FirstGroup = GetGroupOf(First);
	const FGuid SecondGroup = GetGroupOf(Second);
	return First == Second
		|| (FirstGroup.IsValid() && SecondGroup.IsValid()
			&& (FirstGroup == SecondGroup || GetWorldState()->GetRelation(FirstGroup, SecondGroup) == EOWGRelation::Alliance));
}

bool AOWGGameMode::CanHarm(const FGuid& Attacker, const FGuid& Victim) const
{
	if (AreFriends(Attacker, Victim))
	{
		return false;
	}
	switch (GetDefault<UOWGServerConfig>()->PvpMode)
	{
	case EOWGPvpMode::Always:
		return true;
	case EOWGPvpMode::War:
		return GetWorldState()->GetRelation(GetGroupOf(Attacker), GetGroupOf(Victim)) == EOWGRelation::War;
	default:
		return false;
	}
}

// ---------------------------------------------------------------- Handel und Wissen

AOWGPlayerController* AOWGGameMode::FindNearbyPlayer(const AOWGCharacter* Character, const AOWGPlayerState* Target) const
{
	constexpr double Range = 600.0;
	AOWGPlayerController* Other = Target ? Cast<AOWGPlayerController>(Target->GetOwner()) : nullptr;
	const AOWGCharacter* OtherCharacter = Other ? Other->GetPawn<AOWGCharacter>() : nullptr;
	const bool bNear = OtherCharacter && OtherCharacter != Character && Other->ActiveCharacter.IsSet()
		&& FVector::Dist(OtherCharacter->GetActorLocation(), Character->GetActorLocation()) < Range;
	return bNear ? Other : nullptr;
}

void AOWGGameMode::GiveItem(AOWGPlayerController* Player, AOWGPlayerState* Target, FName Item)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	if (!Character)
	{
		return;
	}
	AOWGPlayerController* Receiver = FindNearbyPlayer(Character, Target);
	if (!Receiver)
	{
		Player->ClientNotify(TEXT("Dafür müsst ihr nah beieinander stehen."));
		return;
	}

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
	const int32 Count = Row ? FMath::Min(Character->GetInventory()->CountItem(Item), Row->MaxStack) : 0;
	if (Count <= 0 || !UOWGInventoryComponent::Move(Character->GetInventory()->GetMutableStacks(),
		Receiver->GetPawn<AOWGCharacter>()->GetInventory()->GetMutableStacks(), Item, Count))
	{
		Player->ClientNotify(TEXT("Die Übergabe hat nicht geklappt."));
		return;
	}
	Player->ClientNotify(FString::Printf(TEXT("%d x %s übergeben."), Count, *Row->DisplayName));
	Receiver->ClientNotify(FString::Printf(TEXT("%s gibt dir %d x %s."), *Player->ActiveCharacter->Summary.Name, Count, *Row->DisplayName));

	// Beide gemeinsam speichern, sonst koennte ein Absturz die Ware verdoppeln.
	UpdateRecord(Receiver);
	SaveWith(Player, [&] { return Database.SaveCharacter(Receiver->ActiveCharacter.GetValue()); });
}

void AOWGGameMode::Teach(AOWGPlayerController* Player, AOWGPlayerState* Target)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	if (!Character)
	{
		return;
	}
	AOWGPlayerController* Student = FindNearbyPlayer(Character, Target);
	if (!Student)
	{
		Player->ClientNotify(TEXT("Dafür müsst ihr nah beieinander stehen."));
		return;
	}

	const FGuid& TeacherId = Player->ActiveCharacter->Summary.Id;
	const FGuid& StudentId = Student->ActiveCharacter->Summary.Id;
	const EOWGRelation Relation = GetWorldState()->GetRelation(GetGroupOf(TeacherId), GetGroupOf(StudentId));
	if (!AreFriends(TeacherId, StudentId) && Relation != EOWGRelation::Trade)
	{
		Player->ClientNotify(TEXT("Wissen teilst du nur mit deiner Gruppe, Verbündeten oder Handelspartnern."));
		return;
	}

	// Lehren kann man nur, was die eigene Epoche selbst beherrscht.
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	for (const FName Id : Data.Recipes->GetRowNames())
	{
		const FOWGRecipeRow* Recipe = Data.Find<FOWGRecipeRow>(Data.Recipes, Id);
		if (!Recipe->Epoch.IsNone() && Player->CanUse(Recipe->Epoch, Recipe->Stage) && !Student->KnowsRecipe(Id, *Recipe))
		{
			const FString& Name = Data.Find<FOWGItemRow>(Data.Items, Recipe->Output)->DisplayName;
			Student->ActiveCharacter->LearnedRecipes.Add(Id);
			Student->SyncProgress();
			SavePlayer(Student);
			Player->ClientNotify(FString::Printf(TEXT("Du lehrst: %s"), *Name));
			Student->ClientNotify(FString::Printf(TEXT("%s lehrt dich: %s"), *Player->ActiveCharacter->Summary.Name, *Name));
			return;
		}
	}
	Player->ClientNotify(TEXT("Du kannst diesem Spieler gerade nichts Neues beibringen."));
}

// ---------------------------------------------------------------- Gruppen und Diplomatie

void AOWGGameMode::NotifyGroup(const FGuid& Group, const FString& Message)
{
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet() && It->ActiveCharacter->Group == Group)
		{
			It->ClientNotify(Message);
		}
	}
}

void AOWGGameMode::SetGroup(AOWGPlayerController* Player, const FGuid& Group)
{
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	Record.Group = Group;
	Player->PendingInvite = FGuid();
	Player->GetPlayerState<AOWGPlayerState>()->GroupId = Group;
	if (Group.IsValid())
	{
		Memberships.Add(Record.Summary.Id, Group);
	}
	else
	{
		Memberships.Remove(Record.Summary.Id);
	}
}

void AOWGGameMode::CreateGroup(AOWGPlayerController* Player, const FString& Name)
{
	if (!GetActingCharacter(Player))
	{
		return;
	}
	AOWGGameState* State = GetWorldState();
	const FString CleanName = Name.TrimStartAndEnd();
	const bool bTaken = State->Groups.ContainsByPredicate(
		[&](const FOWGGroup& Group) { return Group.Name.Equals(CleanName, ESearchCase::IgnoreCase); });
	if (Player->ActiveCharacter->Group.IsValid() || CleanName.Len() < 3 || CleanName.Len() > 24 || bTaken)
	{
		Player->ClientNotify(TEXT("Nicht möglich: Du bist schon in einer Gruppe, oder der Name ist vergeben oder nicht 3 bis 24 Zeichen lang."));
		return;
	}

	FOWGGroup Group;
	Group.Id = FGuid::NewGuid();
	Group.Name = CleanName;
	State->Groups.Add(Group);
	SetGroup(Player, Group.Id);
	Player->ClientNotify(FString::Printf(TEXT("Gruppe gegründet: %s"), *CleanName));
	SaveWith(Player, [&] { return Database.SaveGroup(Group); });
}

void AOWGGameMode::Invite(AOWGPlayerController* Player, AOWGPlayerState* Target)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	if (!Character || !Player->ActiveCharacter->Group.IsValid())
	{
		return;
	}
	AOWGPlayerController* Guest = FindNearbyPlayer(Character, Target);
	if (!Guest || Guest->ActiveCharacter->Group.IsValid())
	{
		Player->ClientNotify(TEXT("Der Spieler ist zu weit weg oder schon in einer Gruppe."));
		return;
	}
	Guest->PendingInvite = Player->ActiveCharacter->Group;
	Guest->ClientNotify(FString::Printf(TEXT("%s lädt dich in die Gruppe %s ein. Annehmen im Menü (Tab)."),
		*Player->ActiveCharacter->Summary.Name, *GetWorldState()->FindGroup(Guest->PendingInvite)->Name));
	Player->ClientNotify(TEXT("Einladung verschickt."));
}

void AOWGGameMode::AcceptInvite(AOWGPlayerController* Player)
{
	// Die Gruppe kann sich seit der Einladung aufgeloest haben.
	if (!GetActingCharacter(Player) || Player->ActiveCharacter->Group.IsValid() || !GetWorldState()->FindGroup(Player->PendingInvite))
	{
		return;
	}
	const FGuid Group = Player->PendingInvite;
	SetGroup(Player, Group);
	NotifyGroup(Group, FString::Printf(TEXT("%s gehört jetzt zur Gruppe."), *Player->ActiveCharacter->Summary.Name));
	SavePlayer(Player);
}

void AOWGGameMode::LeaveGroup(AOWGPlayerController* Player)
{
	if (!GetActingCharacter(Player) || !Player->ActiveCharacter->Group.IsValid())
	{
		return;
	}
	const FGuid Group = Player->ActiveCharacter->Group;
	SetGroup(Player, FGuid());
	Player->ClientNotify(TEXT("Du hast die Gruppe verlassen."));
	NotifyGroup(Group, FString::Printf(TEXT("%s hat die Gruppe verlassen."), *Player->ActiveCharacter->Summary.Name));

	bool bEmpty = true;
	for (const TPair<FGuid, FGuid>& Membership : Memberships)
	{
		bEmpty &= Membership.Value != Group;
	}
	if (bEmpty)
	{
		AOWGGameState* State = GetWorldState();
		State->Groups.RemoveAll([&](const FOWGGroup& Entry) { return Entry.Id == Group; });
		State->Relations.RemoveAll([&](const FOWGRelationEntry& Entry) { return Entry.GroupA == Group || Entry.GroupB == Group; });
	}
	SaveWith(Player, [&] { return !bEmpty || Database.DeleteGroup(Group); });
}

void AOWGGameMode::ProposeRelation(AOWGPlayerController* Player, const FGuid& OtherGroup, EOWGRelation Relation)
{
	AOWGGameState* State = GetWorldState();
	if (!GetActingCharacter(Player) || uint8(Relation) > uint8(EOWGRelation::War))
	{
		return;
	}
	const FGuid OwnGroup = Player->ActiveCharacter->Group;
	const FOWGGroup* Own = State->FindGroup(OwnGroup);
	const FOWGGroup* Other = State->FindGroup(OtherGroup);
	if (!Own || !Other || OwnGroup == OtherGroup || State->GetRelation(OwnGroup, OtherGroup) == Relation)
	{
		return;
	}

	FOWGRelationEntry* Entry = State->Relations.FindByPredicate(
		[&](const FOWGRelationEntry& Candidate) { return Candidate.Connects(OwnGroup, OtherGroup); });
	if (!Entry)
	{
		Entry = &State->Relations.AddDefaulted_GetRef();
		Entry->GroupA = OwnGroup;
		Entry->GroupB = OtherGroup;
	}

	const bool bAccepted = Entry->ProposedBy == OtherGroup && Entry->Proposal == Relation;
	if (Relation == EOWGRelation::War || bAccepted)
	{
		Entry->Relation = Relation;
		Entry->ProposedBy = FGuid();
		const FString Message = FString::Printf(TEXT("%s und %s: ab jetzt %s"), *Own->Name, *Other->Name, GetRelationName(Relation));
		NotifyGroup(OwnGroup, Message);
		NotifyGroup(OtherGroup, Message);
	}
	else
	{
		Entry->ProposedBy = OwnGroup;
		Entry->Proposal = Relation;
		NotifyGroup(OwnGroup, FString::Printf(TEXT("%s vorgeschlagen an %s"), GetRelationName(Relation), *Other->Name));
		NotifyGroup(OtherGroup, FString::Printf(TEXT("%s schlägt vor: %s"), *Own->Name, GetRelationName(Relation)));
	}
	if (!Database.SaveRelation(*Entry))
	{
		UE_LOG(LogOWG, Error, TEXT("Verhältnis zwischen %s und %s konnte nicht gespeichert werden"), *Own->Name, *Other->Name);
	}
}
