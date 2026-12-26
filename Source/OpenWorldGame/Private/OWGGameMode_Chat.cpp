// Chat und Liste aller Spieler
#include "OWGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGPlayerController.h"

namespace
{
	constexpr int32 MaxChatLength = 200;
	/** Mehr passt nicht sinnvoll in eine Nachricht und auf den Bildschirm. */
	constexpr int32 MaxListedCharacters = 200;
}

FString AOWGGameMode::CleanText(const FString& Text, int32 MaxLength)
{
	FString Clean;
	for (const TCHAR Letter : Text.Left(MaxLength))
	{
		Clean.AppendChar(Letter < 32 || Letter == 127 ? TEXT(' ') : Letter);
	}
	return Clean.TrimStartAndEnd();
}

void AOWGGameMode::SendChat(AOWGPlayerController* Player, EOWGChatChannel Channel, const FString& Text)
{
	const FString Clean = CleanText(Text, MaxChatLength);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player->ActiveCharacter.IsSet() || Clean.IsEmpty() || (Channel != EOWGChatChannel::World && Channel != EOWGChatChannel::Allies))
	{
		return;
	}
	if (IsMuted(Player))
	{
		return;
	}
	if (Now < Player->NextChatTime)
	{
		Player->ClientNotify(TEXT("Nicht so schnell."));
		return;
	}
	Player->NextChatTime = Now + OWGSettings::Get(TEXT("ChatPauseSeconds"));

	if (Clean.StartsWith(TEXT("@")))
	{
		SendPigeon(Player, Clean);
		return;
	}

	const FOWGCharacterSummary& Sender = Player->ActiveCharacter->Summary;
	int32 Others = 0;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (!It->ActiveCharacter.IsSet())
		{
			continue;
		}
		if (Channel == EOWGChatChannel::World || AreFriends(Sender.Id, It->ActiveCharacter->Summary.Id))
		{
			It->ClientChat(Channel, Sender.Name, Clean);
			Others += *It != Player;
		}
	}
	if (Others == 0)
	{
		Player->ClientNotify(Channel == EOWGChatChannel::World ? TEXT("Gerade ist niemand sonst online.") : TEXT("Gerade ist niemand aus deiner Gruppe und kein Verbündeter online."));
	}
}

void AOWGGameMode::SendPlayerList(AOWGPlayerController* Player)
{
	constexpr double ListInterval = 1.0;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Database.IsOpen() || !Player->ActiveCharacter.IsSet() || Now < Player->NextListTime)
	{
		return;
	}
	Player->NextListTime = Now + ListInterval;

	TArray<FOWGCharacterSummary> Characters;
	if (!Database.LoadAllCharacters(Characters))
	{
		return;
	}
	TMap<FGuid, int32> OnlineStages;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet())
		{
			OnlineStages.Add(It->ActiveCharacter->Summary.Id, It->ActiveCharacter->Summary.Stage);
		}
	}

	// Erst alle, die online sind, dann der Rest. Beides bleibt nach Namen sortiert.
	TArray<FOWGPlayerListEntry> Entries;
	for (const bool bOnline : { true, false })
	{
		for (const FOWGCharacterSummary& Character : Characters)
		{
			const int32* Stage = OnlineStages.Find(Character.Id);
			if ((Stage != nullptr) != bOnline || Entries.Num() >= MaxListedCharacters)
			{
				continue;
			}
			FOWGPlayerListEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Name = Character.Name;
			Entry.Epoch = Character.Epoch;
			Entry.Stage = Stage ? *Stage : Character.Stage;
			Entry.bOnline = bOnline;
			const FGuid Party = GetPartyOf(Character.Id);
			if (const FOWGGroup* Group = GetWorldState()->FindGroup(Party))
			{
				Entry.Group = Group->Name;
			}
		}
	}
	Player->ClientShowPlayers(Entries, Characters.Num());
}
