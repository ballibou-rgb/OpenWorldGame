#include "OWGWorldDatabase.h"

#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "OWGLog.h"

namespace
{
	constexpr int32 SchemaVersion = 1;
}

FOWGWorldDatabase::~FOWGWorldDatabase()
{
	Close();
}

bool FOWGWorldDatabase::IsOpen() const
{
	return Database.IsValid();
}

void FOWGWorldDatabase::Close()
{
	if (IsOpen() && !Database.Close())
	{
		UE_LOG(LogOWG, Error, TEXT("Datenbank schliessen: %s"), *Database.GetLastError());
	}
}

template <typename... ArgTypes>
FSQLitePreparedStatement FOWGWorldDatabase::Prepare(const TCHAR* Sql, const ArgTypes&... Args)
{
	FSQLitePreparedStatement Statement(Database, Sql);
	[[maybe_unused]] int32 Index = 0;
	if (!Statement.IsValid() || !(Statement.SetBindingValueByIndex(++Index, Args) && ...))
	{
		UE_LOG(LogOWG, Error, TEXT("SQL vorbereiten: %s (%s)"), *Database.GetLastError(), Sql);
	}
	return Statement;
}

template <typename... ArgTypes>
bool FOWGWorldDatabase::Run(const TCHAR* Sql, const ArgTypes&... Args)
{
	FSQLitePreparedStatement Statement = Prepare(Sql, Args...);
	return ReadRows(Statement, [] {});
}

bool FOWGWorldDatabase::ReadRows(FSQLitePreparedStatement& Statement, TFunctionRef<void()> OnRow)
{
	if (!Statement.IsValid())
	{
		return false;
	}

	ESQLitePreparedStatementStepResult Result = Statement.Step();
	while (Result == ESQLitePreparedStatementStepResult::Row)
	{
		OnRow();
		Result = Statement.Step();
	}
	if (Result != ESQLitePreparedStatementStepResult::Done)
	{
		UE_LOG(LogOWG, Error, TEXT("SQL ausfuehren: %s"), *Database.GetLastError());
		return false;
	}
	return true;
}

bool FOWGWorldDatabase::Transaction(TFunctionRef<bool()> Body)
{
	if (!Run(TEXT("BEGIN IMMEDIATE")))
	{
		return false;
	}
	if (Body() && Run(TEXT("COMMIT")))
	{
		return true;
	}
	Run(TEXT("ROLLBACK"));
	return false;
}

bool FOWGWorldDatabase::Open(const FString& Path)
{
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);
	if (!Database.Open(*Path, ESQLiteDatabaseOpenMode::ReadWriteCreate))
	{
		UE_LOG(LogOWG, Error, TEXT("Datenbank %s laesst sich nicht oeffnen: %s"), *Path, *Database.GetLastError());
		return false;
	}

	int32 Version = 0;
	Database.GetUserVersion(Version);
	if (Version > SchemaVersion)
	{
		UE_LOG(LogOWG, Error, TEXT("Datenbank %s stammt von einem neueren Server (Schema %d)"), *Path, Version);
		return false;
	}
	return Version == SchemaVersion || CreateSchema();
}

bool FOWGWorldDatabase::CreateSchema()
{
	return Transaction([this]
	{
		return Run(TEXT("CREATE TABLE character (id TEXT PRIMARY KEY, account TEXT NOT NULL, name TEXT NOT NULL UNIQUE COLLATE NOCASE, epoch TEXT NOT NULL, female INTEGER NOT NULL, stage INTEGER NOT NULL, has_location INTEGER NOT NULL, x REAL NOT NULL, y REAL NOT NULL, z REAL NOT NULL, yaw REAL NOT NULL)"))
			&& Run(TEXT("CREATE INDEX character_account ON character (account)"))
			&& Run(TEXT("CREATE TABLE inventory (character_id TEXT NOT NULL REFERENCES character (id), slot INTEGER NOT NULL, item TEXT NOT NULL, count INTEGER NOT NULL, PRIMARY KEY (character_id, slot))"))
			&& Run(TEXT("CREATE TABLE depleted_node (id TEXT PRIMARY KEY, depleted_at INTEGER NOT NULL)"))
			&& Run(TEXT("PRAGMA user_version = 1"));
	});
}

bool FOWGWorldDatabase::LoadCharacters(const FString& Account, TArray<FOWGCharacterSummary>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT id, name, epoch, female, stage FROM character WHERE account = ?1 ORDER BY name"), Account);
	return ReadRows(Statement, [&]
	{
		FString Id, Epoch;
		int32 Female = 0;
		FOWGCharacterSummary& Summary = Out.AddDefaulted_GetRef();
		Statement.GetColumnValueByIndex(0, Id);
		Statement.GetColumnValueByIndex(1, Summary.Name);
		Statement.GetColumnValueByIndex(2, Epoch);
		Statement.GetColumnValueByIndex(3, Female);
		Statement.GetColumnValueByIndex(4, Summary.Stage);
		FGuid::Parse(Id, Summary.Id);
		Summary.Epoch = FName(*Epoch);
		Summary.bFemale = Female != 0;
	});
}

bool FOWGWorldDatabase::LoadCharacter(const FString& Account, const FGuid& Id, FOWGCharacterRecord& Out)
{
	const FString IdText = Id.ToString();
	bool bFound = false;

	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT name, epoch, female, stage, has_location, x, y, z, yaw FROM character WHERE id = ?1 AND account = ?2"),
		IdText, Account);
	const bool bRead = ReadRows(Statement, [&]
	{
		bFound = true;
		FString Epoch;
		int32 Female = 0;
		int32 HasLocation = 0;
		Out.Summary.Id = Id;
		Statement.GetColumnValueByIndex(0, Out.Summary.Name);
		Statement.GetColumnValueByIndex(1, Epoch);
		Statement.GetColumnValueByIndex(2, Female);
		Statement.GetColumnValueByIndex(3, Out.Summary.Stage);
		Statement.GetColumnValueByIndex(4, HasLocation);
		Statement.GetColumnValueByIndex(5, Out.Location.X);
		Statement.GetColumnValueByIndex(6, Out.Location.Y);
		Statement.GetColumnValueByIndex(7, Out.Location.Z);
		Statement.GetColumnValueByIndex(8, Out.Yaw);
		Out.Summary.Epoch = FName(*Epoch);
		Out.Summary.bFemale = Female != 0;
		Out.bHasLocation = HasLocation != 0;
	});
	if (!bRead || !bFound)
	{
		return false;
	}

	FSQLitePreparedStatement Items = Prepare(
		TEXT("SELECT item, count FROM inventory WHERE character_id = ?1 ORDER BY slot"), IdText);
	return ReadRows(Items, [&]
	{
		FString Item;
		FOWGItemStack& Stack = Out.Inventory.AddDefaulted_GetRef();
		Items.GetColumnValueByIndex(0, Item);
		Items.GetColumnValueByIndex(1, Stack.Count);
		Stack.Item = FName(*Item);
	});
}

bool FOWGWorldDatabase::IsNameTaken(const FString& Name)
{
	bool bTaken = false;
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT 1 FROM character WHERE name = ?1"), Name);
	return !ReadRows(Statement, [&] { bTaken = true; }) || bTaken;
}

bool FOWGWorldDatabase::CreateCharacter(const FString& Account, const FOWGCharacterRecord& Record)
{
	return Transaction([&]
	{
		const FOWGCharacterSummary& Summary = Record.Summary;
		return Run(TEXT("INSERT INTO character (id, account, name, epoch, female, stage, has_location, x, y, z, yaw) VALUES (?1, ?2, ?3, ?4, ?5, ?6, 0, 0, 0, 0, 0)"),
				Summary.Id.ToString(), Account, Summary.Name, Summary.Epoch.ToString(), int32(Summary.bFemale), Summary.Stage)
			&& WriteInventory(Record);
	});
}

bool FOWGWorldDatabase::WriteCharacter(const FOWGCharacterRecord& Record)
{
	return Run(TEXT("UPDATE character SET stage = ?2, has_location = ?3, x = ?4, y = ?5, z = ?6, yaw = ?7 WHERE id = ?1"),
			Record.Summary.Id.ToString(), Record.Summary.Stage, int32(Record.bHasLocation),
			double(Record.Location.X), double(Record.Location.Y), double(Record.Location.Z), Record.Yaw)
		&& WriteInventory(Record);
}

bool FOWGWorldDatabase::WriteInventory(const FOWGCharacterRecord& Record)
{
	const FString Id = Record.Summary.Id.ToString();
	if (!Run(TEXT("DELETE FROM inventory WHERE character_id = ?1"), Id))
	{
		return false;
	}
	for (int32 Slot = 0; Slot < Record.Inventory.Num(); ++Slot)
	{
		const FOWGItemStack& Stack = Record.Inventory[Slot];
		if (!Run(TEXT("INSERT INTO inventory (character_id, slot, item, count) VALUES (?1, ?2, ?3, ?4)"),
			Id, Slot, Stack.Item.ToString(), Stack.Count))
		{
			return false;
		}
	}
	return true;
}

bool FOWGWorldDatabase::SaveCharacter(const FOWGCharacterRecord& Record)
{
	return Transaction([&] { return WriteCharacter(Record); });
}

bool FOWGWorldDatabase::SaveHarvest(const FOWGCharacterRecord& Record, const FString& NodeId, int64 DepletedAt)
{
	return Transaction([&]
	{
		return WriteCharacter(Record)
			&& Run(TEXT("INSERT OR REPLACE INTO depleted_node (id, depleted_at) VALUES (?1, ?2)"), NodeId, DepletedAt);
	});
}

bool FOWGWorldDatabase::LoadDepletedNodes(TMap<FString, int64>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT id, depleted_at FROM depleted_node"));
	return ReadRows(Statement, [&]
	{
		FString Id;
		int64 DepletedAt = 0;
		Statement.GetColumnValueByIndex(0, Id);
		Statement.GetColumnValueByIndex(1, DepletedAt);
		Out.Add(Id, DepletedAt);
	});
}

bool FOWGWorldDatabase::DeleteDepletedNode(const FString& NodeId)
{
	return Run(TEXT("DELETE FROM depleted_node WHERE id = ?1"), NodeId);
}
