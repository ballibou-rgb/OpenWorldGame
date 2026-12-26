#include "OWGPlayerController.h"

#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "OWGBuilding.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameMode.h"
#include "OWGPlayerState.h"
#include "OWGSession.h"
#include "OWGShip.h"

namespace
{
	/** Nur Entwicklermodus. Schluessel des Spielers: Startparameter, sonst Datei, sonst wird einmalig einer erzeugt. */
	FString LoadOrCreateKey()
	{
		FString Key;
		if (FParse::Value(FCommandLine::Get(), TEXT("OWGKey="), Key))
		{
			return Key;
		}

		const FString Path = FPaths::ProjectSavedDir() / TEXT("OWGKey.txt");
		if (!FFileHelper::LoadFileToString(Key, *Path))
		{
			Key = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
			FFileHelper::SaveStringToFile(Key, *Path);
		}
		return Key.TrimStartAndEnd();
	}
}

void AOWGPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AOWGPlayerController, Progress, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOWGPlayerController, StaffRole, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOWGPlayerController, AccountNumber, COND_OwnerOnly);
}

void AOWGPlayerController::SyncProgress()
{
	const FOWGCharacterRecord& Record = ActiveCharacter.GetValue();
	Progress.Epoch = Record.Summary.Epoch;
	Progress.Stage = Record.Summary.Stage;
	Progress.LearnedRecipes = Record.LearnedRecipes;
	Progress.Quests = Record.Quests;
	Progress.Spawn = SpawnMarker;
	Progress.bHasGrave = Record.Grave.IsValid();
	Progress.Grave = Record.GraveLocation;
	Progress.Explored = Record.Explored;
	Progress.KnownItems = Record.KnownItems;
	Progress.Skills = Record.Skills;
	Progress.Experience = Record.Experience;
	Progress.bFreeChoice = AOWGGameMode::IsFreeChoice();
	Progress.FreeProfessions = AOWGGameMode::CountFreeProfessions(Record);
}

bool AOWGPlayerController::CanUse(FName Epoch, int32 Stage) const
{
	return (Epoch.IsNone() || Epoch == Progress.Epoch) && Stage <= Progress.Stage;
}

int32 AOWGPlayerController::GetProfessionLevel(FName Profession) const
{
	const FOWGSkill* Known = Progress.Skills.FindByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Profession; });
	return Known ? FMath::FloorToInt32(Known->Level) : -1;
}

bool AOWGPlayerController::HasSeenAll(const TMap<FName, int32>& Materials) const
{
	for (const TPair<FName, int32>& Material : Materials)
	{
		if (!Progress.KnownItems.Contains(Material.Key))
		{
			return false;
		}
	}
	return true;
}

bool AOWGPlayerController::KnowsRecipe(FName Id, const FOWGRecipeRow& Row) const
{
	return CanUse(Row.Epoch, Row.Stage) || Progress.LearnedRecipes.Contains(Id);
}

void AOWGPlayerController::ClientRequestKey_Implementation(bool bTicket)
{
	// Die Karte gilt nur einmal, also danach vergessen.
	const FString Ticket = MoveTemp(OWGSession::Ticket());
	OWGSession::Ticket().Reset();
	ServerAuthenticate(bTicket ? Ticket : LoadOrCreateKey());
}

void AOWGPlayerController::ClientShowCharacters_Implementation(
	const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message)
{
	OnShowCharacters.Broadcast(Characters, Epochs, Message);
}

void AOWGPlayerController::ClientNotify_Implementation(const FString& Message)
{
	OnNotify.Broadcast(Message);
}

void AOWGPlayerController::ServerAuthenticate_Implementation(const FString& Key)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Authenticate(this, Key);
}

void AOWGPlayerController::ServerCreateCharacter_Implementation(const FString& Name, FName Epoch, bool bFemale)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->CreateCharacter(this, Name, Epoch, bFemale);
}

void AOWGPlayerController::ServerSelectCharacter_Implementation(FGuid CharacterId)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SelectCharacter(this, CharacterId);
}

void AOWGPlayerController::ClientLoadHotbar_Implementation(const TArray<FName>& Items, const TArray<FName>& Offered)
{
	Hotbar.Load(Items, Offered);
}

void AOWGPlayerController::AssignHotbar(int32 Slot, FName Item)
{
	Hotbar.Set(Slot, Item);
	ServerSaveHotbar(Hotbar.GetItems(), Hotbar.GetOffered());
}

void AOWGPlayerController::OfferHotbar(const UOWGInventoryComponent& Inventory)
{
	if (Hotbar.OfferNew(Inventory))
	{
		ServerSaveHotbar(Hotbar.GetItems(), Hotbar.GetOffered());
	}
}

void AOWGPlayerController::ServerSaveHotbar_Implementation(const TArray<FName>& Items, const TArray<FName>& Offered)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	auto IsUnknown = [&](FName Item) { return !Item.IsNone() && !Data.Find<FOWGItemRow>(Data.Items, Item); };
	if (!ActiveCharacter.IsSet() || Items.Num() != FOWGHotbar::SlotCount || Offered.Num() > FOWGHotbar::MaxOffered
		|| Items.ContainsByPredicate(IsUnknown) || Offered.ContainsByPredicate(IsUnknown))
	{
		return;
	}
	// In die Datenbank kommt es mit der naechsten Sicherung des Charakters.
	ActiveCharacter->Hotbar = Items;
	ActiveCharacter->HotbarOffered = Offered;
}

void AOWGPlayerController::ServerUseItem_Implementation(FName Item)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->UseItem(this, Item);
}

void AOWGPlayerController::ServerMoveSlot_Implementation(int32 From, int32 To)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->MoveSlot(this, From, To);
}

void AOWGPlayerController::ServerDropItem_Implementation(FName Item)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->DropItem(this, Item);
}

void AOWGPlayerController::ServerUnequip_Implementation(EOWGEquipSlot Slot)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Unequip(this, Slot);
}

void AOWGPlayerController::ServerChooseProfession_Implementation(FName Profession)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->ChooseProfession(this, Profession);
}

void AOWGPlayerController::ServerRepair_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Repair(this);
}

void AOWGPlayerController::ServerCraft_Implementation(FName Recipe)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Craft(this, Recipe);
}

void AOWGPlayerController::ServerBuild_Implementation(FName Buildable, FVector Location, uint8 Rotation, const AOWGShip* Ship)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Build(this, Buildable, Location, Rotation, Ship);
}

void AOWGPlayerController::ServerDismount_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Dismount(this);
}

void AOWGPlayerController::ServerMoveStorage_Implementation(FName Item, bool bStore)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->MoveStorage(this, Item, bStore);
}

void AOWGPlayerController::ClientShowText_Implementation(const FString& Title, const FString& Text, FName Profession)
{
	OnShowText.Broadcast(Title, Text, Profession);
}

void AOWGPlayerController::ServerWriteRecipe_Implementation(FName Recipe, bool bBook)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->WriteRecipe(this, Recipe, bBook);
}

void AOWGPlayerController::ClientShowEvents_Implementation(const TArray<FString>& Lines)
{
	OnShowEvents.Broadcast(Lines);
}

void AOWGPlayerController::ClientShowStorage_Implementation(
	const FString& Title, const TArray<FOWGItemStack>& Contents, const TArray<FOWGItemStack>& Own)
{
	OnShowStorage.Broadcast(Title, Contents, Own);
}

void AOWGPlayerController::ServerDemolish_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Demolish(this);
}

void AOWGPlayerController::ClientShowTrade_Implementation(const FOWGTradeView& View)
{
	OnShowTrade.Broadcast(View);
}

void AOWGPlayerController::ClientCloseTrade_Implementation()
{
	OnCloseTrade.Broadcast();
}

void AOWGPlayerController::ServerRequestTrade_Implementation(AOWGPlayerState* Target)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->RequestTrade(this, Target);
}

void AOWGPlayerController::ServerChangeOffer_Implementation(FName Item, int32 Change)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->ChangeOffer(this, Item, Change);
}

void AOWGPlayerController::ServerAcceptTrade_Implementation(int32 Revision)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->AcceptTrade(this, Revision);
}

void AOWGPlayerController::ServerEndTrade_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->EndTrade(this, TEXT("Handel abgebrochen."));
}

void AOWGPlayerController::ServerGive_Implementation(AOWGPlayerState* Target, FName Item)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->GiveItem(this, Target, Item);
}

void AOWGPlayerController::ServerTeach_Implementation(AOWGPlayerState* Target)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Teach(this, Target);
}

void AOWGPlayerController::ServerCreateGroup_Implementation(const FString& GroupName)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->CreateGroup(this, GroupName);
}

void AOWGPlayerController::ServerInvite_Implementation(AOWGPlayerState* Target)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Invite(this, Target);
}

void AOWGPlayerController::ServerAcceptInvite_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->AcceptInvite(this);
}

void AOWGPlayerController::ServerLeaveGroup_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->LeaveGroup(this);
}

void AOWGPlayerController::ServerProposeRelation_Implementation(FGuid OtherParty, EOWGRelation Relation)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->ProposeRelation(this, OtherParty, Relation);
}

void AOWGPlayerController::ServerChat_Implementation(EOWGChatChannel Channel, const FString& Text)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SendChat(this, Channel, Text);
}

void AOWGPlayerController::ServerRequestPlayers_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SendPlayerList(this);
}

void AOWGPlayerController::ClientChat_Implementation(EOWGChatChannel Channel, const FString& Sender, const FString& Text)
{
	OnChat.Broadcast(Channel, Sender, Text);
}

void AOWGPlayerController::ClientShowPlayers_Implementation(const TArray<FOWGPlayerListEntry>& Entries, int32 Total)
{
	OnShowPlayers.Broadcast(Entries, Total);
}

void AOWGPlayerController::ClientDisconnect_Implementation(const FString& Reason)
{
	OnDisconnected.Broadcast(Reason);
	ConsoleCommand(TEXT("disconnect"));
}

void AOWGPlayerController::ClientShowStaff_Implementation(const FOWGStaffView& View)
{
	OnShowStaff.Broadcast(View);
}

void AOWGPlayerController::ServerRequestStaff_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SendStaffView(this);
}

void AOWGPlayerController::ServerPunish_Implementation(const FString& Name, EOWGPenalty Kind, int32 Minutes, const FString& Reason)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Punish(this, Name, Kind, Minutes, Reason);
}

void AOWGPlayerController::ServerLiftPenalty_Implementation(const FString& Name, EOWGPenalty Kind)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->LiftPenalty(this, Name, Kind);
}

void AOWGPlayerController::ServerSetStaffRole_Implementation(const FString& Name, EOWGStaffRole NewRole)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SetStaffRole(this, Name, NewRole);
}

void AOWGPlayerController::ServerSetMessage_Implementation(const FString& Text)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SetServerMessage(this, Text);
}

void AOWGPlayerController::AcknowledgePossession(APawn* P)
{
	Super::AcknowledgePossession(P);
	if (P && IsLocalController())
	{
		OnEnterWorld.Broadcast();
	}
}

void AOWGPlayerController::PawnLeavingGame()
{
	// Letzte Gelegenheit zum Speichern: Super zerstoert die Figur samt Inventar.
	if (AOWGGameMode* GameMode = GetWorld()->GetAuthGameMode<AOWGGameMode>())
	{
		GameMode->Dismount(this);
		GameMode->SavePlayer(this);
	}
	Super::PawnLeavingGame();
}
