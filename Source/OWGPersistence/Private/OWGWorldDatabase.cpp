#include "OWGWorldDatabase.h"

#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "OWGLog.h"

namespace
{
	constexpr int32 SchemaVersion = 19;
	/** Steht bei jeder neuen Welt. Erhoehen, wenn sich die Landschaft so aendert, dass alte Welten nicht mehr passen. */
	constexpr int32 TerrainVersion = 1;
	/** Angelegte Teile liegen in derselben Tabelle wie das Inventar, ab diesem Platz. */
	constexpr int32 EquipmentOffset = 1000;

	FGuid ReadGuid(const FSQLitePreparedStatement& Statement, int32 Column)
	{
		FString Text;
		FGuid Id;
		Statement.GetColumnValueByIndex(Column, Text);
		FGuid::Parse(Text, Id);
		return Id;
	}

	FName ReadName(const FSQLitePreparedStatement& Statement, int32 Column)
	{
		FString Text;
		Statement.GetColumnValueByIndex(Column, Text);
		return FName(*Text);
	}
	/** Namen mit Komma getrennt, None steht fuer einen leeren Platz */
	FString JoinNames(const TArray<FName>& Names)
	{
		FString Text;
		for (const FName Name : Names)
		{
			Text += (Text.IsEmpty() ? FString() : FString(TEXT(","))) + Name.ToString();
		}
		return Text;
	}

	TArray<FName> ReadNames(const FSQLitePreparedStatement& Statement, int32 Column)
	{
		FString Text;
		Statement.GetColumnValueByIndex(Column, Text);
		TArray<FString> Parts;
		Text.ParseIntoArray(Parts, TEXT(","));
		TArray<FName> Names;
		for (const FString& Part : Parts)
		{
			Names.Add(FName(*Part));
		}
		return Names;
	}


	int32 ReadInt(const FSQLitePreparedStatement& Statement, int32 Column)
	{
		int32 Value = 0;
		Statement.GetColumnValueByIndex(Column, Value);
		return Value;
	}

	int64 ReadInt64(const FSQLitePreparedStatement& Statement, int32 Column)
	{
		int64 Value = 0;
		Statement.GetColumnValueByIndex(Column, Value);
		return Value;
	}

	double ReadDouble(const FSQLitePreparedStatement& Statement, int32 Column)
	{
		double Value = 0.0;
		Statement.GetColumnValueByIndex(Column, Value);
		return Value;
	}

	FVector ReadVector(const FSQLitePreparedStatement& Statement, int32 FirstColumn)
	{
		return FVector(ReadDouble(Statement, FirstColumn), ReadDouble(Statement, FirstColumn + 1), ReadDouble(Statement, FirstColumn + 2));
	}
}

FOWGWorldDatabase::FOWGWorldDatabase() = default;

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
	if (TransactionDepth > 0)
	{
		// Schon in einer Transaktion: Die aeussere entscheidet ueber COMMIT oder ROLLBACK.
		return Body();
	}
	if (!Run(TEXT("BEGIN IMMEDIATE")))
	{
		return false;
	}
	++TransactionDepth;
	const bool bSucceeded = Body();
	--TransactionDepth;
	if (bSucceeded && Run(TEXT("COMMIT")))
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
	return Version == SchemaVersion || UpgradeSchema(Version);
}

bool FOWGWorldDatabase::UpgradeSchema(int32 FromVersion)
{
	return Transaction([&]
	{
		if (FromVersion < 1 && !CreateSchema())
		{
			return false;
		}
		if (FromVersion < 2 && !UpgradeToVersion2())
		{
			return false;
		}
		if (FromVersion < 3 && !UpgradeToVersion3())
		{
			return false;
		}
		if (FromVersion < 4 && !UpgradeToVersion4())
		{
			return false;
		}
		if (FromVersion < 5 && !UpgradeToVersion5())
		{
			return false;
		}
		if (FromVersion < 6 && !UpgradeToVersion6())
		{
			return false;
		}
		if (FromVersion < 7 && !UpgradeToVersion7())
		{
			return false;
		}
		if (FromVersion < 8 && !UpgradeToVersion8())
		{
			return false;
		}
		if (FromVersion < 9 && !UpgradeToVersion9())
		{
			return false;
		}
		if (FromVersion < 10 && !UpgradeToVersion10())
		{
			return false;
		}
		if (FromVersion < 11 && !UpgradeToVersion11())
		{
			return false;
		}
		if (FromVersion < 12 && !UpgradeToVersion12())
		{
			return false;
		}
		if (FromVersion < 13 && !UpgradeToVersion13())
		{
			return false;
		}
		if (FromVersion < 14 && !UpgradeToVersion14())
		{
			return false;
		}
		if (FromVersion < 15 && !UpgradeToVersion15())
		{
			return false;
		}
		if (FromVersion < 16 && !UpgradeToVersion16())
		{
			return false;
		}
		if (FromVersion < 17 && !UpgradeToVersion17())
		{
			return false;
		}
		if (FromVersion < 18 && !UpgradeToVersion18())
		{
			return false;
		}
		// Version 19: selbst gebaute Schiffe
		return Run(TEXT("ALTER TABLE building ADD COLUMN ship TEXT NOT NULL DEFAULT ''"))
			&& Run(TEXT("PRAGMA user_version = 19"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion18()
{
	return Transaction([this]
	{
		// Version 18: Schnellleiste
		return Run(TEXT("ALTER TABLE character ADD COLUMN hotbar TEXT NOT NULL DEFAULT ''"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN hotbar_offered TEXT NOT NULL DEFAULT ''"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion17()
{
	return Transaction([this]
	{
		// Version 17: Besonderheiten zahmer Tiere
		return Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN rank TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN build TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN coat TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN mark TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN shade INTEGER NOT NULL DEFAULT 128"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion16()
{
	return Transaction([this]
	{
		// Version 16: Schloesser, Rezeptrollen, Futter, Aera
		return Run(TEXT("ALTER TABLE building ADD COLUMN lock INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE building_item ADD COLUMN note TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE inventory ADD COLUMN note TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN fed_until INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE world_info ADD COLUMN era INTEGER NOT NULL DEFAULT 0"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion15()
{
	return Transaction([this]
	{
		// Version 15: Erfahrung
		return Run(TEXT("ALTER TABLE character ADD COLUMN experience INTEGER NOT NULL DEFAULT 0"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion14()
{
	return Transaction([this]
	{
		// Version 14: Epoche des Erbauers. Alte Bauteile bekommen die ihres Besitzers.
		return Run(TEXT("ALTER TABLE building ADD COLUMN style TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("UPDATE building SET style = COALESCE((SELECT epoch FROM character WHERE character.id = building.owner), 'None')"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion13()
{
	return Transaction([this]
	{
		// Version 13: Groesse der Welt in Kacheln je Seite
		return Run(TEXT("ALTER TABLE world_info ADD COLUMN side INTEGER NOT NULL DEFAULT 12"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion12()
{
	return Transaction([this]
	{
		// Version 12: Welten aus der Zeit vor der Landschaft haben 0, dort war der Boden flach.
		return Run(TEXT("ALTER TABLE world_info ADD COLUMN terrain INTEGER NOT NULL DEFAULT 0"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion11()
{
	return Transaction([this]
	{
		// Version 11: Arbeit in Geraeten
		return Run(TEXT("ALTER TABLE building ADD COLUMN job_recipe TEXT NOT NULL DEFAULT 'None'"))
			&& Run(TEXT("ALTER TABLE building ADD COLUMN job_count INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE building ADD COLUMN job_started_at INTEGER NOT NULL DEFAULT 0"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion10()
{
	return Transaction([this]
	{
		// Version 10: Rollen, Strafen und Protokoll der Moderation
		return Run(TEXT("CREATE TABLE staff (account TEXT PRIMARY KEY, role INTEGER NOT NULL)"))
			&& Run(TEXT("CREATE TABLE penalty (id INTEGER PRIMARY KEY, account TEXT NOT NULL, kind INTEGER NOT NULL, reason TEXT NOT NULL, created_at INTEGER NOT NULL, ends_at INTEGER NOT NULL, lifted_at INTEGER NOT NULL DEFAULT 0)"))
			&& Run(TEXT("CREATE INDEX penalty_account ON penalty (account, kind)"))
			&& Run(TEXT("CREATE TABLE staff_log (id INTEGER PRIMARY KEY, happened_at INTEGER NOT NULL, message TEXT NOT NULL)"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion9()
{
	return Transaction([this]
	{
		// Version 9: Fertigkeiten
		return Run(TEXT("CREATE TABLE skill (character_id TEXT NOT NULL REFERENCES character (id), skill TEXT NOT NULL, level REAL NOT NULL, PRIMARY KEY (character_id, skill))"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion8()
{
	return Transaction([this]
	{
		// Version 8: Abnutzung, Begleiter, Grabungen
		return Run(TEXT("ALTER TABLE inventory ADD COLUMN wear INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE building_item ADD COLUMN wear INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN following INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("CREATE TABLE dig (id INTEGER PRIMARY KEY, x INTEGER NOT NULL, y INTEGER NOT NULL, z INTEGER NOT NULL, radius INTEGER NOT NULL, fill INTEGER NOT NULL)"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion7()
{
	return Transaction([this]
	{
		// Version 7: Braende
		return Run(TEXT("ALTER TABLE building ADD COLUMN burning INTEGER NOT NULL DEFAULT 0"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion6()
{
	return Transaction([this]
	{
		// Version 6: Was ein Charakter schon kennt
		return Run(TEXT("CREATE TABLE known_item (character_id TEXT NOT NULL REFERENCES character (id), item TEXT NOT NULL, PRIMARY KEY (character_id, item))"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion5()
{
	return Transaction([this]
	{
		// Version 5: Startplatz, Bett, Grab und Karte
		return Run(TEXT("ALTER TABLE character ADD COLUMN has_start INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN start_x REAL NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN start_y REAL NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN start_z REAL NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN bed_id TEXT NOT NULL DEFAULT ''"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN grave_id TEXT NOT NULL DEFAULT ''"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN grave_x REAL NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN grave_y REAL NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN grave_z REAL NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE character ADD COLUMN explored TEXT NOT NULL DEFAULT ''"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion4()
{
	return Transaction([this]
	{
		// Version 4: Tiere werden aelter.
		return Run(TEXT("ALTER TABLE tamed_animal ADD COLUMN born_at INTEGER NOT NULL DEFAULT 0"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion3()
{
	return Transaction([this]
	{
		// Version 3: Weltcode. Rohstoffe stehen danach woanders, alte Merker gelten nicht mehr.
		return Run(TEXT("CREATE TABLE world_info (id INTEGER PRIMARY KEY CHECK (id = 1), code TEXT NOT NULL)"))
			&& Run(TEXT("DELETE FROM depleted_node"));
	});
}

bool FOWGWorldDatabase::UpgradeToVersion2()
{
	return Transaction([this]
	{
		// Version 2: Tueren, Fallen, Kriegsbeginn, Nachrichten
		return Run(TEXT("ALTER TABLE building ADD COLUMN open INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE building ADD COLUMN armed INTEGER NOT NULL DEFAULT 1"))
			&& Run(TEXT("ALTER TABLE relation ADD COLUMN war_starts_at INTEGER NOT NULL DEFAULT 0"))
			&& Run(TEXT("ALTER TABLE relation ADD COLUMN name_a TEXT NOT NULL DEFAULT ''"))
			&& Run(TEXT("ALTER TABLE relation ADD COLUMN name_b TEXT NOT NULL DEFAULT ''"))
			&& Run(TEXT("CREATE TABLE event_log (character_id TEXT NOT NULL, happened_at INTEGER NOT NULL, message TEXT NOT NULL)"))
			&& Run(TEXT("CREATE INDEX event_log_character ON event_log (character_id)"));
	});
}

// Aufbau von Version 1. Nie aendern, sondern in UpgradeSchema ergaenzen.
bool FOWGWorldDatabase::CreateSchema()
{
	return Transaction([this]
	{
		return Run(TEXT("CREATE TABLE character (id TEXT PRIMARY KEY, account TEXT NOT NULL, name TEXT NOT NULL UNIQUE COLLATE NOCASE, epoch TEXT NOT NULL, female INTEGER NOT NULL, stage INTEGER NOT NULL, has_location INTEGER NOT NULL, x REAL NOT NULL, y REAL NOT NULL, z REAL NOT NULL, yaw REAL NOT NULL, health REAL NOT NULL, food REAL NOT NULL, water REAL NOT NULL, stamina REAL NOT NULL, group_id TEXT NOT NULL)"))
			&& Run(TEXT("CREATE INDEX character_account ON character (account)"))
			&& Run(TEXT("CREATE TABLE inventory (character_id TEXT NOT NULL REFERENCES character (id), slot INTEGER NOT NULL, item TEXT NOT NULL, count INTEGER NOT NULL, spoil_in INTEGER NOT NULL, PRIMARY KEY (character_id, slot))"))
			&& Run(TEXT("CREATE TABLE learned_recipe (character_id TEXT NOT NULL REFERENCES character (id), recipe TEXT NOT NULL, PRIMARY KEY (character_id, recipe))"))
			&& Run(TEXT("CREATE TABLE quest_progress (character_id TEXT NOT NULL REFERENCES character (id), quest TEXT NOT NULL, count INTEGER NOT NULL, PRIMARY KEY (character_id, quest))"))
			&& Run(TEXT("CREATE TABLE depleted_node (id TEXT PRIMARY KEY, depleted_at INTEGER NOT NULL)"))
			&& Run(TEXT("CREATE TABLE building (id TEXT PRIMARY KEY, type TEXT NOT NULL, owner TEXT NOT NULL, x REAL NOT NULL, y REAL NOT NULL, z REAL NOT NULL, yaw REAL NOT NULL, health INTEGER NOT NULL, fuel_until INTEGER NOT NULL, crop TEXT NOT NULL, ripe_at INTEGER NOT NULL, fertilized INTEGER NOT NULL, watered INTEGER NOT NULL)"))
			&& Run(TEXT("CREATE TABLE building_item (building_id TEXT NOT NULL, slot INTEGER NOT NULL, item TEXT NOT NULL, count INTEGER NOT NULL, spoil_in INTEGER NOT NULL, PRIMARY KEY (building_id, slot))"))
			&& Run(TEXT("CREATE TABLE tamed_animal (id TEXT PRIMARY KEY, type TEXT NOT NULL, owner TEXT NOT NULL, x REAL NOT NULL, y REAL NOT NULL, z REAL NOT NULL, product_ready_at INTEGER NOT NULL)"))
			&& Run(TEXT("CREATE TABLE player_group (id TEXT PRIMARY KEY, name TEXT NOT NULL)"))
			&& Run(TEXT("CREATE TABLE relation (group_a TEXT NOT NULL, group_b TEXT NOT NULL, relation INTEGER NOT NULL, proposed_by TEXT NOT NULL, proposal INTEGER NOT NULL, PRIMARY KEY (group_a, group_b))"))
			&& Run(TEXT("CREATE TABLE world_time (id INTEGER PRIMARY KEY CHECK (id = 1), seconds REAL NOT NULL)"));
	});
}

// ---------------------------------------------------------------- Charaktere

bool FOWGWorldDatabase::LoadCharacters(const FString& Account, TArray<FOWGCharacterSummary>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT id, name, epoch, female, stage FROM character WHERE account = ?1 ORDER BY name"), Account);
	return ReadSummaries(Statement, Out);
}

bool FOWGWorldDatabase::LoadAllCharacters(TArray<FOWGCharacterSummary>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT id, name, epoch, female, stage FROM character ORDER BY name COLLATE NOCASE"));
	return ReadSummaries(Statement, Out);
}

bool FOWGWorldDatabase::ReadSummaries(FSQLitePreparedStatement& Statement, TArray<FOWGCharacterSummary>& Out)
{
	return ReadRows(Statement, [&]
	{
		FOWGCharacterSummary& Summary = Out.AddDefaulted_GetRef();
		Summary.Id = ReadGuid(Statement, 0);
		Statement.GetColumnValueByIndex(1, Summary.Name);
		Summary.Epoch = ReadName(Statement, 2);
		Summary.bFemale = ReadInt(Statement, 3) != 0;
		Summary.Stage = ReadInt(Statement, 4);
	});
}

bool FOWGWorldDatabase::LoadCharacter(const FString& Account, const FGuid& Id, FOWGCharacterRecord& Out)
{
	const FString IdText = Id.ToString();
	bool bFound = false;

	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT name, epoch, female, stage, has_location, x, y, z, yaw, health, food, water, stamina, group_id, has_start, start_x, start_y, start_z, bed_id, grave_id, grave_x, grave_y, grave_z, explored, experience, hotbar, hotbar_offered FROM character WHERE id = ?1 AND account = ?2"),
		IdText, Account);
	const bool bRead = ReadRows(Statement, [&]
	{
		bFound = true;
		Out.Summary.Id = Id;
		Statement.GetColumnValueByIndex(0, Out.Summary.Name);
		Out.Summary.Epoch = ReadName(Statement, 1);
		Out.Summary.bFemale = ReadInt(Statement, 2) != 0;
		Out.Summary.Stage = ReadInt(Statement, 3);
		Out.bHasLocation = ReadInt(Statement, 4) != 0;
		Out.Location = ReadVector(Statement, 5);
		Out.Yaw = ReadDouble(Statement, 8);
		Out.Vitals.Health = float(ReadDouble(Statement, 9));
		Out.Vitals.Food = float(ReadDouble(Statement, 10));
		Out.Vitals.Water = float(ReadDouble(Statement, 11));
		Out.Vitals.Stamina = float(ReadDouble(Statement, 12));
		Out.Group = ReadGuid(Statement, 13);
		Out.bHasStart = ReadInt(Statement, 14) != 0;
		Out.Start = ReadVector(Statement, 15);
		Out.Bed = ReadGuid(Statement, 18);
		Out.Grave = ReadGuid(Statement, 19);
		Out.GraveLocation = ReadVector(Statement, 20);
		FString Explored;
		Statement.GetColumnValueByIndex(23, Explored);
		Out.Explored.SetNumZeroed(Explored.Len() / 2);
		HexToBytes(Explored, Out.Explored.GetData());
		Out.Experience = ReadInt64(Statement, 24);
		Out.Hotbar = ReadNames(Statement, 25);
		Out.HotbarOffered = ReadNames(Statement, 26);
	});
	if (!bRead || !bFound)
	{
		return false;
	}

	FSQLitePreparedStatement Items = Prepare(
		TEXT("SELECT item, count, spoil_in, slot, wear, note FROM inventory WHERE character_id = ?1 ORDER BY slot"), IdText);
	FSQLitePreparedStatement Recipes = Prepare(
		TEXT("SELECT recipe FROM learned_recipe WHERE character_id = ?1"), IdText);
	FSQLitePreparedStatement Known = Prepare(
		TEXT("SELECT item FROM known_item WHERE character_id = ?1"), IdText);
	FSQLitePreparedStatement Quests = Prepare(
		TEXT("SELECT quest, count FROM quest_progress WHERE character_id = ?1"), IdText);
	FSQLitePreparedStatement Skills = Prepare(
		TEXT("SELECT skill, level FROM skill WHERE character_id = ?1"), IdText);
	return ReadRows(Items, [&]
		{
			const int32 Worn = ReadInt(Items, 3) - EquipmentOffset;
			if (Worn >= Out.Equipment.Num())
			{
				Out.Equipment.SetNum(Worn + 1);
			}
			FOWGItemStack& Stack = Worn >= 0 ? Out.Equipment[Worn] : Out.Inventory.AddDefaulted_GetRef();
			Stack.Item = ReadName(Items, 0);
			Stack.Count = ReadInt(Items, 1);
			Stack.SpoilIn = ReadInt(Items, 2);
			Stack.Wear = ReadInt(Items, 4);
			Stack.Note = ReadName(Items, 5);
		})
		&& ReadRows(Skills, [&]
		{
			FOWGSkill& Skill = Out.Skills.AddDefaulted_GetRef();
			Skill.Skill = ReadName(Skills, 0);
			Skill.Level = FMath::Clamp(float(ReadDouble(Skills, 1)), 0.f, 100.f);
		})
		&& ReadRows(Known, [&] { Out.KnownItems.Add(ReadName(Known, 0)); })
		&& ReadRows(Recipes, [&] { Out.LearnedRecipes.Add(ReadName(Recipes, 0)); })
		&& ReadRows(Quests, [&]
		{
			FOWGQuestProgress& Progress = Out.Quests.AddDefaulted_GetRef();
			Progress.Quest = ReadName(Quests, 0);
			Progress.Count = ReadInt(Quests, 1);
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
		return Run(TEXT("INSERT INTO character (id, account, name, epoch, female, stage, has_location, x, y, z, yaw, health, food, water, stamina, group_id) VALUES (?1, ?2, ?3, ?4, ?5, 1, 0, 0, 0, 0, 0, 100, 100, 100, 100, '')"),
				Summary.Id.ToString(), Account, Summary.Name, Summary.Epoch.ToString(), int32(Summary.bFemale))
			&& SaveCharacter(Record);
	});
}

bool FOWGWorldDatabase::SaveCharacter(const FOWGCharacterRecord& Record)
{
	return Transaction([&]
	{
		return Run(TEXT("UPDATE character SET stage = ?2, has_location = ?3, x = ?4, y = ?5, z = ?6, yaw = ?7, health = ?8, food = ?9, water = ?10, stamina = ?11, group_id = ?12, has_start = ?13, start_x = ?14, start_y = ?15, start_z = ?16, bed_id = ?17, grave_id = ?18, grave_x = ?19, grave_y = ?20, grave_z = ?21, explored = ?22, experience = ?23, hotbar = ?24, hotbar_offered = ?25 WHERE id = ?1"),
				Record.Summary.Id.ToString(), Record.Summary.Stage, int32(Record.bHasLocation),
				double(Record.Location.X), double(Record.Location.Y), double(Record.Location.Z), Record.Yaw,
				double(Record.Vitals.Health), double(Record.Vitals.Food), double(Record.Vitals.Water), double(Record.Vitals.Stamina),
				Record.Group.ToString(), int32(Record.bHasStart), double(Record.Start.X), double(Record.Start.Y), double(Record.Start.Z),
				Record.Bed.ToString(), Record.Grave.ToString(),
				double(Record.GraveLocation.X), double(Record.GraveLocation.Y), double(Record.GraveLocation.Z),
				BytesToHex(Record.Explored.GetData(), Record.Explored.Num()), Record.Experience,
				JoinNames(Record.Hotbar), JoinNames(Record.HotbarOffered))
			&& WriteDetails(Record);
	});
}

bool FOWGWorldDatabase::WriteDetails(const FOWGCharacterRecord& Record)
{
	const FString Id = Record.Summary.Id.ToString();
	if (!Run(TEXT("DELETE FROM inventory WHERE character_id = ?1"), Id))
	{
		return false;
	}
	auto WriteStack = [&](int32 Slot, const FOWGItemStack& Stack)
	{
		return Run(TEXT("INSERT INTO inventory (character_id, slot, item, count, spoil_in, wear, note) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)"),
			Id, Slot, Stack.Item.ToString(), Stack.Count, Stack.SpoilIn, Stack.Wear, Stack.Note.ToString());
	};
	for (int32 Slot = 0; Slot < Record.Inventory.Num(); ++Slot)
	{
		if (!WriteStack(Slot, Record.Inventory[Slot]))
		{
			return false;
		}
	}
	for (int32 Slot = 0; Slot < Record.Equipment.Num(); ++Slot)
	{
		if (Record.Equipment[Slot].Count > 0 && !WriteStack(EquipmentOffset + Slot, Record.Equipment[Slot]))
		{
			return false;
		}
	}
	// Rezepte und Aufgaben werden nie weniger, Einfuegen oder Ersetzen genuegt.
	for (const FName Item : Record.KnownItems)
	{
		if (!Run(TEXT("INSERT OR IGNORE INTO known_item (character_id, item) VALUES (?1, ?2)"), Id, Item.ToString()))
		{
			return false;
		}
	}
	for (const FName Recipe : Record.LearnedRecipes)
	{
		if (!Run(TEXT("INSERT OR IGNORE INTO learned_recipe (character_id, recipe) VALUES (?1, ?2)"), Id, Recipe.ToString()))
		{
			return false;
		}
	}
	for (const FOWGQuestProgress& Progress : Record.Quests)
	{
		if (!Run(TEXT("INSERT OR REPLACE INTO quest_progress (character_id, quest, count) VALUES (?1, ?2, ?3)"),
			Id, Progress.Quest.ToString(), Progress.Count))
		{
			return false;
		}
	}
	for (const FOWGSkill& Skill : Record.Skills)
	{
		if (!Run(TEXT("INSERT OR REPLACE INTO skill (character_id, skill, level) VALUES (?1, ?2, ?3)"), Id, Skill.Skill.ToString(), double(Skill.Level)))
		{
			return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------- Welt

bool FOWGWorldDatabase::SaveDepletedNode(const FString& NodeId, int64 DepletedAt)
{
	return Run(TEXT("INSERT OR REPLACE INTO depleted_node (id, depleted_at) VALUES (?1, ?2)"), NodeId, DepletedAt);
}

bool FOWGWorldDatabase::LoadDepletedNodes(TMap<FString, int64>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT id, depleted_at FROM depleted_node"));
	return ReadRows(Statement, [&]
	{
		FString Id;
		Statement.GetColumnValueByIndex(0, Id);
		Out.Add(Id, ReadInt64(Statement, 1));
	});
}

bool FOWGWorldDatabase::DeleteDepletedNode(const FString& NodeId)
{
	return Run(TEXT("DELETE FROM depleted_node WHERE id = ?1"), NodeId);
}

bool FOWGWorldDatabase::SaveBuilding(const FOWGBuildingRecord& Record)
{
	return Transaction([&]
	{
		if (!Run(TEXT("INSERT OR REPLACE INTO building (id, type, owner, x, y, z, yaw, health, fuel_until, crop, ripe_at, fertilized, watered, open, armed, burning, job_recipe, job_count, job_started_at, style, lock, ship) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22)"),
				Record.Id.ToString(), Record.Type.ToString(), Record.Owner.ToString(),
				double(Record.Location.X), double(Record.Location.Y), double(Record.Location.Z), double(Record.Yaw),
				Record.Health, Record.FuelUntil, Record.Crop.ToString(), Record.RipeAt, int32(Record.bFertilized), int32(Record.bWatered),
				int32(Record.bOpen), int32(Record.bArmed), int32(Record.bBurning),
				Record.JobRecipe.ToString(), Record.JobCount, Record.JobStartedAt, Record.Style.ToString(), Record.Lock, Record.Ship.ToString())
			|| !Run(TEXT("DELETE FROM building_item WHERE building_id = ?1"), Record.Id.ToString()))
		{
			return false;
		}
		for (int32 Slot = 0; Slot < Record.Contents.Num(); ++Slot)
		{
			const FOWGItemStack& Stack = Record.Contents[Slot];
			if (!Run(TEXT("INSERT INTO building_item (building_id, slot, item, count, spoil_in, wear, note) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)"),
				Record.Id.ToString(), Slot, Stack.Item.ToString(), Stack.Count, Stack.SpoilIn, Stack.Wear, Stack.Note.ToString()))
			{
				return false;
			}
		}
		return true;
	});
}

bool FOWGWorldDatabase::LoadBuildings(TArray<FOWGBuildingRecord>& Out)
{
	TMap<FGuid, TArray<FOWGItemStack>> Contents;
	FSQLitePreparedStatement Items = Prepare(
		TEXT("SELECT building_id, item, count, spoil_in, wear, note FROM building_item ORDER BY building_id, slot"));
	if (!ReadRows(Items, [&]
		{
			FOWGItemStack& Stack = Contents.FindOrAdd(ReadGuid(Items, 0)).AddDefaulted_GetRef();
			Stack.Item = ReadName(Items, 1);
			Stack.Count = ReadInt(Items, 2);
			Stack.SpoilIn = ReadInt(Items, 3);
			Stack.Wear = ReadInt(Items, 4);
			Stack.Note = ReadName(Items, 5);
		}))
	{
		return false;
	}

	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT id, type, owner, x, y, z, yaw, health, fuel_until, crop, ripe_at, fertilized, watered, open, armed, burning, job_recipe, job_count, job_started_at, style, lock, ship FROM building"));
	return ReadRows(Statement, [&]
	{
		FOWGBuildingRecord& Record = Out.AddDefaulted_GetRef();
		Record.Id = ReadGuid(Statement, 0);
		Record.Type = ReadName(Statement, 1);
		Record.Owner = ReadGuid(Statement, 2);
		Record.Location = ReadVector(Statement, 3);
		Record.Yaw = float(ReadDouble(Statement, 6));
		Record.Health = ReadInt(Statement, 7);
		Record.FuelUntil = ReadInt64(Statement, 8);
		Record.Crop = ReadName(Statement, 9);
		Record.RipeAt = ReadInt64(Statement, 10);
		Record.bFertilized = ReadInt(Statement, 11) != 0;
		Record.bWatered = ReadInt(Statement, 12) != 0;
		Record.bOpen = ReadInt(Statement, 13) != 0;
		Record.bArmed = ReadInt(Statement, 14) != 0;
		Record.bBurning = ReadInt(Statement, 15) != 0;
		Record.JobRecipe = ReadName(Statement, 16);
		Record.JobCount = ReadInt(Statement, 17);
		Record.JobStartedAt = ReadInt64(Statement, 18);
		Record.Style = ReadName(Statement, 19);
		Record.Lock = ReadInt(Statement, 20);
		Record.Ship = ReadGuid(Statement, 21);
		if (TArray<FOWGItemStack>* Stacks = Contents.Find(Record.Id))
		{
			Record.Contents = MoveTemp(*Stacks);
		}
	});
}

bool FOWGWorldDatabase::DeleteBuilding(const FGuid& Id)
{
	return Transaction([&]
	{
		return Run(TEXT("DELETE FROM building_item WHERE building_id = ?1"), Id.ToString())
			&& Run(TEXT("DELETE FROM building WHERE id = ?1"), Id.ToString());
	});
}

bool FOWGWorldDatabase::SaveAnimal(const FOWGTamedAnimalRecord& Record)
{
	return Run(TEXT("INSERT OR REPLACE INTO tamed_animal (id, type, owner, x, y, z, product_ready_at, born_at, following, fed_until, rank, build, coat, mark, shade) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15)"),
		Record.Id.ToString(), Record.Type.ToString(), Record.Owner.ToString(),
		double(Record.Location.X), double(Record.Location.Y), double(Record.Location.Z), Record.ProductReadyAt, Record.BornAt, int32(Record.bFollowing), Record.FedUntil,
		Record.Traits.Rank.ToString(), Record.Traits.Build.ToString(), Record.Traits.Coat.ToString(), Record.Traits.Mark.ToString(), int32(Record.Traits.Shade));
}

bool FOWGWorldDatabase::LoadAnimals(TArray<FOWGTamedAnimalRecord>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT id, type, owner, x, y, z, product_ready_at, born_at, following, fed_until, rank, build, coat, mark, shade FROM tamed_animal"));
	return ReadRows(Statement, [&]
	{
		FOWGTamedAnimalRecord& Record = Out.AddDefaulted_GetRef();
		Record.Id = ReadGuid(Statement, 0);
		Record.Type = ReadName(Statement, 1);
		Record.Owner = ReadGuid(Statement, 2);
		Record.Location = ReadVector(Statement, 3);
		Record.ProductReadyAt = ReadInt64(Statement, 6);
		Record.BornAt = ReadInt64(Statement, 7);
		Record.bFollowing = ReadInt(Statement, 8) != 0;
		Record.FedUntil = ReadInt64(Statement, 9);
		Record.Traits.Rank = ReadName(Statement, 10);
		Record.Traits.Build = ReadName(Statement, 11);
		Record.Traits.Coat = ReadName(Statement, 12);
		Record.Traits.Mark = ReadName(Statement, 13);
		Record.Traits.Shade = uint8(ReadInt(Statement, 14));
	});
}

bool FOWGWorldDatabase::DeleteAnimal(const FGuid& Id)
{
	return Run(TEXT("DELETE FROM tamed_animal WHERE id = ?1"), Id.ToString());
}

bool FOWGWorldDatabase::AddDig(const FOWGDig& Dig)
{
	return Run(TEXT("INSERT INTO dig (x, y, z, radius, fill) VALUES (?1, ?2, ?3, ?4, ?5)"),
		int32(Dig.X), int32(Dig.Y), int32(Dig.Z), int32(Dig.Radius), int32(Dig.bFill));
}

bool FOWGWorldDatabase::LoadDigs(TArray<FOWGDig>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT x, y, z, radius, fill FROM dig ORDER BY id"));
	return ReadRows(Statement, [&]
	{
		FOWGDig& Dig = Out.AddDefaulted_GetRef();
		Dig.X = int16(ReadInt(Statement, 0));
		Dig.Y = int16(ReadInt(Statement, 1));
		Dig.Z = int16(ReadInt(Statement, 2));
		Dig.Radius = uint8(ReadInt(Statement, 3));
		Dig.bFill = ReadInt(Statement, 4) != 0;
	});
}

bool FOWGWorldDatabase::SaveWorld(const FString& Code, int32 Side)
{
	return Run(TEXT("INSERT OR REPLACE INTO world_info (id, code, terrain, side) VALUES (1, ?1, ?2, ?3)"), Code, TerrainVersion, Side);
}

bool FOWGWorldDatabase::LoadWorld(FString& Out, int32& OutSide, bool& bOutFlat)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT code, terrain, side FROM world_info"));
	bOutFlat = false;
	return ReadRows(Statement, [&]
	{
		Statement.GetColumnValueByIndex(0, Out);
		bOutFlat = ReadInt(Statement, 1) != TerrainVersion;
		OutSide = ReadInt(Statement, 2);
	});
}

bool FOWGWorldDatabase::SaveEra(int32 Era)
{
	return Run(TEXT("UPDATE world_info SET era = ?1"), Era);
}

int32 FOWGWorldDatabase::LoadEra()
{
	int32 Era = 0;
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT era FROM world_info"));
	ReadRows(Statement, [&] { Era = ReadInt(Statement, 0); });
	return Era;
}

bool FOWGWorldDatabase::SaveWorldTime(double Seconds)
{
	return Run(TEXT("INSERT OR REPLACE INTO world_time (id, seconds) VALUES (1, ?1)"), Seconds);
}

bool FOWGWorldDatabase::LoadWorldTime(double& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT seconds FROM world_time"));
	return ReadRows(Statement, [&] { Out = ReadDouble(Statement, 0); });
}

// ---------------------------------------------------------------- Gruppen

bool FOWGWorldDatabase::SaveGroup(const FOWGGroup& Group)
{
	return Run(TEXT("INSERT OR REPLACE INTO player_group (id, name) VALUES (?1, ?2)"), Group.Id.ToString(), Group.Name);
}

bool FOWGWorldDatabase::LoadGroups(TArray<FOWGGroup>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT id, name FROM player_group"));
	return ReadRows(Statement, [&]
	{
		FOWGGroup& Group = Out.AddDefaulted_GetRef();
		Group.Id = ReadGuid(Statement, 0);
		Statement.GetColumnValueByIndex(1, Group.Name);
	});
}

bool FOWGWorldDatabase::DeleteGroup(const FGuid& Id)
{
	return Transaction([&]
	{
		return Run(TEXT("DELETE FROM relation WHERE group_a = ?1 OR group_b = ?1"), Id.ToString())
			&& Run(TEXT("DELETE FROM player_group WHERE id = ?1"), Id.ToString());
	});
}

bool FOWGWorldDatabase::LoadMemberships(TMap<FGuid, FGuid>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT id, group_id FROM character"));
	return ReadRows(Statement, [&]
	{
		const FGuid Group = ReadGuid(Statement, 1);
		if (Group.IsValid())
		{
			Out.Add(ReadGuid(Statement, 0), Group);
		}
	});
}

bool FOWGWorldDatabase::DeleteRelation(const FGuid& PartyA, const FGuid& PartyB)
{
	return Run(TEXT("DELETE FROM relation WHERE group_a = ?1 AND group_b = ?2"), PartyA.ToString(), PartyB.ToString());
}

bool FOWGWorldDatabase::AddEvent(const FGuid& CharacterId, int64 HappenedAt, const FString& Message)
{
	return Run(TEXT("INSERT INTO event_log (character_id, happened_at, message) VALUES (?1, ?2, ?3)"),
		CharacterId.ToString(), HappenedAt, Message);
}

bool FOWGWorldDatabase::TakeEvents(const FGuid& CharacterId, TArray<TPair<int64, FString>>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT happened_at, message FROM event_log WHERE character_id = ?1 ORDER BY happened_at, rowid"), CharacterId.ToString());
	return ReadRows(Statement, [&]
	{
		TPair<int64, FString>& Event = Out.AddDefaulted_GetRef();
		Event.Key = ReadInt64(Statement, 0);
		Statement.GetColumnValueByIndex(1, Event.Value);
	})
		&& Run(TEXT("DELETE FROM event_log WHERE character_id = ?1"), CharacterId.ToString());
}

// ---------------------------------------------------------------- Moderation

bool FOWGWorldDatabase::SaveStaffRole(const FString& Account, int32 Role)
{
	return Run(TEXT("INSERT OR REPLACE INTO staff (account, role) VALUES (?1, ?2)"), Account, Role);
}

bool FOWGWorldDatabase::LoadStaffRoles(TMap<FString, int32>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT account, role FROM staff"));
	return ReadRows(Statement, [&]
	{
		FString Account;
		Statement.GetColumnValueByIndex(0, Account);
		Out.Add(Account, ReadInt(Statement, 1));
	});
}

bool FOWGWorldDatabase::FindAccount(const FString& CharacterName, FOWGAccountEntry& Out)
{
	bool bFound = false;
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT account, name, id FROM character WHERE name = ?1 COLLATE NOCASE"), CharacterName);
	return ReadRows(Statement, [&]
	{
		bFound = true;
		Statement.GetColumnValueByIndex(0, Out.Account);
		Statement.GetColumnValueByIndex(1, Out.Name);
		Out.CharacterId = ReadGuid(Statement, 2);
	}) && bFound;
}

bool FOWGWorldDatabase::LoadAccounts(TArray<FOWGAccountEntry>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT account, name, id FROM character ORDER BY name COLLATE NOCASE"));
	return ReadRows(Statement, [&]
	{
		FOWGAccountEntry& Entry = Out.AddDefaulted_GetRef();
		Statement.GetColumnValueByIndex(0, Entry.Account);
		Statement.GetColumnValueByIndex(1, Entry.Name);
		Entry.CharacterId = ReadGuid(Statement, 2);
	});
}

bool FOWGWorldDatabase::AddPenalty(const FOWGPenaltyRecord& Record)
{
	return Run(TEXT("INSERT INTO penalty (account, kind, reason, created_at, ends_at) VALUES (?1, ?2, ?3, ?4, ?5)"),
		Record.Account, int32(Record.Kind), Record.Reason, Record.CreatedAt, Record.EndsAt);
}

bool FOWGWorldDatabase::LiftPenalties(const FString& Account, EOWGPenalty Kind, int64 Now)
{
	return Run(TEXT("UPDATE penalty SET lifted_at = ?3 WHERE account = ?1 AND kind = ?2 AND lifted_at = 0"), Account, int32(Kind), Now);
}

bool FOWGWorldDatabase::FindPenalty(const FString& Account, EOWGPenalty Kind, int64 Now, FOWGPenaltyRecord& Out)
{
	bool bFound = false;
	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT reason, created_at, ends_at FROM penalty WHERE account = ?1 AND kind = ?2 AND lifted_at = 0 AND (ends_at = 0 OR ends_at > ?3) ORDER BY ends_at = 0 DESC, ends_at DESC LIMIT 1"),
		Account, int32(Kind), Now);
	return ReadRows(Statement, [&]
	{
		bFound = true;
		Out.Account = Account;
		Out.Kind = Kind;
		Statement.GetColumnValueByIndex(0, Out.Reason);
		Out.CreatedAt = ReadInt64(Statement, 1);
		Out.EndsAt = ReadInt64(Statement, 2);
	}) && bFound;
}

bool FOWGWorldDatabase::LoadCurrentPenalties(int64 Now, TArray<FOWGPenaltyRecord>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(
		TEXT("SELECT account, kind, reason, created_at, ends_at FROM penalty WHERE lifted_at = 0 AND kind <> ?2 AND (ends_at = 0 OR ends_at > ?1)"),
		Now, int32(EOWGPenalty::Kick));
	return ReadRows(Statement, [&]
	{
		FOWGPenaltyRecord& Record = Out.AddDefaulted_GetRef();
		Statement.GetColumnValueByIndex(0, Record.Account);
		Record.Kind = EOWGPenalty(ReadInt(Statement, 1));
		Statement.GetColumnValueByIndex(2, Record.Reason);
		Record.CreatedAt = ReadInt64(Statement, 3);
		Record.EndsAt = ReadInt64(Statement, 4);
	});
}

bool FOWGWorldDatabase::AddStaffLog(int64 HappenedAt, const FString& Message)
{
	return Run(TEXT("INSERT INTO staff_log (happened_at, message) VALUES (?1, ?2)"), HappenedAt, Message);
}

bool FOWGWorldDatabase::LoadStaffLog(int32 Limit, TArray<TPair<int64, FString>>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT happened_at, message FROM staff_log ORDER BY id DESC LIMIT ?1"), Limit);
	return ReadRows(Statement, [&]
	{
		TPair<int64, FString>& Line = Out.AddDefaulted_GetRef();
		Line.Key = ReadInt64(Statement, 0);
		Statement.GetColumnValueByIndex(1, Line.Value);
	});
}

// ---------------------------------------------------------------- Diplomatie

bool FOWGWorldDatabase::SaveRelation(const FOWGRelationEntry& Entry)
{
	return Run(TEXT("INSERT OR REPLACE INTO relation (group_a, group_b, relation, proposed_by, proposal, war_starts_at, name_a, name_b) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)"),
		Entry.PartyA.ToString(), Entry.PartyB.ToString(), int32(Entry.Relation), Entry.ProposedBy.ToString(), int32(Entry.Proposal),
		Entry.WarStartsAt, Entry.NameA, Entry.NameB);
}

bool FOWGWorldDatabase::LoadRelations(TArray<FOWGRelationEntry>& Out)
{
	FSQLitePreparedStatement Statement = Prepare(TEXT("SELECT group_a, group_b, relation, proposed_by, proposal, war_starts_at, name_a, name_b FROM relation"));
	return ReadRows(Statement, [&]
	{
		FOWGRelationEntry& Entry = Out.AddDefaulted_GetRef();
		Entry.PartyA = ReadGuid(Statement, 0);
		Entry.PartyB = ReadGuid(Statement, 1);
		Entry.Relation = EOWGRelation(ReadInt(Statement, 2));
		Entry.ProposedBy = ReadGuid(Statement, 3);
		Entry.Proposal = EOWGRelation(ReadInt(Statement, 4));
		Entry.WarStartsAt = ReadInt64(Statement, 5);
		Statement.GetColumnValueByIndex(6, Entry.NameA);
		Statement.GetColumnValueByIndex(7, Entry.NameB);
	});
}
