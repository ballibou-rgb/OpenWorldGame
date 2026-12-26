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
enum class EOWGBiomeLayout : uint8
{
	Region,      // zusammenhaengende Flaeche, kalt im Norden, heiss im Sueden
	Coast,       // wie Region, aber immer am Meer
	Border,      // Rand der Welt, genau ein Biom
	RiverSource, // wie Region, dort entspringt der Fluss, genau ein Biom
	River        // schlaengelt sich von der Quelle zum Meer, genau ein Biom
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
	Tool,
	Material,
	Food,
	Weapon,
	Clothing
};

UENUM()
enum class EOWGToolType : uint8
{
	None,
	Axe,
	Pickaxe,
	Hoe,
	Shovel
};

UENUM()
enum class EOWGDamageType : uint8
{
	Blunt, // stumpf
	Slash, // Hieb
	Pierce // Stich
};

UENUM()
enum class EOWGDiet : uint8
{
	Plants,
	Meat,
	Any
};

/** Fester Platz am Koerper. Die Reihenfolge steht im Spielstand, neue Plaetze nur vor Count einfuegen. */
UENUM()
enum class EOWGEquipSlot : uint8
{
	None,
	Head,
	Body,
	Legs,
	Feet,
	Cloak,
	MainHand,
	OffHand,
	Count
};

UENUM()
enum class EOWGAnimalCategory : uint8
{
	Livestock,
	Transport,
	Game,
	Predator,
	Aquatic,
	Boss
};

/** Eine allgemeine Einstellung aus Settings.json. Gelesen wird sie mit OWGSettings::Get. */
USTRUCT()
struct OWGDATA_API FOWGSettingRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	float Value = 0.f;

	/** Erklaerung fuer den, der die Datei bearbeitet */
	UPROPERTY()
	FString Info;
};

USTRUCT()
struct OWGDATA_API FOWGBiomeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	EOWGWaterType WaterType = EOWGWaterType::None;

	/** Offenes Wasser: Zu Fuss schwimmt man hier, Aecker sind nicht moeglich. */
	UPROPERTY()
	bool bOpenWater = false;

	/** Wo der Weltgenerator das Biom hinlegt */
	UPROPERTY()
	EOWGBiomeLayout Layout = EOWGBiomeLayout::Region;

	/** Grad Celsius an einem Fruehlingstag */
	UPROPERTY()
	float Temperature = 15.f;

	/** Was man beim Graben unter der Erdschicht bekommt, ID aus Items */
	UPROPERTY()
	FName Rock;

	/** Anteil der Zeit mit Regen oder Schnee, 0 bis 1 */
	UPROPERTY()
	float Rainfall = 0.f;

	/** Anteil der Zeit mit Nebel, morgens mehr */
	UPROPERTY()
	float FogShare = 0.f;

	UPROPERTY()
	float SandstormShare = 0.f;

	UPROPERTY()
	FString Color;

	/** Bodentextur aus Tools/textures, None = nur Color */
	UPROPERTY()
	FName Ground;

	/** Dasselbe fuer Straende und den Grund unter Wasser */
	UPROPERTY()
	FName Shore;

	/** Bewuchs zum Anschauen: Modell aus Tools/models/natur und Anzahl je Feld von 8 x 8 m */
	UPROPERTY()
	TMap<FName, int32> Cover;

	/** Mittlere Hoehe ueber dem Meer in Metern, negativ = Wasser. Aendert bestehende Welten! */
	UPROPERTY()
	float Height = 0.f;

	/** So weit gehen Huegel und Taeler darueber und darunter, in Metern. Aendert bestehende Welten! */
	UPROPERTY()
	float Relief = 0.f;
};

USTRUCT()
struct OWGDATA_API FOWGItemRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	UPROPERTY()
	EOWGItemCategory Category = EOWGItemCategory::Wood;

	/**
	 * Gattung, z. B. ist Beef auch RawMeat. Rezepte duerfen die Gattung verlangen, dann passt jede Sorte.
	 * Die Gattung ist selbst eine Zeile in Items.json, daher kommt ihr Anzeigename.
	 */
	UPROPERTY()
	FName Group;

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

	UPROPERTY()
	int32 Food = 0;

	UPROPERTY()
	int32 Water = 0;

	UPROPERTY()
	int32 Damage = 0;

	UPROPERTY()
	EOWGDamageType DamageType = EOWGDamageType::Blunt;

	/** Fertigkeit beim Kaempfen damit, ID aus Skills. None = keine */
	UPROPERTY()
	FName Skill;

	/** Wie stark ein Treffer zurueckstoesst (100 = 1 m/s) */
	UPROPERTY()
	float Knockback = 0.f;

	/** So viel Schaden faengt es beim Blocken ab */
	UPROPERTY()
	int32 Block = 0;

	/** Haeufigkeit in Erzadern beim Graben, 0 = nie */
	UPROPERTY()
	float VeinShare = 0.f;

	/** Erst ab so vielen Metern Tiefe */
	UPROPERTY()
	float VeinDepth = 0.f;

	/** Schlaege oder Treffer, bis es kaputt ist. 0 = geht nie kaputt */
	UPROPERTY()
	int32 Durability = 0;

	/** Groesser 0: Fernwaffe, Geschwindigkeit des Geschosses */
	UPROPERTY()
	float ProjectileSpeed = 0.f;

	/** Munition oder deren Gattung. None bei Fernwaffen = man wirft die Waffe selbst. */
	UPROPERTY()
	FName Ammo;

	/** Sekunden bis zum vollen Spannen oder Ausholen */
	UPROPERTY()
	float DrawSeconds = 0.f;

	/** Wo man es anlegt, None = gar nicht */
	UPROPERTY()
	EOWGEquipSlot Slot = EOWGEquipSlot::None;

	/** Prozent weniger Schaden, angelegte Teile zaehlen zusammen */
	UPROPERTY()
	int32 Armor = 0;

	/** Schutz vor Kaelte in Grad */
	UPROPERTY()
	int32 Warmth = 0;

	/** Verdirbt nach so vielen Spielminuten zu Kompost, 0 = nie */
	UPROPERTY()
	int32 SpoilMinutes = 0;

	/** Groesser 0: laesst sich auf einem Acker anbauen, aber nur in den Biomen aus Biomes. */
	UPROPERTY()
	int32 GrowMinutes = 0;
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

	/** Beute von Jungtieren, meist weniger und zarter */
	UPROPERTY()
	TArray<FName> YoungProducts;

	/** So lange braucht ein Jungtier, bis es ausgewachsen ist. 0 = kommt ausgewachsen zur Welt. */
	UPROPERTY()
	int32 GrowUpMinutes = 0;

	/** Schaden mal diesem Wert, je Schadensart. Unter 1 = widerstandsfaehig, ueber 1 = empfindlich */
	UPROPERTY()
	float ResistBlunt = 1.f;

	UPROPERTY()
	float ResistSlash = 1.f;

	UPROPERTY()
	float ResistPierce = 1.f;

	/** So oft muss man fuettern, bis es zahm ist */
	UPROPERTY()
	int32 TameEffort = 0;

	UPROPERTY()
	EOWGDiet Diet = EOWGDiet::Any;

	/** Kann als Begleiter folgen und kaempfen */
	UPROPERTY()
	bool bCompanion = false;

	/** So viel Kilo traegt man mehr, waehrend man darauf reitet. */
	UPROPERTY()
	int32 CarryBonus = 0;

	/** Abstand zwischen zwei Ertraegen (Renewables) eines zahmen Tiers */
	UPROPERTY()
	int32 ProductMinutes = 0;

	/** So lange dauert es, bis nach dem Erlegen ein neues Tier kommt. */
	UPROPERTY()
	int32 RespawnMinutes = 10;

	/** Wehrhaft, aber friedlich: greift nur an, wer es angreift */
	UPROPERTY()
	bool bOnlyWhenAttacked = false;

	/** Was ein gezaehmtes Tier regelmaessig liefert */
	UPROPERTY()
	TArray<FName> Renewables;

	UPROPERTY()
	int32 Health = 1;

	UPROPERTY()
	int32 Damage = 0;

	UPROPERTY()
	float Speed = 0.f;

	/** Hoehe in Metern */
	UPROPERTY()
	float Size = 1.f;

	UPROPERTY()
	FString Color;

	/** Anzahl im ganzen Biom */
	UPROPERTY()
	int32 PerBiome = 0;
};

USTRUCT()
struct OWGDATA_API FOWGEpochRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	/** Text beim Erschaffen eines Charakters */
	UPROPERTY()
	FString Description;

	UPROPERTY()
	TArray<FString> Stages;

	UPROPERTY()
	TArray<FName> StarterItems;

	UPROPERTY()
	FName StartBiome;

	/** Hex-Farbe der Platzhalterfigur */
	UPROPERTY()
	FString Color;
};

/** Fertigkeit, die durch Benutzen waechst */
USTRUCT()
struct OWGDATA_API FOWGSkillRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	/** Was sie bringt, fuer die Anzeige */
	UPROPERTY()
	FString Info;

	/** Uebungspunkte je Benutzung oder je Sekunde */
	UPROPERTY()
	float Gain = 0.f;

	/** Wirkung auf Stufe 100, 0.5 = 50 Prozent besser */
	UPROPERTY()
	float Bonus = 0.f;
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

	UPROPERTY()
	FString CrownMesh;

	UPROPERTY()
	FString CrownColor;

	/** Krone in Metern */
	UPROPERTY()
	float CrownWidth = 0.f;

	UPROPERTY()
	float CrownHeight = 0.f;

	UPROPERTY()
	TArray<FName> Biomes;

	/** Modelle aus Tools/models/natur, jeder Platz bekommt eines davon. Fehlen sie, zeigt der Client Mesh und Krone. */
	UPROPERTY()
	TArray<FName> Look;

	/** So hoch wird das Modell, in Metern */
	UPROPERTY()
	float LookHeight = 0.f;

	/** Anzahl je Biom-Kachel */
	UPROPERTY()
	int32 PerTile = 0;
};

USTRUCT()
struct OWGDATA_API FOWGRecipeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FName Output;

	UPROPERTY()
	int32 Count = 1;

	UPROPERTY()
	TMap<FName, int32> Ingredients;

	/** Bauteil, das in der Naehe stehen muss, oder None */
	UPROPERTY()
	FName Station;

	/** Nur diese Epoche beherrscht das Rezept von selbst, andere muessen es lernen. None = alle. */
	UPROPERTY()
	FName Epoch;

	UPROPERTY()
	int32 Stage = 1;

	/** Arbeitszeit je Durchgang am Geraet. 0 = sofort fertig, dann landet es gleich im Inventar. */
	UPROPERTY()
	float Seconds = 0.f;
};

UENUM()
enum class EOWGBuildFunction : uint8
{
	Structure,
	OpenFire,   // waermt, raucht unter einem Dach
	VentedFire, // waermt ohne Rauch
	Light,
	Station,
	Field,
	Storage,
	CoolStorage, // Essen haelt dreimal so lange
	Boat,
	Door,
	Trap,
	Bed,     // setzt den Spawnpunkt
	Siege,   // schiesst oder rammt feindliche Bauteile
	Ballista // schiesst auf Feinde und Raubtiere
};

USTRUCT()
struct OWGDATA_API FOWGBuildableRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	/** Reiter im Baumenue */
	UPROPERTY()
	FString Category;

	UPROPERTY()
	TMap<FName, int32> Cost;

	/** Groesse in Metern */
	UPROPERTY()
	float SizeX = 1.f;

	UPROPERTY()
	float SizeY = 1.f;

	UPROPERTY()
	float SizeZ = 1.f;

	UPROPERTY()
	FString Mesh;

	UPROPERTY()
	FString Color;

	/** Fototextur aus Tools/textures/fototexturen.py. Fehlt sie, gilt Color. Ein Modell in Content/OWG/Props geht vor. */
	UPROPERTY()
	FName Surface;

	/** Abweichende Fototextur, wenn jemand aus dieser Epoche gebaut hat */
	UPROPERTY()
	TMap<FName, FName> EpochSurface;

	UPROPERTY()
	EOWGBuildFunction Function = EOWGBuildFunction::Structure;

	/** None = alle Epochen */
	UPROPERTY()
	FName Epoch;

	UPROPERTY()
	int32 Stage = 1;

	UPROPERTY()
	int32 Health = 100;

	/** 0 = brennt nie, 1 = faengt sofort Feuer */
	UPROPERTY()
	float Flammability = 0.f;

	/** Statik: Verlust an Halt, wenn das Teil auf einem anderen steht. Boden gibt 100. */
	UPROPERTY()
	float SupportLossUp = 14.f;

	/** Statik: Verlust an Halt, wenn es seitlich an einem anderen haengt */
	UPROPERTY()
	float SupportLossSide = 26.f;

	/** Nur Boote: Tempo auf dem Wasser */
	UPROPERTY()
	float Speed = 0.f;

	/** Anteil des Waffenschadens, der durchkommt: Holz 0.04, Stein 0.01. Belagerungsgeraet wirkt immer voll. */
	UPROPERTY()
	float Toughness = 0.5f;

	/** Fallen und Geschuetze: Schaden je Ausloesung oder Schuss */
	UPROPERTY()
	int32 Damage = 0;

	/** Geschuetze: Reichweite in Metern */
	UPROPERTY()
	float Range = 0.f;

	/** Geschuetze und wiederverwendbare Fallen */
	UPROPERTY()
	float CooldownSeconds = 0.f;

	/** Geschuetze: ein Stueck je Schuss, None = keine Munition */
	UPROPERTY()
	FName Ammo;

	/** Fallen: So lange haengt das Opfer fest. */
	UPROPERTY()
	float HoldSeconds = 0.f;

	/** Fallen: warnt den Besitzer und seine Gruppe */
	UPROPERTY()
	bool bAlarm = false;

	/** Fallen: muss nicht neu gespannt werden, ist dafuer sichtbar und steht im Weg */
	UPROPERTY()
	bool bReusable = false;

	/** Fallen: Material zum Spannen */
	UPROPERTY()
	TMap<FName, int32> RearmCost;
};

UENUM()
enum class EOWGQuestType : uint8
{
	Gather,
	Craft,
	Build,
	Harvest,
	Tame,
	Hunt,
	Exchange // Rezepte anderer Epochen lernen oder ihre Waren verwenden, Target ist None
};

USTRUCT()
struct OWGDATA_API FOWGQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FName Epoch;

	/** Sind alle Aufgaben einer Stufe erledigt, steigt der Charakter auf. */
	UPROPERTY()
	int32 Stage = 1;

	UPROPERTY()
	FString Description;

	UPROPERTY()
	EOWGQuestType Type = EOWGQuestType::Gather;

	/** ID aus Items, Buildables oder Animals. Bei Hunt zaehlt "Boss" fuer jeden Boss. */
	UPROPERTY()
	FName Target;

	UPROPERTY()
	int32 Count = 1;
};
