#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "SQLiteDatabase.h"
#include "SQLitePreparedStatement.h"
#include "Templates/Function.h"

/** Ein Charakter und das Konto, zu dem er gehoert */
struct FOWGAccountEntry
{
	FString Account;
	FString Name;
	FGuid CharacterId;
};

struct FOWGPenaltyRecord
{
	FString Account;
	EOWGPenalty Kind = EOWGPenalty::Warning;
	FString Reason;
	int64 CreatedAt = 0;
	/** 0 = dauerhaft. Bei Verwarnung und Rauswurf ohne Bedeutung. */
	int64 EndsAt = 0;
};

/**
 * Spielstand einer Server-Instanz, eine SQLite-Datei pro Welt.
 * Nur diese Klasse kennt SQL. Wer die Datenbank wechseln will, ersetzt nur sie.
 */
class OWGPERSISTENCE_API FOWGWorldDatabase
{
public:
	// Beide in der .cpp, damit andere Module nicht gegen SQLiteCore linken muessen.
	FOWGWorldDatabase();
	~FOWGWorldDatabase();

	bool Open(const FString& Path);
	void Close();
	bool IsOpen() const;

	bool LoadCharacters(const FString& Account, TArray<FOWGCharacterSummary>& Out);
	/** Alle Charaktere der Welt, nach Namen sortiert */
	bool LoadAllCharacters(TArray<FOWGCharacterSummary>& Out);
	/** Findet nur Charaktere, die zu diesem Account gehoeren. */
	bool LoadCharacter(const FString& Account, const FGuid& Id, FOWGCharacterRecord& Out);
	bool IsNameTaken(const FString& Name);
	bool CreateCharacter(const FString& Account, const FOWGCharacterRecord& Record);
	bool SaveCharacter(const FOWGCharacterRecord& Record);

	bool SaveDepletedNode(const FString& NodeId, int64 DepletedAt);
	bool LoadDepletedNodes(TMap<FString, int64>& Out);
	bool DeleteDepletedNode(const FString& NodeId);

	bool SaveBuilding(const FOWGBuildingRecord& Record);
	bool LoadBuildings(TArray<FOWGBuildingRecord>& Out);
	bool DeleteBuilding(const FGuid& Id);

	bool SaveAnimal(const FOWGTamedAnimalRecord& Record);
	bool LoadAnimals(TArray<FOWGTamedAnimalRecord>& Out);
	bool DeleteAnimal(const FGuid& Id);

	bool SaveGroup(const FOWGGroup& Group);
	bool LoadGroups(TArray<FOWGGroup>& Out);
	/** Loescht auch alle Verhaeltnisse der Gruppe. */
	bool DeleteGroup(const FGuid& Id);
	/** Charakter -> Gruppe, auch fuer Spieler, die gerade offline sind */
	bool LoadMemberships(TMap<FGuid, FGuid>& Out);
	bool DeleteRelation(const FGuid& PartyA, const FGuid& PartyB);
	bool SaveRelation(const FOWGRelationEntry& Entry);
	bool LoadRelations(TArray<FOWGRelationEntry>& Out);

	/** Merkt eine Nachricht, bis der Charakter das naechste Mal ins Spiel kommt. */
	bool AddEvent(const FGuid& CharacterId, int64 HappenedAt, const FString& Message);
	/** Liefert alle gemerkten Nachrichten der Reihe nach und loescht sie. */
	bool TakeEvents(const FGuid& CharacterId, TArray<TPair<int64, FString>>& Out);

	bool SaveStaffRole(const FString& Account, int32 Role);
	bool LoadStaffRoles(TMap<FString, int32>& Out);
	/** Findet ein Konto ueber den Namen eines seiner Charaktere. */
	bool FindAccount(const FString& CharacterName, FOWGAccountEntry& Out);
	bool LoadAccounts(TArray<FOWGAccountEntry>& Out);
	bool AddPenalty(const FOWGPenaltyRecord& Record);
	/** Beendet alle laufenden Strafen dieser Art. */
	bool LiftPenalties(const FString& Account, EOWGPenalty Kind, int64 Now);
	/** Die laufende Strafe, die am laengsten dauert. false = keine */
	bool FindPenalty(const FString& Account, EOWGPenalty Kind, int64 Now, FOWGPenaltyRecord& Out);
	/** Alle Verwarnungen und alles, was noch laeuft */
	bool LoadCurrentPenalties(int64 Now, TArray<FOWGPenaltyRecord>& Out);
	bool AddStaffLog(int64 HappenedAt, const FString& Message);
	/** Neueste zuerst */
	bool LoadStaffLog(int32 Limit, TArray<TPair<int64, FString>>& Out);

	bool AddDig(const FOWGDig& Dig);
	/** In der Reihenfolge, in der gegraben wurde. Nur so entsteht wieder dasselbe Gelaende. */
	bool LoadDigs(TArray<FOWGDig>& Out);

	/** Side: Kacheln je Seite, siehe OWGBiomeMap::ComputeSide */
	bool SaveWorld(const FString& Code, int32 Side);
	/** Out bleibt leer, wenn die Welt noch nie erzeugt wurde. bOutFlat: aus einer aelteren Landschaft, Gebautes passt nicht mehr. */
	bool LoadWorld(FString& Out, int32& OutSide, bool& bOutFlat);
	/** Aera der Welt: 0 am Anfang, 1 nach dem ersten Prunkbau */
	bool SaveEra(int32 Era);
	int32 LoadEra();
	bool SaveWorldTime(double Seconds);
	bool LoadWorldTime(double& Out);

	/**
	 * Fasst mehrere Aenderungen zusammen: Entweder werden alle gespeichert oder keine.
	 * So kann ein Absturz nichts verdoppeln, etwa Holz im Inventar bei noch stehendem Baum. Darf verschachtelt werden.
	 */
	bool Transaction(TFunctionRef<bool()> Body);

private:
	bool CreateSchema();
	/** Hebt einen aelteren Spielstand auf den aktuellen Aufbau. Bestehende Daten bleiben erhalten. */
	bool UpgradeSchema(int32 FromVersion);
	bool UpgradeToVersion2();
	bool UpgradeToVersion3();
	bool UpgradeToVersion4();
	bool UpgradeToVersion5();
	bool UpgradeToVersion6();
	bool UpgradeToVersion7();
	bool UpgradeToVersion8();
	bool UpgradeToVersion9();
	bool UpgradeToVersion10();
	bool UpgradeToVersion11();
	bool UpgradeToVersion12();
	bool UpgradeToVersion13();
	bool UpgradeToVersion14();
	bool UpgradeToVersion15();
	bool UpgradeToVersion16();
	bool UpgradeToVersion17();
	bool UpgradeToVersion18();
	/** Erwartet die Spalten id, name, epoch, female, stage. */
	bool ReadSummaries(FSQLitePreparedStatement& Statement, TArray<FOWGCharacterSummary>& Out);
	/** Inventar, gelernte Rezepte und Aufgaben */
	bool WriteDetails(const FOWGCharacterRecord& Record);

	template <typename... ArgTypes>
	FSQLitePreparedStatement Prepare(const TCHAR* Sql, const ArgTypes&... Args);
	template <typename... ArgTypes>
	bool Run(const TCHAR* Sql, const ArgTypes&... Args);
	/** Ruft OnRow fuer jede Ergebniszeile auf. */
	bool ReadRows(FSQLitePreparedStatement& Statement, TFunctionRef<void()> OnRow);

	FSQLiteDatabase Database;
	int32 TransactionDepth = 0;
};
