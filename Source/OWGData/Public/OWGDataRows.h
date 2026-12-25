#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "OWGDataRows.generated.h"

// Zeilen der Tabellen in Content/OWG/Data/*.json. Die Zeilen-ID steht dort im Feld "Name".
// Nach Aenderungen Scripts/validate-data.py ausfuehren.

UENUM()
enum class EOWGWaterType : uint8
{
	None,
	Fresh,
	Salt
};

UENUM()
enum class EOWGItemCategory : uint8
{
	Wood,
	Fiber,
	Stone,
	Ore,
	Liquid,
	Crop,
	Alchemy,
	AnimalProduct,
	Tool
};

UENUM()
enum class EOWGToolType : uint8
{
	None,
	Axe,
	Pickaxe
};

UENUM()
enum class EOWGAnimalCategory : uint8
{
	Livestock,
	Transport,
	Game,
	Predator,
	Aquatic
};

USTRUCT()
struct OWGDATA_API FOWGBiomeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	EOWGWaterType WaterType = EOWGWaterType::None;
};

USTRUCT()
struct OWGDATA_API FOWGItemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	EOWGItemCategory Category = EOWGItemCategory::Wood;

	UPROPERTY()
	int32 MaxStack = 1;

	UPROPERTY()
	float Weight = 0.f;

	/** Natuerliches Vorkommen. Leer bei verarbeiteten Waren und Tierprodukten. */
	UPROPERTY()
	TArray<FName> Biomes;

	UPROPERTY()
	EOWGToolType ToolType = EOWGToolType::None;

	/** Schaden pro Schlag an passenden Rohstoffen */
	UPROPERTY()
	int32 ToolPower = 0;
};

USTRUCT()
struct OWGDATA_API FOWGAnimalRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	EOWGAnimalCategory Category = EOWGAnimalCategory::Game;

	UPROPERTY()
	bool bTameable = false;

	UPROPERTY()
	TArray<FName> Biomes;

	UPROPERTY()
	TArray<FName> Products;
};

USTRUCT()
struct OWGDATA_API FOWGEpochRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	TArray<FString> Stages;

	UPROPERTY()
	TArray<FName> StarterItems;

	/** Hex-Farbe der Platzhalterfigur */
	UPROPERTY()
	FString Color;
};

USTRUCT()
struct OWGDATA_API FOWGResourceNodeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	int32 Health = 1;

	UPROPERTY()
	EOWGToolType RequiredTool = EOWGToolType::None;

	UPROPERTY()
	FName DropItem;

	UPROPERTY()
	int32 DropCount = 1;

	UPROPERTY()
	int32 RespawnSeconds = 0;

	UPROPERTY()
	FString Mesh;

	UPROPERTY()
	FString Color;

	/** Durchmesser in Metern */
	UPROPERTY()
	float Width = 1.f;

	/** Hoehe in Metern */
	UPROPERTY()
	float Height = 1.f;

	/** Baeume haben eine Krone und fallen um. */
	UPROPERTY()
	bool bIsTree = false;

	/** Anzahl in der Testwelt */
	UPROPERTY()
	int32 ArenaCount = 0;
};
