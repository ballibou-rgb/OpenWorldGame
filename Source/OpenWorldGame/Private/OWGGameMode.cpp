#include "OWGGameMode.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameSession.h"
#include "HAL/PlatformMisc.h"
#include "Math/RandomStream.h"
#include "Misc/Crc.h"
#include "Misc/DateTime.h"
#include "Misc/SecureHash.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGLog.h"
#include "OWGPlayerController.h"
#include "OWGResourceNode.h"
#include "OWGServerConfig.h"
#include "OWGTestArena.h"
#include "TimerManager.h"

namespace
{
	constexpr int32 MaxCharactersPerAccount = 8;
	constexpr double InteractInterval = 0.6;
	constexpr float InteractRange = 220.f;

	bool IsValidKey(const FString& Key)
	{
		if (Key.Len() < 8 || Key.Len() > 64)
		{
			return false;
		}
		for (const TCHAR Char : Key)
		{
			if (!(FChar::IsAlnum(Char) || Char == TEXT('-')))
			{
				return false;
			}
		}
		return true;
	}

	bool IsValidName(const FString& Name)
	{
		if (Name.Len() < 3 || Name.Len() > 20)
		{
			return false;
		}
		for (const TCHAR Char : Name)
		{
			if (!(FChar::IsAlnum(Char) || Char == TEXT(' ') || Char == TEXT('-')))
			{
				return false;
			}
		}
		return true;
	}

	/** In der Datenbank steht nur der Hash, damit eine kopierte Datei keine Schluessel verraet. */
	FString HashKey(const FString& Key)
	{
		const FTCHARToUTF8 Utf8(*Key);
		return FSHA1::HashBuffer(Utf8.Get(), Utf8.Length()).ToString();
	}
}

AOWGGameMode::AOWGGameMode()
{
	DefaultPawnClass = AOWGCharacter::StaticClass();
	PlayerControllerClass = AOWGPlayerController::StaticClass();
}

// ---------------------------------------------------------------- Start und Ende

bool AOWGGameMode::IsHostingWorld() const
{
	return GetNetMode() != NM_Standalone;
}

void AOWGGameMode::ShutdownWithError(const FString& Reason)
{
	// Lieber gar nicht laufen als mit falschen Regeln oder ohne Speicherstand.
	UE_LOG(LogOWG, Error, TEXT("Server beendet sich: %s"), *Reason);
	FPlatformMisc::RequestExitWithStatus(false, 1);
}

void AOWGGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UOWGServerConfig* ServerConfig = GetMutableDefault<UOWGServerConfig>();
	FString ConfigError;
	if (!ServerConfig->ApplyCommandLine(ConfigError))
	{
		ShutdownWithError(ConfigError);
		return;
	}
	GameSession->MaxPlayers = ServerConfig->MaxPlayers;
}

void AOWGGameMode::StartPlay()
{
	if (IsHostingWorld())
	{
		const UOWGServerConfig* ServerConfig = GetDefault<UOWGServerConfig>();
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const bool bFixed = ServerConfig->EpochMode == EOWGEpochMode::Fixed;

		if (!Data.IsDataValid())
		{
			ShutdownWithError(TEXT("Spieldaten sind fehlerhaft, siehe oben"));
		}
		else if (bFixed && !Data.Find<FOWGEpochRow>(Data.Epochs, ServerConfig->FixedEpoch))
		{
			ShutdownWithError(FString::Printf(TEXT("Epoche '%s' ist unbekannt"), *ServerConfig->FixedEpoch.ToString()));
		}
		else if (!Database.Open(ServerConfig->GetDatabasePath()))
		{
			Database.Close();
			ShutdownWithError(TEXT("Spielstand laesst sich nicht oeffnen"));
		}
		else
		{
			GetWorld()->SpawnActor<AOWGTestArena>();
			SpawnResourceNodes();
			GetWorldTimerManager().SetTimer(
				AutosaveTimer, this, &AOWGGameMode::SaveAllPlayers, ServerConfig->AutosaveSeconds, /*bLoop*/ true);
			UE_LOG(LogOWG, Display, TEXT("Welt bereit: Epochen=%s, MaxSpieler=%d, Spielstand=%s"),
				bFixed ? *ServerConfig->FixedEpoch.ToString() : TEXT("Gemischt"),
				ServerConfig->MaxPlayers, *ServerConfig->GetDatabasePath());
		}
	}
	Super::StartPlay();
}

void AOWGGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SaveAllPlayers();
	Database.Close();
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------- Anmeldung und Charaktere

void AOWGGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (IsHostingWorld())
	{
		UE_LOG(LogOWG, Display, TEXT("Spieler verbunden: %s (%d online)"), *GetNameSafe(NewPlayer), GetNumPlayers());
		CastChecked<AOWGPlayerController>(NewPlayer)->ClientRequestKey();
	}
}

void AOWGGameMode::Logout(AController* Exiting)
{
	UE_LOG(LogOWG, Display, TEXT("Spieler getrennt: %s"), *GetNameSafe(Exiting));
	Super::Logout(Exiting);
}

void AOWGGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// Absichtlich ohne Super: Eine Figur gibt es erst nach der Charakterwahl.
}

bool AOWGGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	const AOWGPlayerController* OWGPlayer = Cast<AOWGPlayerController>(Player);
	return OWGPlayer && OWGPlayer->ActiveCharacter.IsSet() && Super::PlayerCanRestart_Implementation(Player);
}

void AOWGGameMode::Authenticate(AOWGPlayerController* Player, const FString& Key)
{
	if (!Database.IsOpen() || !Player->Account.IsEmpty())
	{
		return;
	}
	// Vorlaeufig: Jeder wohlgeformte Schluessel gilt als Account. Spaeter prueft ihn hier der zentrale Key-Dienst.
	if (!IsValidKey(Key))
	{
		SendCharacters(Player, TEXT("Dieser Schlüssel ist ungültig."));
		return;
	}

	const FString Account = HashKey(Key);
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->Account == Account)
		{
			SendCharacters(Player, TEXT("Dieser Schlüssel ist bereits angemeldet."));
			return;
		}
	}
	Player->Account = Account;
	SendCharacters(Player);
}

void AOWGGameMode::SendCharacters(AOWGPlayerController* Player, const FString& Message)
{
	TArray<FOWGCharacterSummary> Characters;
	TArray<FName> Epochs;
	if (!Player->Account.IsEmpty())
	{
		Database.LoadCharacters(Player->Account, Characters);
		const UOWGServerConfig* ServerConfig = GetDefault<UOWGServerConfig>();
		for (const FName Epoch : UOWGDataSubsystem::Get().Epochs->GetRowNames())
		{
			if (ServerConfig->IsEpochAllowed(Epoch))
			{
				Epochs.Add(Epoch);
			}
		}
	}
	Player->ClientShowCharacters(Characters, Epochs, Message);
}

void AOWGGameMode::CreateCharacter(AOWGPlayerController* Player, const FString& Name, FName Epoch, bool bFemale)
{
	if (Player->Account.IsEmpty() || Player->ActiveCharacter.IsSet())
	{
		return;
	}

	const FString CleanName = Name.TrimStartAndEnd();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGEpochRow* EpochRow = Data.Find<FOWGEpochRow>(Data.Epochs, Epoch);
	if (!EpochRow || !GetDefault<UOWGServerConfig>()->IsEpochAllowed(Epoch))
	{
		SendCharacters(Player, TEXT("Diese Epoche gibt es auf diesem Server nicht."));
		return;
	}
	if (!IsValidName(CleanName))
	{
		SendCharacters(Player, TEXT("Der Name braucht 3 bis 20 Buchstaben oder Ziffern."));
		return;
	}
	if (Database.IsNameTaken(CleanName))
	{
		SendCharacters(Player, TEXT("Dieser Name ist schon vergeben."));
		return;
	}
	TArray<FOWGCharacterSummary> Existing;
	if (!Database.LoadCharacters(Player->Account, Existing) || Existing.Num() >= MaxCharactersPerAccount)
	{
		SendCharacters(Player, TEXT("Du hast schon die höchste Anzahl an Charakteren."));
		return;
	}

	FOWGCharacterRecord Record;
	Record.Summary.Id = FGuid::NewGuid();
	Record.Summary.Name = CleanName;
	Record.Summary.Epoch = Epoch;
	Record.Summary.bFemale = bFemale;
	for (const FName Item : EpochRow->StarterItems)
	{
		FOWGItemStack& Stack = Record.Inventory.AddDefaulted_GetRef();
		Stack.Item = Item;
		Stack.Count = 1;
	}
	const bool bCreated = Database.CreateCharacter(Player->Account, Record);
	SendCharacters(Player, bCreated ? FString() : FString(TEXT("Der Charakter konnte nicht gespeichert werden.")));
}

void AOWGGameMode::SelectCharacter(AOWGPlayerController* Player, const FGuid& CharacterId)
{
	if (Player->Account.IsEmpty() || Player->ActiveCharacter.IsSet())
	{
		return;
	}

	FOWGCharacterRecord Record;
	if (!Database.LoadCharacter(Player->Account, CharacterId, Record))
	{
		SendCharacters(Player, TEXT("Dieser Charakter wurde nicht gefunden."));
		return;
	}
	if (!GetDefault<UOWGServerConfig>()->IsEpochAllowed(Record.Summary.Epoch))
	{
		SendCharacters(Player, TEXT("Die Epoche dieses Charakters ist auf diesem Server nicht erlaubt."));
		return;
	}

	UE_LOG(LogOWG, Display, TEXT("%s betritt die Welt"), *Record.Summary.Name);
	Player->ActiveCharacter = MoveTemp(Record);
	RestartPlayer(Player);
}

APawn* AOWGGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	const AOWGPlayerController* Player = CastChecked<AOWGPlayerController>(NewPlayer);
	const FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();

	FTransform Transform;
	if (Record.bHasLocation)
	{
		Transform = FTransform(FRotator(0.0, Record.Yaw, 0.0), Record.Location);
	}
	else
	{
		// Der goldene Winkel verteilt beliebig viele neue Spieler auf einem Ring.
		constexpr double RingRadius = 800.0;
		constexpr double GoldenAngle = 137.508;
		const FRotator Direction(0.0, SpawnCount++ * GoldenAngle, 0.0);
		Transform = FTransform(Direction.Vector() * RingRadius + FVector(0.0, 0.0, 150.0));
	}

	AOWGCharacter* Character = Cast<AOWGCharacter>(SpawnDefaultPawnAtTransform(NewPlayer, Transform));
	if (Character)
	{
		Character->SetIdentity(Record.Summary);
		Character->GetInventory()->SetStacks(Record.Inventory);
	}
	return Character;
}

// ---------------------------------------------------------------- Speichern

void AOWGGameMode::UpdateRecord(AOWGPlayerController* Player)
{
	const AOWGCharacter* Character = Player->GetPawn<AOWGCharacter>();
	if (Character && Player->ActiveCharacter.IsSet())
	{
		FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
		Record.bHasLocation = true;
		Record.Location = Character->GetActorLocation();
		Record.Yaw = Character->GetActorRotation().Yaw;
		Record.Inventory = Character->GetInventory()->GetStacks();
	}
}

void AOWGGameMode::SavePlayer(AOWGPlayerController* Player)
{
	if (!Database.IsOpen() || !Player->ActiveCharacter.IsSet() || !Player->GetPawn())
	{
		return;
	}
	UpdateRecord(Player);
	if (!Database.SaveCharacter(Player->ActiveCharacter.GetValue()))
	{
		UE_LOG(LogOWG, Error, TEXT("%s konnte nicht gespeichert werden"), *Player->ActiveCharacter->Summary.Name);
	}
}

void AOWGGameMode::SaveAllPlayers()
{
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		SavePlayer(*It);
	}
}

// ---------------------------------------------------------------- Rohstoffe

void AOWGGameMode::SpawnResourceNodes()
{
	TMap<FString, int64> DepletedNodes;
	Database.LoadDepletedNodes(DepletedNodes);
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();

	UOWGDataSubsystem::Get().ResourceNodes->ForeachRow<FOWGResourceNodeRow>(TEXT("SpawnResourceNodes"),
		[&](const FName& Type, const FOWGResourceNodeRow& Row)
	{
		for (int32 Index = 0; Index < Row.ArenaCount; ++Index)
		{
			// Die ID bestimmt den Platz, dadurch steht nach jedem Neustart alles an derselben Stelle.
			const FString NodeId = FString::Printf(TEXT("Arena.%s.%d"), *Type.ToString(), Index);
			FRandomStream Random(FCrc::StrCrc32(*NodeId));
			const float Angle = Random.FRandRange(0.f, 360.f);
			const float Distance = Random.FRandRange(1500.f, 8000.f);
			const FTransform Transform(FRotator(0.f, Angle, 0.f), FRotator(0.f, Angle, 0.f).Vector() * Distance);

			// Zeitstempel statt Timer im Spielstand: Rohstoffe wachsen auch nach, waehrend der Server aus ist.
			const int64* DepletedAt = DepletedNodes.Find(NodeId);
			const int64 Remaining = DepletedAt ? *DepletedAt + Row.RespawnSeconds - Now : 0;
			if (DepletedAt && Remaining <= 0)
			{
				Database.DeleteDepletedNode(NodeId);
			}

			AOWGResourceNode* Node = GetWorld()->SpawnActorDeferred<AOWGResourceNode>(
				AOWGResourceNode::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Node->InitNode(NodeId, Type, Remaining > 0);
			Node->FinishSpawning(Transform);
			if (Remaining > 0)
			{
				ScheduleRespawn(Node, float(Remaining));
			}
		}
	});
}

void AOWGGameMode::ScheduleRespawn(AOWGResourceNode* Node, float Seconds)
{
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(
		Timer, FTimerDelegate::CreateUObject(this, &AOWGGameMode::RespawnNode, Node), FMath::Max(Seconds, 1.f), /*bLoop*/ false);
}

void AOWGGameMode::RespawnNode(AOWGResourceNode* Node)
{
	if (IsValid(Node))
	{
		Node->SetDepleted(false);
		Database.DeleteDepletedNode(Node->GetNodeId());
	}
}

AOWGResourceNode* AOWGGameMode::FindNodeInReach(const AOWGCharacter* Character) const
{
	const FVector Origin = Character->GetActorLocation();
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Character);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(InteractRange), Params);

	AOWGResourceNode* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AOWGResourceNode* Node = Cast<AOWGResourceNode>(Overlap.GetActor());
		if (!Node || Node->IsDepleted())
		{
			continue;
		}
		const FVector Offset = Node->GetActorLocation() - Origin;
		const double Distance = Offset.Size2D();
		// Nur, was ungefaehr vor der Figur steht
		const bool bInFront = FVector::DotProduct(Offset.GetSafeNormal2D(), Character->GetActorForwardVector()) > 0.3;
		if (bInFront && Distance < BestDistance)
		{
			Best = Node;
			BestDistance = Distance;
		}
	}
	return Best;
}

void AOWGGameMode::Interact(AOWGCharacter* Character)
{
	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || Now - Character->LastInteractTime < InteractInterval)
	{
		return;
	}
	Character->LastInteractTime = Now;

	AOWGResourceNode* Node = FindNodeInReach(Character);
	if (!Node)
	{
		return;
	}

	const FOWGResourceNodeRow* Row = Node->GetRow();
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const int32 Damage = Row->RequiredTool == EOWGToolType::None ? 1 : Inventory->GetToolPower(Row->RequiredTool);
	if (Damage <= 0)
	{
		Player->ClientNotify(TEXT("Dafür fehlt dir das passende Werkzeug."));
		return;
	}

	if (Damage < Node->GetHealth())
	{
		Node->ApplyDamage(Damage);
		Player->ClientNotify(FString::Printf(TEXT("%s: %d / %d"), *Row->DisplayName, Node->GetHealth(), Row->Health));
		return;
	}

	const int32 Count = FMath::Max(1, FMath::RoundToInt(Row->DropCount * GetDefault<UOWGServerConfig>()->ResourceMultiplier));
	if (!Inventory->AddItem(Row->DropItem, Count))
	{
		Player->ClientNotify(TEXT("Dein Inventar ist voll."));
		return;
	}
	Node->SetDepleted(true);
	ScheduleRespawn(Node, float(Row->RespawnSeconds));

	UpdateRecord(Player);
	if (!Database.SaveHarvest(Player->ActiveCharacter.GetValue(), Node->GetNodeId(), FDateTime::UtcNow().ToUnixTimestamp()))
	{
		UE_LOG(LogOWG, Error, TEXT("Ernte von %s konnte nicht gespeichert werden"), *Player->ActiveCharacter->Summary.Name);
	}

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	Player->ClientNotify(FString::Printf(TEXT("+%d %s"), Count,
		*Data.Find<FOWGItemRow>(Data.Items, Row->DropItem)->DisplayName));
}
