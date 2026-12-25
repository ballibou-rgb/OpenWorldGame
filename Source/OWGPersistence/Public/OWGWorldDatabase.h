#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "SQLiteDatabase.h"
#include "SQLitePreparedStatement.h"
#include "Templates/Function.h"

/**
 * Spielstand einer Server-Instanz, eine SQLite-Datei pro Welt.
 * Nur diese Klasse kennt SQL. Wer die Datenbank wechseln will, ersetzt nur sie.
 */
class OWGPERSISTENCE_API FOWGWorldDatabase
{
public:
	~FOWGWorldDatabase();

	bool Open(const FString& Path);
	void Close();
	bool IsOpen() const;

	bool LoadCharacters(const FString& Account, TArray<FOWGCharacterSummary>& Out);
	/** Findet nur Charaktere, die zu diesem Account gehoeren. */
	bool LoadCharacter(const FString& Account, const FGuid& Id, FOWGCharacterRecord& Out);
	bool IsNameTaken(const FString& Name);
	bool CreateCharacter(const FString& Account, const FOWGCharacterRecord& Record);
	bool SaveCharacter(const FOWGCharacterRecord& Record);

	/** Speichert Ernte und abgebauten Rohstoff gemeinsam, damit ein Absturz nichts verdoppelt. */
	bool SaveHarvest(const FOWGCharacterRecord& Record, const FString& NodeId, int64 DepletedAt);
	bool LoadDepletedNodes(TMap<FString, int64>& Out);
	bool DeleteDepletedNode(const FString& NodeId);

private:
	bool CreateSchema();
	bool Transaction(TFunctionRef<bool()> Body);
	bool WriteCharacter(const FOWGCharacterRecord& Record);
	bool WriteInventory(const FOWGCharacterRecord& Record);

	template <typename... ArgTypes>
	FSQLitePreparedStatement Prepare(const TCHAR* Sql, const ArgTypes&... Args);
	template <typename... ArgTypes>
	bool Run(const TCHAR* Sql, const ArgTypes&... Args);
	/** Ruft OnRow fuer jede Ergebniszeile auf. */
	bool ReadRows(FSQLitePreparedStatement& Statement, TFunctionRef<void()> OnRow);

	FSQLiteDatabase Database;
};
