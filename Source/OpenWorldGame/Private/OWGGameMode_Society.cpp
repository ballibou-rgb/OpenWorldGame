#include "OWGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/DateTime.h"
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

void AOWGGameMode::DiscoverItems(AOWGPlayerController* Player, const AOWGCharacter* Character)
{
	constexpr int32 MaxNamed = 4;

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	TArray<FName>& Known = Player->ActiveCharacter->KnownItems;
	TArray<FName> New;
	auto Discover = [&](FName Item)
	{
		if (!Item.IsNone() && !Known.Contains(Item))
		{
			Known.Add(Item);
			New.Add(Item);
		}
	};
	for (const FOWGItemStack& Stack : Character->GetInventory()->GetStacks())
	{
		if (const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Stack.Item))
		{
			Discover(Stack.Item);
			Discover(Row->Group);
		}
	}
	if (New.IsEmpty())
	{
		return;
	}
	SyncPlayer(Player);
	if (New.Contains(FName(TEXT("Ether"))))
	{
		AddProgress(Player, EOWGQuestType::Discover, TEXT("Ether"), 1);
	}

	// Neu ist, was jetzt vollstaendig bekannt ist und mindestens eins der neuen Materialien braucht.
	TArray<FString> Unlocked;
	auto Consider = [&](const FString& Name, const TMap<FName, int32>& Materials)
	{
		bool bUsesNew = false;
		for (const TPair<FName, int32>& Material : Materials)
		{
			bUsesNew |= New.Contains(Material.Key);
		}
		if (bUsesNew && Player->HasSeenAll(Materials) && !Unlocked.Contains(Name))
		{
			Unlocked.Add(Name);
		}
	};
	Data.Recipes->ForeachRow<FOWGRecipeRow>(TEXT("DiscoverItems"), [&](const FName& Id, const FOWGRecipeRow& Row)
	{
		if (Player->KnowsRecipe(Id, Row))
		{
			Consider(Data.Find<FOWGItemRow>(Data.Items, Row.Output)->DisplayName, Row.Ingredients);
		}
	});
	Data.Buildables->ForeachRow<FOWGBuildableRow>(TEXT("DiscoverItems"), [&](const FName&, const FOWGBuildableRow& Row)
	{
		if (Player->CanUse(Row.Epoch, Row.Stage))
		{
			Consider(Row.DisplayName, Row.Cost);
		}
	});
	if (Unlocked.IsEmpty())
	{
		return;
	}
	FString Text = TEXT("Neu: ");
	for (int32 Index = 0; Index < FMath::Min(Unlocked.Num(), MaxNamed); ++Index)
	{
		Text += (Index > 0 ? TEXT(", ") : TEXT("")) + Unlocked[Index];
	}
	if (Unlocked.Num() > MaxNamed)
	{
		Text += FString::Printf(TEXT(" und %d weitere"), Unlocked.Num() - MaxNamed);
	}
	Player->ClientNotify(Text);
}

bool AOWGGameMode::IsForeignGoods(FName Item, FName Epoch) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
	if (!Row || !Row->Biomes.IsEmpty())
	{
		return false; // waechst oder liegt in der Natur
	}
	bool bForeign = false;
	bool bOwn = false;
	Data.Recipes->ForeachRow<FOWGRecipeRow>(TEXT("IsForeignGoods"), [&](const FName&, const FOWGRecipeRow& Recipe)
	{
		if (Recipe.Output == Item)
		{
			(Recipe.Epoch.IsNone() || Recipe.Epoch == Epoch ? bOwn : bForeign) = true;
		}
	});
	return bForeign && !bOwn;
}

void AOWGGameMode::CountForeignGoods(AOWGPlayerController* Player, const TMap<FName, int32>& Used)
{
	int32 Count = 0;
	for (const TPair<FName, int32>& Pair : Used)
	{
		Count += IsForeignGoods(Pair.Key, Player->ActiveCharacter->Summary.Epoch) ? Pair.Value : 0;
	}
	if (Count > 0)
	{
		AddProgress(Player, EOWGQuestType::Exchange, FName(), Count);
	}
}

void AOWGGameMode::AddProgress(AOWGPlayerController* Player, EOWGQuestType Type, FName Target, int32 Count)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	Data.Quests->ForeachRow<FOWGQuestRow>(TEXT("AddProgress"), [&](const FName& Id, const FOWGQuestRow& Quest)
	{
		// Aufgaben ohne Epoche gelten fuer alle und jederzeit.
		if ((!Quest.Epoch.IsNone() && (Quest.Epoch != Record.Summary.Epoch || Quest.Stage != Record.Summary.Stage)) || Quest.Type != Type || Quest.Target != Target)
		{
			return;
		}
		FOWGQuestProgress* Progress = Record.Quests.FindByPredicate([&](const FOWGQuestProgress& Entry) { return Entry.Quest == Id; });
		if (!Progress)
		{
			Progress = &Record.Quests.AddDefaulted_GetRef();
			Progress->Quest = Id;
		}
		if (Progress->Count < Quest.Count)
		{
			Progress->Count = FMath::Min(Progress->Count + Count, Quest.Count);
			if (Progress->Count == Quest.Count)
			{
				Player->ClientNotify(FString::Printf(TEXT("Aufgabe erledigt: %s"), *Quest.Description));
			}
		}
	});
	float Each = 0.f;
	switch (Type)
	{
	case EOWGQuestType::Gather: Each = OWGSettings::Get(TEXT("XpGather")); break;
	case EOWGQuestType::Craft: Each = OWGSettings::Get(TEXT("XpCraft")); break;
	case EOWGQuestType::Build: Each = OWGSettings::Get(TEXT("XpBuild")); break;
	case EOWGQuestType::Harvest: Each = OWGSettings::Get(TEXT("XpHarvest")); break;
	case EOWGQuestType::Tame: Each = OWGSettings::Get(TEXT("XpTame")); break;
	case EOWGQuestType::Hunt: Each = OWGSettings::Get(TEXT("XpHunt")); break;
	case EOWGQuestType::Learn:
	case EOWGQuestType::Discover: Each = OWGSettings::Get(TEXT("XpDiscover")); break;
	default: Each = OWGSettings::Get(TEXT("XpExchange")); break;
	}
	// Grosse Mengen auf einmal zaehlen nicht endlos, sonst waere Pfeile schnitzen der schnellste Weg nach oben.
	constexpr int32 MaxCounted = 10;
	AddExperience(Player, Target == TEXT("Boss") ? 0 : FMath::RoundToInt32(FMath::Min(Count, MaxCounted) * Each));
	TryAdvance(Player);
}

// ---------------------------------------------------------------- Beziehungen

FGuid AOWGGameMode::GetPartyOf(const FGuid& CharacterId) const
{
	const FGuid* Group = Memberships.Find(CharacterId);
	return Group ? *Group : CharacterId;
}

FString AOWGGameMode::GetPartyName(const FGuid& Party) const
{
	const AOWGGameState* State = GetWorldState();
	if (const FOWGGroup* Group = State->FindGroup(Party))
	{
		return Group->Name;
	}
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet() && It->ActiveCharacter->Summary.Id == Party)
		{
			return It->ActiveCharacter->Summary.Name;
		}
	}
	for (const FOWGRelationEntry& Entry : State->Relations)
	{
		if (Entry.Involves(Party))
		{
			return Entry.PartyA == Party ? Entry.NameA : Entry.NameB;
		}
	}
	return FString();
}

bool AOWGGameMode::AreFriends(const FGuid& First, const FGuid& Second) const
{
	const FGuid FirstParty = GetPartyOf(First);
	const FGuid SecondParty = GetPartyOf(Second);
	return FirstParty == SecondParty || GetWorldState()->GetRelation(FirstParty, SecondParty) == EOWGRelation::Alliance;
}

bool AOWGGameMode::CanHarm(const FGuid& Attacker, const FGuid& Victim) const
{
	if (!Victim.IsValid() || AreFriends(Attacker, Victim))
	{
		return false;
	}
	switch (GetDefault<UOWGServerConfig>()->PvpMode)
	{
	case EOWGPvpMode::Always:
		return true;
	case EOWGPvpMode::War:
		return GetWorldState()->IsAtWar(GetPartyOf(Attacker), GetPartyOf(Victim));
	default:
		return false;
	}
}

bool AOWGGameMode::HasWar(const FGuid& Party) const
{
	return GetWorldState()->Relations.ContainsByPredicate(
		[&](const FOWGRelationEntry& Entry) { return Entry.Involves(Party) && Entry.Relation == EOWGRelation::War; });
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
	const EOWGRelation Relation = GetWorldState()->GetRelation(GetPartyOf(TeacherId), GetPartyOf(StudentId));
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
			AddProgress(Student, EOWGQuestType::Exchange, FName(), FMath::RoundToInt32(OWGSettings::Get(TEXT("ExchangePerRecipe"))));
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

void AOWGGameMode::NotifyParty(const FGuid& Party, const FString& Message, bool bRemember)
{
	TSet<FGuid> Online;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet() && GetPartyOf(It->ActiveCharacter->Summary.Id) == Party)
		{
			It->ClientNotify(Message);
			Online.Add(It->ActiveCharacter->Summary.Id);
		}
	}
	if (!bRemember)
	{
		return;
	}

	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	Database.Transaction([&]
	{
		if (!GetWorldState()->FindGroup(Party))
		{
			return Online.Contains(Party) || Database.AddEvent(Party, Now, Message);
		}
		for (const TPair<FGuid, FGuid>& Membership : Memberships)
		{
			if (Membership.Value == Party && !Online.Contains(Membership.Key) && !Database.AddEvent(Membership.Key, Now, Message))
			{
				return false;
			}
		}
		return true;
	});
}

void AOWGGameMode::ShowEvents(AOWGPlayerController* Player)
{
	constexpr int32 MaxShown = 30;
	TArray<TPair<int64, FString>> Events;
	if (!Database.TakeEvents(Player->ActiveCharacter->Summary.Id, Events) || Events.IsEmpty())
	{
		return;
	}
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	TArray<FString> Lines;
	for (int32 Index = FMath::Max(0, Events.Num() - MaxShown); Index < Events.Num(); ++Index)
	{
		const int32 Minutes = int32((Now - Events[Index].Key) / 60);
		const FString Age = Minutes < 60 ? FString::Printf(TEXT("vor %d min"), Minutes) : FString::Printf(TEXT("vor %d h"), Minutes / 60);
		Lines.Add(FString::Printf(TEXT("%s: %s"), *Age, *Events[Index].Value));
	}
	Player->ClientShowEvents(Lines);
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

	// Abkommen und Kriege des Gruenders gelten jetzt fuer die Gruppe.
	const FGuid Founder = Player->ActiveCharacter->Summary.Id;
	SaveWith(Player, [&]
	{
		bool bSaved = Database.SaveGroup(Group);
		for (FOWGRelationEntry& Entry : State->Relations)
		{
			if (bSaved && Entry.Involves(Founder))
			{
				bSaved = Database.DeleteRelation(Entry.PartyA, Entry.PartyB);
				(Entry.PartyA == Founder ? Entry.NameA : Entry.NameB) = Group.Name;
				(Entry.PartyA == Founder ? Entry.PartyA : Entry.PartyB) = Group.Id;
				Entry.ProposedBy = FGuid();
				bSaved = bSaved && Database.SaveRelation(Entry);
			}
		}
		return bSaved;
	});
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
	Guest->ClientNotify(FString::Printf(TEXT("%s lädt dich in die Gruppe %s ein. Annehmen im Menü (J)."),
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
	const FGuid Self = Player->ActiveCharacter->Summary.Id;
	if (HasWar(Self))
	{
		// Sonst koennte man vor einem Krieg einfach in eine Gruppe fluechten.
		Player->ClientNotify(TEXT("Beende erst deinen Krieg, bevor du einer Gruppe beitrittst."));
		return;
	}
	const FGuid Group = Player->PendingInvite;
	SetGroup(Player, Group);
	NotifyParty(Group, FString::Printf(TEXT("%s gehört jetzt zur Gruppe."), *Player->ActiveCharacter->Summary.Name));
	GetWorldState()->Relations.RemoveAll([&](const FOWGRelationEntry& Entry) { return Entry.Involves(Self); });
	SaveWith(Player, [&] { return Database.DeleteGroup(Self); }); // loescht die Verhaeltnisse dieser Partei
}

void AOWGGameMode::LeaveGroup(AOWGPlayerController* Player)
{
	if (!GetActingCharacter(Player) || !Player->ActiveCharacter->Group.IsValid())
	{
		return;
	}
	AOWGGameState* State = GetWorldState();
	const FGuid Group = Player->ActiveCharacter->Group;
	const FGuid Self = Player->ActiveCharacter->Summary.Id;
	const FString& Name = Player->ActiveCharacter->Summary.Name;
	SetGroup(Player, FGuid());
	Player->ClientNotify(TEXT("Du hast die Gruppe verlassen."));
	NotifyParty(Group, FString::Printf(TEXT("%s hat die Gruppe verlassen."), *Name));

	// Kriege nimmt man mit, sonst waere Austreten eine Flucht. Abkommen bleiben bei der Gruppe.
	TArray<FOWGRelationEntry> OwnWars;
	for (const FOWGRelationEntry& Entry : State->Relations)
	{
		if (Entry.Involves(Group) && Entry.Relation == EOWGRelation::War)
		{
			FOWGRelationEntry& Own = OwnWars.Add_GetRef(Entry);
			(Own.PartyA == Group ? Own.NameA : Own.NameB) = Name;
			(Own.PartyA == Group ? Own.PartyA : Own.PartyB) = Self;
			Own.ProposedBy = FGuid();
		}
	}
	State->Relations.Append(OwnWars);

	bool bEmpty = true;
	for (const TPair<FGuid, FGuid>& Membership : Memberships)
	{
		bEmpty &= Membership.Value != Group;
	}
	if (bEmpty)
	{
		State->Groups.RemoveAll([&](const FOWGGroup& Entry) { return Entry.Id == Group; });
		State->Relations.RemoveAll([&](const FOWGRelationEntry& Entry) { return Entry.Involves(Group); });
	}
	SaveWith(Player, [&]
	{
		bool bSaved = !bEmpty || Database.DeleteGroup(Group);
		for (const FOWGRelationEntry& Entry : OwnWars)
		{
			bSaved = bSaved && Database.SaveRelation(Entry);
		}
		return bSaved;
	});
}

void AOWGGameMode::ProposeRelation(AOWGPlayerController* Player, const FGuid& OtherParty, EOWGRelation Relation)
{
	AOWGGameState* State = GetWorldState();
	if (!GetActingCharacter(Player) || uint8(Relation) > uint8(EOWGRelation::War))
	{
		return;
	}
	const UOWGServerConfig* ServerConfig = GetDefault<UOWGServerConfig>();
	if (Relation == EOWGRelation::War && ServerConfig->PvpMode != EOWGPvpMode::War)
	{
		Player->ClientNotify(ServerConfig->PvpMode == EOWGPvpMode::Off
			? TEXT("Dieser Server ist friedlich, hier gibt es keinen Krieg.")
			: TEXT("Auf diesem Server gilt kein Gesetz, ein Krieg muss nicht erklärt werden."));
		return;
	}

	const FGuid OwnParty = GetPartyOf(Player->ActiveCharacter->Summary.Id);
	const FString OwnName = GetPartyName(OwnParty);
	const FString OtherName = GetPartyName(OtherParty);
	// Ein Mitglied einer Gruppe ist keine eigene Partei, sonst liesse sich die Gruppe umgehen.
	if (OtherName.IsEmpty() || Memberships.Contains(OtherParty) || OwnParty == OtherParty
		|| State->GetRelation(OwnParty, OtherParty) == Relation)
	{
		return;
	}

	FOWGRelationEntry* Entry = State->Relations.FindByPredicate(
		[&](const FOWGRelationEntry& Candidate) { return Candidate.Connects(OwnParty, OtherParty); });
	if (!Entry)
	{
		Entry = &State->Relations.AddDefaulted_GetRef();
		Entry->PartyA = OwnParty;
		Entry->PartyB = OtherParty;
	}
	Entry->NameA = Entry->PartyA == OwnParty ? OwnName : OtherName;
	Entry->NameB = Entry->PartyA == OwnParty ? OtherName : OwnName;

	if (Relation == EOWGRelation::War)
	{
		const int32 Delay = ServerConfig->WarDelayMinutes;
		Entry->Relation = Relation;
		Entry->ProposedBy = FGuid();
		Entry->WarStartsAt = FDateTime::UtcNow().ToUnixTimestamp() + int64(Delay) * 60;
		const FString When = Delay > 0 ? FString::Printf(TEXT("Angriffe sind in %d Minuten möglich."), Delay) : FString(TEXT("Angriffe sind ab sofort möglich."));
		NotifyParty(OwnParty, FString::Printf(TEXT("Krieg gegen %s erklärt. %s"), *OtherName, *When), /*bRemember*/ true);
		NotifyParty(OtherParty, FString::Printf(TEXT("%s erklärt euch den Krieg! %s"), *OwnName, *When), /*bRemember*/ true);
	}
	else if (Entry->ProposedBy == OtherParty && Entry->Proposal == Relation)
	{
		Entry->Relation = Relation;
		Entry->ProposedBy = FGuid();
		const FString Message = FString::Printf(TEXT("%s und %s: ab jetzt %s"), *OwnName, *OtherName, GetRelationName(Relation));
		NotifyParty(OwnParty, Message, /*bRemember*/ true);
		NotifyParty(OtherParty, Message, /*bRemember*/ true);
	}
	else
	{
		Entry->ProposedBy = OwnParty;
		Entry->Proposal = Relation;
		NotifyParty(OwnParty, FString::Printf(TEXT("%s vorgeschlagen an %s"), GetRelationName(Relation), *OtherName));
		NotifyParty(OtherParty, FString::Printf(TEXT("%s schlägt vor: %s"), *OwnName, GetRelationName(Relation)), /*bRemember*/ true);
	}
	if (!Database.SaveRelation(*Entry))
	{
		UE_LOG(LogOWG, Error, TEXT("Verhältnis zwischen %s und %s konnte nicht gespeichert werden"), *OwnName, *OtherName);
	}
}

void AOWGGameMode::TickWars()
{
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	for (const FOWGRelationEntry& Entry : GetWorldState()->Relations)
	{
		if (Entry.Relation == EOWGRelation::War && Entry.WarStartsAt > LastWarCheck && Entry.WarStartsAt <= Now)
		{
			const FString Message = FString::Printf(TEXT("Der Krieg zwischen %s und %s hat begonnen."), *Entry.NameA, *Entry.NameB);
			NotifyParty(Entry.PartyA, Message);
			NotifyParty(Entry.PartyB, Message);
		}
	}
	LastWarCheck = Now;
}
