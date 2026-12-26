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
	Shovel,
	Knife,       // Tiere zerlegen
	Sickle,      // Getreide und Kraeuter ernten
	Saw,
	Hammer,      // bauen
	SmithHammer, // am Amboss
	Chisel,      // Steine behauen
	Rod,         // angeln
	Net,
	Harpoon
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
	Neck,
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
	Boss,
	Catch // laeuft nicht herum, man faengt es mit Angel, Netz oder Harpune
};

/** Wann ein wildes Tier zu sehen ist */
UENUM()
enum class EOWGActivity : uint8
{
	Always,
	Day,
	Night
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

	/** Werkzeug: Haerte, die es schafft, 0 bis 6. Rohstoff: Haerte beim Graben. */
	UPROPERTY()
	int32 Tier = 0;

	/** Wird beim Reparieren verbraucht, ein Stueck je Teil. None = nur die Werkbank */
	UPROPERTY()
	FName RepairItem;

	/** Brennstoff: hoechste Hitze-Stufe, die er schafft, 1 bis 4. 0 = kein Brennstoff */
	UPROPERTY()
	int32 Heat = 0;

	/** Feine Beute wie Fell und Schuppen. Ein zu schlechtes Messer zerstoert sie. */
	UPROPERTY()
	bool bFine = false;

	/** Beim Benutzen: heilt sofort so viel Leben */
	UPROPERTY()
	int32 Heal = 0;

	UPROPERTY()
	bool bCuresPoison = false;

	/** Beim Benutzen: Warm, Cool, SmokeProof, FireProof, Rage oder Vigor, siehe OWGGameMode_Craft.cpp */
	UPROPERTY()
	FName Effect;

	UPROPERTY()
	float EffectMinutes = 0.f;

	/** Munition und Wurfwaffen: Schaden durch Gift, verteilt ueber mehrere Sekunden */
	UPROPERTY()
	float Venom = 0.f;

	/** Munition und Wurfwaffen: setzt Brennbares in Brand */
	UPROPERTY()
	bool bIncendiary = false;

	/** Munition: laesst Getroffene bluten */
	UPROPERTY()
	bool bBarbed = false;

	/** Wurfwaffen: Rauch, Tiere fliehen und Feinde taumeln */
	UPROPERTY()
	bool bSmoke = false;

	/** Beim Benutzen: stillt Blutungen */
	UPROPERTY()
	bool bStopsBleeding = false;

	/** Beim Benutzen: heilt Krankheit */
	UPROPERTY()
	bool bCuresSickness = false;

	/** In der Hand oder Nebenhand: leuchtet so viele Meter weit */
	UPROPERTY()
	float LightMeters = 0.f;

	/** Gefaess: so viele Portionen Wasser passen hinein */
	UPROPERTY()
	int32 Holds = 0;

	/** Schloss: 1 Bronze, 2 Eisen, 3 Stahl */
	UPROPERTY()
	int32 LockLevel = 0;

	/** Ein paar Saetze fuer die Anzeige, leer = keine */
	UPROPERTY()
	FString Description;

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

	/** Ab dieser Messer-Stufe bleibt feine Beute heil. 0 = geht mit blossen Haenden */
	UPROPERTY()
	int32 KnifeTier = 0;

	/** Schaden durch Gift bei jedem Treffer, verteilt ueber mehrere Sekunden */
	UPROPERTY()
	float Venom = 0.f;

	UPROPERTY()
	EOWGActivity Active = EOWGActivity::Always;

	/** Im Winter nicht zu sehen */
	UPROPERTY()
	bool bHibernates = false;

	/** Voegel: Flughoehe in Metern, 0 = am Boden */
	UPROPERTY()
	float FlyHeight = 0.f;

	/** Beute, von der es nur ein Stueck gibt, je groesser die Zahl, desto oefter. None = nichts */
	UPROPERTY()
	TMap<FName, int32> RandomDrops;

	/** Kein Tier, sondern ein Mensch: spricht, laesst sich nicht zaehmen */
	UPROPERTY()
	bool bHuman = false;

	/** Greift im Rudel an */
	UPROPERTY()
	bool bPack = false;

	/** Im Herbst angriffslustig */
	UPROPERTY()
	bool bRutting = false;

	/** Zieht im Herbst nach Sueden und im Fruehling zurueck */
	UPROPERTY()
	bool bMigrates = false;

	/** Nur Catch: im Herbst so viel haeufiger */
	UPROPERTY()
	float AutumnFactor = 1.f;

	/** Nur Catch: damit faengt man es */
	UPROPERTY()
	EOWGToolType CatchTool = EOWGToolType::None;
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

	/** Erfahrung, die man zusaetzlich zur Pruefung fuer den Aufstieg in Stufe 2, 3 und 4 braucht */
	UPROPERTY()
	TArray<int32> StageExperience;

	UPROPERTY()
	TArray<FName> StarterItems;

	UPROPERTY()
	FName StartBiome;

	/** Figur mit Skelett, Pfad wie im Editor. Fehlt sie, bleibt der Zylinder. Siehe Docs/FIGUR.md */
	UPROPERTY()
	FString MaleModel;

	UPROPERTY()
	FString FemaleModel;

	/** Animations-Blueprint, passend zum Skelett beider Figuren, Pfad endet auf _C */
	UPROPERTY()
	FString Animation;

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

	/** Beruf: muss gewaehlt werden, hoechstens MaxProfessions je Charakter */
	UPROPERTY()
	bool bProfession = false;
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

	/** Haerte: Ein Werkzeug unter dieser Stufe prallt ab. */
	UPROPERTY()
	int32 MinTier = 0;

	/** Geht auch ohne Werkzeug, gibt dann aber nur die Haelfte */
	UPROPERTY()
	bool bToolOptional = false;

	/** Kommt immer dazu, etwa Rinde und Aeste */
	UPROPERTY()
	TMap<FName, int32> ExtraDrops;

	/** Eines davon kommt dazu, je groesser die Zahl, desto oefter */
	UPROPERTY()
	TMap<FName, int32> RandomDrops;

	/** Hier steht etwas geschrieben: Kind aus Texts.json. Lesen statt abbauen. */
	UPROPERTY()
	FName ReadKind;

	/** Erst wenn die Welt diese Aera erreicht hat, 0 = immer */
	UPROPERTY()
	int32 MinEra = 0;

	/** Nur auf jeder so vielten Kachel, 1 = auf allen */
	UPROPERTY()
	int32 EveryTiles = 1;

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

	/** Fertigkeit aus Skills mit bProfession. Nur wer diesen Beruf hat, kann es herstellen. None = jeder */
	UPROPERTY()
	FName Profession;

	UPROPERTY()
	int32 ProfessionLevel = 0;

	/** Werkzeug, das man dabeihaben muss. Es nutzt sich ab. */
	UPROPERTY()
	EOWGToolType Tool = EOWGToolType::None;

	/** Noetige Hitze-Stufe und Stueck Brennstoff je Durchgang. Jeder Brennstoff ab dieser Stufe passt. */
	UPROPERTY()
	int32 Heat = 0;

	UPROPERTY()
	int32 Fuel = 0;

	/** Erst wenn die Welt diese Aera erreicht hat, 0 = immer */
	UPROPERTY()
	int32 MinEra = 0;

	/** Faellt nebenbei an, etwa Asche */
	UPROPERTY()
	TMap<FName, int32> Byproducts;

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
	Ballista, // schiesst auf Feinde und Raubtiere
	Inscription, // man kann darauf lesen
	Keel,        // traegt ein selbst gebautes Schiff, siehe AOWGShip
	Helm         // steuert das Schiff, auf dem es steht
};

/** Form eines Bauteils. Alle passen in den Quader aus SizeX, SizeY, SizeZ. Treppen und Schraegen steigen nach +Y an. */
UENUM()
enum class EOWGBuildShape : uint8
{
	Box,
	Stairs,
	Slope,
	Ladder,
	Hull // Quader mit Bugspriet, damit man vorn und hinten erkennt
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

	/** Lager: Ratten kommen nicht hinein */
	UPROPERTY()
	bool bRatProof = false;

	/** Dafuer braucht man einen Bauhammer */
	UPROPERTY()
	bool bNeedsHammer = false;

	UPROPERTY()
	EOWGBuildShape Shape = EOWGBuildShape::Box;

	/** Wird heiss: darf nicht auf Brennbarem stehen */
	UPROPERTY()
	bool bHot = false;

	/** Zu schwer oder eingegraben: steht nur auf dem Erdboden, nie auf einem Bauteil */
	UPROPERTY()
	bool bGroundOnly = false;

	/** 0 = brennt nie, 1 = faengt sofort Feuer */
	UPROPERTY()
	float Flammability = 0.f;

	/** Statik: Verlust an Halt, wenn das Teil auf einem anderen steht. Boden gibt 100. */
	UPROPERTY()
	float SupportLossUp = 14.f;

	/** Statik: Verlust an Halt, wenn es seitlich an einem anderen haengt */
	UPROPERTY()
	float SupportLossSide = 26.f;

	/** Nur Boote und Kiele: Tempo auf dem Wasser */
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
	Learn,    // Beruf erlernen, Target ist None
	Discover, // Target: Lore, Ruin, Wasteland, Remnant oder Ether
	Exchange // Rezepte anderer Epochen lernen oder ihre Waren verwenden, Target ist None
};

USTRUCT()
struct OWGDATA_API FOWGQuestRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Ueberschrift im Journal. Leer = gehoert zur Aufgabe darueber */
	UPROPERTY()
	FString Title;

	UPROPERTY()
	FString Text;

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

/** Text der Geschichte: Inschriften, Fundstuecke, Rufe, Ansprachen */
USTRUCT()
struct OWGDATA_API FOWGTextRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Wozu der Text gehoert: Intro, StageUp, Runes, Tablet, Chronicle, Lore, RemnantAlert, RemnantMutter, RemnantLucid, BossMeet, BossWin, Monument */
	UPROPERTY()
	FName Kind;

	/** Epoche, Tier oder Stufe, zu der er gehoert, None = egal */
	UPROPERTY()
	FName Target;

	UPROPERTY()
	int32 Stage = 0;

	UPROPERTY()
	FString Title;

	UPROPERTY()
	FString Text;
};

/** Einer der zwoelf verstreuten Meister. Die ID ist sein Beruf aus Skills. */
USTRUCT()
struct OWGDATA_API FOWGMasterRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	/** Er lebt im ersten dieser Biome, das es auf der Karte gibt. */
	UPROPERTY()
	TArray<FName> Biomes;

	/** Was um ihn herumsteht: Bauteile, nur zum Anschauen */
	UPROPERTY()
	TArray<FName> Props;

	UPROPERTY()
	FString Color;

	/** Rauch, den man von weitem sieht */
	UPROPERTY()
	FString SmokeColor;

	UPROPERTY()
	FString Rumor;

	UPROPERTY()
	FString Greeting;

	UPROPERTY()
	FString TooLow;

	UPROPERTY()
	FString Teach;

	UPROPERTY()
	FString Praise;
};

/** Zustand der Figur, gut oder schlecht */
USTRUCT()
struct OWGDATA_API FOWGEffectRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY()
	FString DisplayName;

	/** Meldung, wenn er beginnt */
	UPROPERTY()
	FString Message;

	UPROPERTY()
	bool bGood = false;
};

UENUM()
enum class EOWGTraitKind : uint8
{
	Rank,
	Build,
	Coat,
	Mark,
	Age
};

/** Besonderheit eines einzelnen Tiers. Alle Faktoren: 1 = wie die Art in Animals.json */
USTRUCT()
struct OWGDATA_API FOWGAnimalTraitRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Je Art hat ein Tier hoechstens eine, Age nur "Old" */
	UPROPERTY()
	EOWGTraitKind Kind = EOWGTraitKind::Rank;

	/** Steht in Klammern hinter dem Namen, leer = wird nicht genannt */
	UPROPERTY()
	FString DisplayName;

	/** So viel Prozent der Tiere haben sie */
	UPROPERTY()
	float Chance = 0.f;

	/** Nur Tiere ab dieser Hoehe in Metern */
	UPROPERTY()
	float MinSize = 0.f;

	UPROPERTY()
	float Health = 1.f;

	UPROPERTY()
	float Damage = 1.f;

	UPROPERTY()
	float Speed = 1.f;

	UPROPERTY()
	float Size = 1.f;

	/** Breite des Koerpers, nur Aussehen */
	UPROPERTY()
	float Width = 1.f;

	UPROPERTY()
	float Loot = 1.f;

	/** So viel schwerer zu zaehmen */
	UPROPERTY()
	float Taming = 1.f;

	/** Zusaetzliche Erfahrung fuer den Jaeger */
	UPROPERTY()
	int32 Experience = 0;

	/** Fuehrt das Rudel: ruft es von weiter her, und faellt er, fliehen alle */
	UPROPERTY()
	bool bLeads = false;

	/** Endung des eigenen Modells, etwa Scarred fuer Animal_Wolf_Scarred. None = keins */
	UPROPERTY()
	FName Model;

	/** Faerbt das gewoehnliche Modell, solange es kein eigenes gibt */
	UPROPERTY()
	FString Tint;

	/** Helligkeit der Farbe, ueber 1 wird es heller als das Bild */
	UPROPERTY()
	float Brightness = 1.f;
};
