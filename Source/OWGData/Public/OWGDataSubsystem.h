#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Subsystems/EngineSubsystem.h"
#include "OWGDataSubsystem.generated.h"

/** Laedt beim Start alle Spieldaten aus Content/OWG/Data, auf Server und Client identisch. */
UCLASS()
class OWGDATA_API UOWGDataSubsystem : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	static const UOWGDataSubsystem& Get();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** false, wenn eine Datei fehlt oder fehlerhaft ist. Der Grund steht im Log. */
	bool AreTablesValid() const { return bDataValid; }

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Biomes;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Items;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Animals;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Epochs;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> ResourceNodes;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Recipes;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Buildables;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Quests;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Settings;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Skills;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Texts;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Masters;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Effects;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> AnimalTraits;

	/** nullptr, wenn es die ID nicht gibt */
	template <typename RowType>
	static const RowType* Find(const UDataTable* Table, FName Id)
	{
		return Table->FindRow<RowType>(Id, TEXT("OWGData"), /*bWarnIfRowMissing*/ false);
	}

private:
	UDataTable* LoadTable(const TCHAR* FileName, UScriptStruct* RowStruct);

	bool bDataValid = true;
};

/** Allgemeine Einstellungen aus Content/OWG/Data/Settings.json */
namespace OWGSettings
{
	/** Den Namen immer direkt als TEXT("...") angeben, dann prueft Scripts/validate-data.py, ob es ihn gibt. */
	OWGDATA_API float Get(const TCHAR* Name);
}
