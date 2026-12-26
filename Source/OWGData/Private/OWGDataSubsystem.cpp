#include "OWGDataSubsystem.h"

#include "Engine/Engine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "OWGDataRows.h"
#include "OWGLog.h"

const UOWGDataSubsystem& UOWGDataSubsystem::Get()
{
	return *GEngine->GetEngineSubsystem<UOWGDataSubsystem>();
}

void UOWGDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	Biomes = LoadTable(TEXT("Biomes"), FOWGBiomeRow::StaticStruct());
	Items = LoadTable(TEXT("Items"), FOWGItemRow::StaticStruct());
	Animals = LoadTable(TEXT("Animals"), FOWGAnimalRow::StaticStruct());
	Epochs = LoadTable(TEXT("Epochs"), FOWGEpochRow::StaticStruct());
	ResourceNodes = LoadTable(TEXT("ResourceNodes"), FOWGResourceNodeRow::StaticStruct());
	Recipes = LoadTable(TEXT("Recipes"), FOWGRecipeRow::StaticStruct());
	Buildables = LoadTable(TEXT("Buildables"), FOWGBuildableRow::StaticStruct());
	Quests = LoadTable(TEXT("Quests"), FOWGQuestRow::StaticStruct());
	Skills = LoadTable(TEXT("Skills"), FOWGSkillRow::StaticStruct());
	Texts = LoadTable(TEXT("Texts"), FOWGTextRow::StaticStruct());
	Masters = LoadTable(TEXT("Masters"), FOWGMasterRow::StaticStruct());
	Effects = LoadTable(TEXT("Effects"), FOWGEffectRow::StaticStruct());
	AnimalTraits = LoadTable(TEXT("AnimalTraits"), FOWGAnimalTraitRow::StaticStruct());
	Settings = LoadTable(TEXT("Settings"), FOWGSettingRow::StaticStruct());
}

UDataTable* UOWGDataSubsystem::LoadTable(const TCHAR* FileName, UScriptStruct* RowStruct)
{
	UDataTable* Table = NewObject<UDataTable>(this);
	Table->RowStruct = RowStruct;

	const FString Path = FPaths::ProjectContentDir() / TEXT("OWG/Data") / FileName + TEXT(".json");
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Path))
	{
		UE_LOG(LogOWG, Error, TEXT("Datendatei fehlt: %s"), *Path);
		bDataValid = false;
		return Table;
	}

	for (const FString& Problem : Table->CreateTableFromJSONString(Json))
	{
		UE_LOG(LogOWG, Error, TEXT("%s.json: %s"), FileName, *Problem);
		bDataValid = false;
	}
	return Table;
}

float OWGSettings::Get(const TCHAR* Name)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGSettingRow* Row = Data.Find<FOWGSettingRow>(Data.Settings, Name);
	if (!Row)
	{
		UE_LOG(LogOWG, Error, TEXT("Settings.json: Einstellung '%s' fehlt"), Name);
	}
	return Row ? Row->Value : 0.f;
}
