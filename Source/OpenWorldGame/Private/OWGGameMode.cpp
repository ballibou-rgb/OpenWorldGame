#include "OWGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameSession.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/SecureHash.h"
#include "OWGAnimal.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGBuildSettings.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGLog.h"
#include "OWGPlayerController.h"
#include "OWGPlayerState.h"
#include "OWGProjectile.h"
#include "OWGServerConfig.h"
#include "OWGTestArena.h"
#include "OWGVitalsComponent.h"
#include "OWGWorldGenerator.h"
#include "TimerManager.h"

namespace
{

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
	GameStateClass = AOWGGameState::StaticClass();
	PlayerStateClass = AOWGPlayerState::StaticClass();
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
	// Die Grenze fuer normale Spieler prueft AdmitPlayer, sobald das Konto bekannt ist.
	GameSession->MaxPlayers = ServerConfig->MaxPlayers + OWGBuildSettings::StaffSlots;
}

void AOWGGameMode::StartPlay()
{
	if (IsHostingWorld())
	{
		const UOWGServerConfig* ServerConfig = GetDefault<UOWGServerConfig>();
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const bool bFixed = ServerConfig->EpochMode == EOWGEpochMode::Fixed;

		FString LoginError;
		if (!PrepareLogin(LoginError))
		{
			ShutdownWithError(LoginError);
		}
		else if (!Data.AreTablesValid())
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
		else if (PrepareWorldCode())
		{
			StartWorld();
			UE_LOG(LogOWG, Display, TEXT("Welt bereit: Epochen=%s, MaxSpieler=%d, Spielstand=%s"),
				bFixed ? *ServerConfig->FixedEpoch.ToString() : TEXT("Gemischt"),
				ServerConfig->MaxPlayers, *ServerConfig->GetDatabasePath());
		}
	}
	Super::StartPlay();
}

bool AOWGGameMode::PrepareWorldCode()
{
	const FString Wanted = OWGWorldGenerator::NormalizeCode(GetDefault<UOWGServerConfig>()->WorldCode);
	if (!Wanted.IsEmpty() && !OWGWorldGenerator::IsValidCode(Wanted))
	{
		ShutdownWithError(FString::Printf(TEXT("Weltcode '%s' ist ungueltig: 3 bis 32 Zeichen, nur A-Z, 0-9 und Bindestrich"), *Wanted));
		return false;
	}

	FString Code;
	bool bFlat = false;
	int32 Side = 0;
	if (!Database.LoadWorld(Code, Side, bFlat))
	{
		ShutdownWithError(TEXT("Weltcode laesst sich nicht lesen"));
		return false;
	}
	if (bFlat)
	{
		ShutdownWithError(TEXT("Diese Welt stammt aus der Zeit vor Bergen und Wasser. Bitte einen neuen Weltnamen waehlen, z. B. WORLD=Midgard. Die alte Datei bleibt liegen."));
		return false;
	}
	if (Code.IsEmpty())
	{
		Code = Wanted.IsEmpty() ? OWGWorldGenerator::MakeCode() : Wanted;
		// Nur hier zaehlt die Spielerzahl. Wer sie spaeter aendert, behaelt seine Welt, wie sie ist.
		Side = OWGBiomeMap::ComputeSide(GetDefault<UOWGServerConfig>()->MaxPlayers);
		if (!Database.SaveWorld(Code, Side))
		{
			ShutdownWithError(TEXT("Weltcode laesst sich nicht speichern"));
			return false;
		}
		UE_LOG(LogOWG, Display, TEXT("Neue Welt erzeugt, Weltcode: %s"), *Code);
	}
	else
	{
		UE_LOG(LogOWG, Display, TEXT("Vorhandene Welt geladen, Weltcode: %s"), *Code);
		if (!Wanted.IsEmpty() && Wanted != Code)
		{
			UE_LOG(LogOWG, Warning, TEXT("Weltcode %s wird ignoriert: Eine Welt bleibt immer dieselbe. Fuer eine neue einen anderen Weltnamen waehlen."), *Wanted);
		}
	}
	GetWorldState()->SetWorld(Code, Side);
	UE_LOG(LogOWG, Display, TEXT("Weltgroesse: %.1f x %.1f km, berechnet bei der Erzeugung aus der Spielerzahl"), Side * 0.2, Side * 0.2);
	return true;
}

void AOWGGameMode::StartWorld()
{
	const UOWGServerConfig* ServerConfig = GetDefault<UOWGServerConfig>();

	AOWGGameState* State = GetWorldState();
	State->DaySeconds = ServerConfig->DayMinutes * 60.f;
	State->DaysPerSeason = ServerConfig->DaysPerSeason;
	// Neue Welten beginnen um 8 Uhr morgens.
	State->TimeOffset = State->DaySeconds * 8.0 / 24.0;
	Database.LoadWorldTime(State->TimeOffset);
	Database.LoadGroups(State->Groups);
	Database.LoadRelations(State->Relations);
	Database.LoadMemberships(Memberships);
	Database.LoadStaffRoles(StaffRoles);

	State->Era = Database.LoadEra();
	GetWorld()->SpawnActor<AOWGTestArena>();
	LoadTerrain();
	SpawnResourceNodes();
	SpawnBuildings();
	SpawnMasters();
	SpawnAnimals();
	SpawnRemnants();

	FTimerManager& Timers = GetWorldTimerManager();
	Timers.SetTimer(AutosaveTimer, this, &AOWGGameMode::SaveAll, ServerConfig->AutosaveSeconds, /*bLoop*/ true);
	Timers.SetTimer(SurvivalTimer, this, &AOWGGameMode::TickSurvival, 1.f, /*bLoop*/ true);
	Timers.SetTimer(BuildingTimer, this, &AOWGGameMode::TickBuildings, 5.f, /*bLoop*/ true);
	Timers.SetTimer(TrapTimer, this, &AOWGGameMode::TickTraps, 0.2f, /*bLoop*/ true);
	LastWarCheck = FDateTime::UtcNow().ToUnixTimestamp();
	AOWGAnimal::OnStrike = [this](AOWGAnimal& Animal, AActor& Target) { HandleStrike(Animal, Target); };
	AOWGAnimal::GetSneakFactor = [this](const APawn& Pawn) { return 1.f - GetSkillBonus(Pawn.GetController<AOWGPlayerController>(), TEXT("Sneaking")); };
	AOWGAnimal::OnAlert = [this](AOWGAnimal& Animal, AActor& Target) { HandleAlert(Animal, Target); };
	AOWGAnimal::FindPrey = [this](AOWGAnimal& Animal) { return FindPrey(Animal); };
	AOWGAnimal::GetScent = [this](const APawn& Pawn)
	{
		const AOWGCharacter* Character = Cast<AOWGCharacter>(&Pawn);
		return !Character ? 1.f : HasEffect(Character, TEXT("Clean")) ? 0.5f : HasEffect(Character, TEXT("Dirty")) ? OWGSettings::Get(TEXT("DirtyScent")) : 1.f;
	};
	AOWGAnimal::FindOwnerPawn = [this](const FGuid& Id) -> APawn*
	{
		const AOWGPlayerController* Master = FindPlayer(Id);
		return Master ? Master->GetPawn() : nullptr;
	};
	AOWGAnimal::IsAbroad = [this](const FOWGAnimalRow& Row)
	{
		const AOWGGameState* World = GetWorldState();
		return !(Row.bHibernates && World->GetSeason() == EOWGSeason::Winter)
			&& (Row.Active == EOWGActivity::Always || (Row.Active == EOWGActivity::Night) == World->IsNight());
	};
	AOWGProjectile::OnImpact = [this](AOWGProjectile& Projectile, const FHitResult& Impact) { HandleImpact(Projectile, Impact); };
	AOWGBuilding::CanSeeTrap = [this](const AOWGBuilding& Trap, const AActor* Viewer) { return CanSeeTrap(Trap, Viewer); };
	Timers.SetTimer(SpoilageTimer, this, &AOWGGameMode::TickSpoilage, 60.f, /*bLoop*/ true);
	Timers.SetTimer(LivestockTimer, this, &AOWGGameMode::TickLivestock, 60.f, /*bLoop*/ true);
	TickSeason();
	ReadServerMessage();
	Timers.SetTimer(MessageTimer, this, &AOWGGameMode::ReadServerMessage, 5.f, /*bLoop*/ true);
	Timers.SetTimer(MeasureTimer, this, &AOWGGameMode::MeasureTicks, 2.f, /*bLoop*/ true);
	StartAgentLink();
}

void AOWGGameMode::MeasureTicks()
{
	const double Now = FPlatformTime::Seconds();
	if (MeasuredTime > 0.0 && Now > MeasuredTime)
	{
		GetWorldState()->ServerTicks = FMath::RoundToInt32(double(GFrameCounter - MeasuredFrame) / (Now - MeasuredTime));
	}
	MeasuredFrame = GFrameCounter;
	MeasuredTime = Now;
}

void AOWGGameMode::ReadServerMessage()
{
	ReadStaffFiles();
	constexpr int32 MaxLength = 1000;
	const FString Path = GetDefault<UOWGServerConfig>()->GetMessagePath();
	FString Text;
	if (IFileManager::Get().FileExists(*Path) && !FFileHelper::LoadFileToString(Text, *Path))
	{
		return;
	}
	Text = Text.TrimStartAndEnd().Left(MaxLength);
	FString& Shown = GetWorldState()->ServerMessage;
	if (Shown != Text)
	{
		Shown = Text;
		UE_LOG(LogOWG, Display, TEXT("Nachricht an alle: %s"), Text.IsEmpty() ? TEXT("(entfernt)") : *Text);
	}
}

AOWGGameState* AOWGGameMode::GetWorldState() const
{
	return GetGameState<AOWGGameState>();
}

void AOWGGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	AOWGBuilding::CanSeeTrap = nullptr;
	AOWGAnimal::OnStrike = nullptr;
	AOWGAnimal::OnAlert = nullptr;
	AOWGAnimal::FindPrey = nullptr;
	AOWGAnimal::GetScent = nullptr;
	AOWGAnimal::FindOwnerPawn = nullptr;
	AOWGAnimal::GetSneakFactor = nullptr;
	AOWGProjectile::OnImpact = nullptr;
	AOWGAnimal::IsAbroad = nullptr;
	if (Database.IsOpen())
	{
		// Reittiere und Boote dort abstellen, wo ihre Reiter gerade sind
		for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
		{
			Dismount(*It);
		}
	}
	SaveAll();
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
		AOWGPlayerController* Player = CastChecked<AOWGPlayerController>(NewPlayer);
		Player->ClientRequestKey(bTicketLogin);
		constexpr float LoginSeconds = 30.f;
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer,
			FTimerDelegate::CreateUObject(this, &AOWGGameMode::CheckLogin, TWeakObjectPtr<AOWGPlayerController>(Player)), LoginSeconds, /*bLoop*/ false);
	}
}

void AOWGGameMode::Logout(AController* Exiting)
{
	UE_LOG(LogOWG, Display, TEXT("Spieler getrennt: %s"), *GetNameSafe(Exiting));
	const AOWGPlayerController* Player = Cast<AOWGPlayerController>(Exiting);
	if (Player && Player->ActiveCharacter.IsSet())
	{
		AddAgentEvent(TEXT("spieler"), Player->ActiveCharacter->Summary.Name + TEXT(" verlässt die Welt"));
	}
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
	if (!Database.IsOpen() || !Player->Account.IsEmpty() || Player->bRejected)
	{
		return;
	}
	if (bTicketLogin)
	{
		JoinWithTicket(Player, Key);
		return;
	}
	// Entwicklermodus: Jeder wohlgeformte Schluessel gilt als Konto.
	if (!IsValidKey(Key))
	{
		SendCharacters(Player, TEXT("Dieser Schlüssel ist ungültig."));
		return;
	}

	if (AdmitPlayer(Player, HashKey(Key)))
	{
		SendCharacters(Player);
	}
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
	if (!Database.LoadCharacters(Player->Account, Existing) || Existing.Num() >= OWGBuildSettings::MaxCharactersPerAccount)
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
	AddAgentEvent(TEXT("spieler"), Record.Summary.Name + TEXT(" betritt die Welt"));
	AOWGPlayerState* PlayerState = Player->GetPlayerState<AOWGPlayerState>();
	PlayerState->CharacterName = Record.Summary.Name;
	PlayerState->CharacterId = Record.Summary.Id;
	PlayerState->GroupId = Record.Group;
	Player->ActiveCharacter = MoveTemp(Record);
	const bool bFirstTime = !Player->ActiveCharacter->bHasStart;
	RestartPlayer(Player);
	// Ein Grab, das waehrend der Abwesenheit verschwunden ist, nicht mehr anzeigen
	FOWGCharacterRecord& Active = Player->ActiveCharacter.GetValue();
	if (Active.Grave.IsValid() && !Buildings.ContainsByPredicate([&](const AOWGBuilding* Building) { return Building->GetRecord().Id == Active.Grave; }))
	{
		Active.Grave = FGuid();
	}
	SyncPlayer(Player);
	Player->ClientLoadHotbar(Active.Hotbar, Active.HotbarOffered);
	ShowEvents(Player);
	if (bFirstTime)
	{
		ShowStoryText(Player, TEXT("Intro"), Active.Summary.Epoch, 0);
	}
}

APawn* AOWGGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	AOWGPlayerController* Player = CastChecked<AOWGPlayerController>(NewPlayer);
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	if (!Record.bHasStart)
	{
		Record.bHasStart = true;
		Record.Start = GetStartLocation(Record.Summary.Epoch);
	}

	FTransform Transform;
	if (Record.bHasLocation)
	{
		Transform = FTransform(FRotator(0.0, Record.Yaw, 0.0), Record.Location);
	}
	else
	{
		Transform = FTransform(Record.Start);
	}

	AOWGCharacter* Character = Cast<AOWGCharacter>(SpawnDefaultPawnAtTransform(NewPlayer, Transform));
	if (Character)
	{
		Character->SetIdentity(Record.Summary);
		Character->GetInventory()->SetStacks(Record.Inventory);
		Character->GetInventory()->SetEquipment(Record.Equipment);
		Character->GetVitals()->SetVitals(Record.Vitals);
		UpdateMoveSpeed(Character);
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
		Record.Equipment = Character->GetInventory()->GetEquipment();
		Record.Vitals = Character->GetVitals()->GetVitals();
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

void AOWGGameMode::SaveAll()
{
	if (!Database.IsOpen())
	{
		return;
	}
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		SavePlayer(*It);
	}
	SaveShips(/*bAll*/ true);
	Database.SaveWorldTime(GetWorldState()->GetWorldTime());
}

void AOWGGameMode::SaveWith(AOWGPlayerController* Player, TFunctionRef<bool()> SaveWorldChange)
{
	UpdateRecord(Player);
	const FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	if (!Database.Transaction([&] { return SaveWorldChange() && Database.SaveCharacter(Record); }))
	{
		UE_LOG(LogOWG, Error, TEXT("Aktion von %s konnte nicht gespeichert werden"), *Record.Summary.Name);
	}
}

AOWGCharacter* AOWGGameMode::GetActingCharacter(AOWGPlayerController* Player) const
{
	constexpr double ActionInterval = 0.15;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !Player->ActiveCharacter.IsSet() || Now < Player->NextActionTime)
	{
		return nullptr;
	}
	Player->NextActionTime = Now + ActionInterval;
	return Player->GetPawn<AOWGCharacter>();
}
