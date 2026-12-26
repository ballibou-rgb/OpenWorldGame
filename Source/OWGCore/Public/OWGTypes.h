#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.generated.h"

/** Menge eines Gegenstands. Item ist die ID aus Items.json. */
USTRUCT()
struct OWGCORE_API FOWGItemStack
{
	GENERATED_BODY()

	UPROPERTY()
	FName Item;

	UPROPERTY()
	int32 Count = 0;

	/** Sekunden bis zum Verderben, 0 = haelt ewig. Zaehlt nur, waehrend der Besitzer im Spiel ist. */
	UPROPERTY()
	int32 SpoilIn = 0;

	/** Abnutzung, bei Durability aus Items.json ist es kaputt */
	UPROPERTY()
	int32 Wear = 0;

	/** Nur Rezeptrollen: das Rezept, das darauf steht */
	UPROPERTY()
	FName Note;
};

/** Was der Client in der Charakterauswahl sieht. */
USTRUCT()
struct OWGCORE_API FOWGCharacterSummary
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid Id;

	UPROPERTY()
	FString Name;

	/** ID aus Epochs.json, nach dem Erstellen unveraenderlich. */
	UPROPERTY()
	FName Epoch;

	UPROPERTY()
	bool bFemale = false;

	/** 1 bis 4 */
	UPROPERTY()
	int32 Stage = 1;
};

/** Aufsteigend: Wer weiter unten steht, darf mehr. Werte stehen im Spielstand, also nur hinten anfuegen. */
UENUM()
enum class EOWGStaffRole : uint8
{
	None,
	Moderator,
	Admin,
	Owner,   // Inhaber oder Mieter, nur auf diesem Server
	Operator // wir, auf allen Servern
};

/** Werte stehen im Spielstand, also nur hinten anfuegen. */
UENUM()
enum class EOWGPenalty : uint8
{
	Warning,
	Mute,
	Kick,
	Ban // mit Ende = Auszeit
};

/** Ein Charakter in der Moderation. Zeiten sind Unix-Sekunden, 0 = keine Strafe, -1 = dauerhaft. */
USTRUCT()
struct OWGCORE_API FOWGStaffEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	UPROPERTY()
	bool bOnline = false;

	UPROPERTY()
	EOWGStaffRole Role = EOWGStaffRole::None;

	UPROPERTY()
	int64 MutedUntil = 0;

	UPROPERTY()
	int64 BannedUntil = 0;

	UPROPERTY()
	int32 Warnings = 0;
};

USTRUCT()
struct OWGCORE_API FOWGStaffView
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FOWGStaffEntry> Entries;

	/** Neueste zuerst */
	UPROPERTY()
	TArray<FString> Log;
};

UENUM()
enum class EOWGChatChannel : uint8
{
	World,
	Allies // eigene Gruppe und alle Verbuendeten
};

/** Eine Zeile der Liste aller Charaktere einer Welt */
USTRUCT()
struct OWGCORE_API FOWGPlayerListEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FString Name;

	/** ID aus Epochs.json */
	UPROPERTY()
	FName Epoch;

	UPROPERTY()
	int32 Stage = 1;

	/** Leer ohne Gruppe */
	UPROPERTY()
	FString Group;

	UPROPERTY()
	bool bOnline = false;
};

/** Alle Werte von 0 bis 100 */
USTRUCT()
struct OWGCORE_API FOWGVitals
{
	GENERATED_BODY()

	UPROPERTY()
	float Health = 100.f;

	UPROPERTY()
	float Food = 80.f;

	UPROPERTY()
	float Water = 80.f;

	UPROPERTY()
	float Stamina = 100.f;
};

UENUM()
enum class EOWGRelation : uint8
{
	Neutral,
	Trade,
	Alliance,
	War
};

USTRUCT()
struct OWGCORE_API FOWGGroup
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid Id;

	UPROPERTY()
	FString Name;
};

/**
 * Verhaeltnis zweier Parteien. Ohne Eintrag gilt Neutral.
 * Partei ist die Gruppe eines Spielers oder, wer allein spielt, sein eigener Charakter.
 */
USTRUCT()
struct OWGCORE_API FOWGRelationEntry
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid PartyA;

	UPROPERTY()
	FGuid PartyB;

	/** Namen zur Anzeige, auch wenn die Partei gerade offline ist */
	UPROPERTY()
	FString NameA;

	UPROPERTY()
	FString NameB;

	UPROPERTY()
	EOWGRelation Relation = EOWGRelation::Neutral;

	/** Nur bei War: Unix-Zeit, ab der gekaempft werden darf */
	UPROPERTY()
	int64 WarStartsAt = 0;

	/** Partei, die Proposal vorgeschlagen hat und auf Zustimmung wartet. Ungueltig = kein Vorschlag. */
	UPROPERTY()
	FGuid ProposedBy;

	UPROPERTY()
	EOWGRelation Proposal = EOWGRelation::Neutral;

	bool Connects(const FGuid& First, const FGuid& Second) const
	{
		return (PartyA == First && PartyB == Second) || (PartyA == Second && PartyB == First);
	}

	bool Involves(const FGuid& Party) const { return PartyA == Party || PartyB == Party; }
	const FString& GetOtherName(const FGuid& Party) const { return PartyA == Party ? NameB : NameA; }
	bool IsWarActive(int64 UnixNow) const { return Relation == EOWGRelation::War && UnixNow >= WarStartsAt; }
};

USTRUCT()
struct OWGCORE_API FOWGQuestProgress
{
	GENERATED_BODY()

	UPROPERTY()
	FName Quest;

	UPROPERTY()
	int32 Count = 0;
};

/** Ein gebautes Teil. Zeiten sind Unix-Sekunden, damit alles auch bei ausgeschaltetem Server weiterlaeuft. */
USTRUCT()
struct OWGCORE_API FOWGBuildingRecord
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid Id;

	/** ID aus Buildables.json */
	UPROPERTY()
	FName Type;

	/** Charakter, der es gebaut hat. Ungueltig = gehoert niemandem, etwa Beute. */
	UPROPERTY()
	FGuid Owner;

	/** Kiel des Schiffs, auf dem das Teil steht. Location und Yaw gelten dann im Koordinatensystem des Kiels. */
	UPROPERTY()
	FGuid Ship;

	/** Epoche des Erbauers, bestimmt nur das Aussehen. None = allgemein */
	UPROPERTY()
	FName Style;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;

	UPROPERTY()
	int32 Health = 1;

	UPROPERTY()
	int64 FuelUntil = 0;

	/** Nur Acker: angebaute Pflanze oder None */
	UPROPERTY()
	FName Crop;

	UPROPERTY()
	int64 RipeAt = 0;

	UPROPERTY()
	bool bFertilized = false;

	UPROPERTY()
	bool bWatered = false;

	UPROPERTY()
	bool bBurning = false;

	/** Nur Tueren */
	UPROPERTY()
	bool bOpen = false;

	/** Tueren und Lager: Staerke des Schlosses, 0 = offen fuer jeden */
	UPROPERTY()
	int32 Lock = 0;

	/** Nur Fallen: gespannt */
	UPROPERTY()
	bool bArmed = true;

	/** Nur Lager */
	UPROPERTY()
	TArray<FOWGItemStack> Contents;

	/** Nur Geraete: laufendes Rezept oder None, dazu alle noch nicht abgeholten Durchgaenge, fertige eingeschlossen */
	UPROPERTY()
	FName JobRecipe;

	UPROPERTY()
	int32 JobCount = 0;

	/** Beginn des ersten dieser Durchgaenge. Alles Weitere folgt daraus, deshalb arbeitet das Geraet auch bei ausgeschaltetem Server weiter. */
	UPROPERTY()
	int64 JobStartedAt = 0;
};

/** Eine Fertigkeit, die durch Benutzen waechst */
USTRUCT()
struct OWGCORE_API FOWGSkill
{
	GENERATED_BODY()

	UPROPERTY()
	FName Skill;

	/** 0 bis 100. Die Nachkommastelle ist der Fortschritt zur naechsten Stufe. */
	UPROPERTY()
	float Level = 0.f;

	/** Wie in Valheim: Jede Stufe braucht mehr Uebung als die davor. */
	void Train(float Points)
	{
		while (Points > 0.f && Level < 100.f)
		{
			const float Whole = float(FMath::FloorToInt32(Level));
			const float Needed = 0.5f * float(FMath::Pow(double(Whole) + 1.0, 1.5)) + 0.5f;
			const float Missing = (Whole + 1.f - Level) * Needed;
			if (Points < Missing)
			{
				// Gerundet darf die Stufe nicht schon voll sein, solange noch Punkte fehlen.
				Level = FMath::Min(Level + Points / Needed, Whole + 0.9999f);
				return;
			}
			Points -= Missing;
			Level = Whole + 1.f;
		}
	}
};

/** Ein Spatenstich oder eine Aufschuettung: eine Kugel in Schritten von 10 cm. Klein, denn davon gibt es viele. */
USTRUCT()
struct OWGCORE_API FOWGDig
{
	GENERATED_BODY()

	static constexpr double Step = 10.0;

	UPROPERTY()
	int16 X = 0;

	UPROPERTY()
	int16 Y = 0;

	UPROPERTY()
	int16 Z = 0;

	UPROPERTY()
	uint8 Radius = 0;

	UPROPERTY()
	bool bFill = false;

	FVector GetCenter() const { return FVector(X * Step, Y * Step, Z * Step); }
	double GetRadius() const { return Radius * Step; }
};

/** Was ein Tier von seinen Artgenossen unterscheidet. IDs aus AnimalTraits.json, None = gewoehnlich */
USTRUCT()
struct OWGCORE_API FOWGAnimalTraits
{
	GENERATED_BODY()

	UPROPERTY()
	FName Rank;

	UPROPERTY()
	FName Build;

	UPROPERTY()
	FName Coat;

	/** Narben und Gebrechen */
	UPROPERTY()
	FName Mark;

	/** Kleine Abweichung der Farbe, 128 = keine */
	UPROPERTY()
	uint8 Shade = 128;
};

/** Ein gezaehmtes Tier. Wilde Tiere werden nicht gespeichert. */
struct FOWGTamedAnimalRecord
{
	FGuid Id;
	FName Type;
	FGuid Owner;
	FVector Location = FVector::ZeroVector;
	int64 ProductReadyAt = 0;
	/** 0 = laengst ausgewachsen */
	int64 BornAt = 0;
	/** Folgt dem Besitzer als Begleiter */
	bool bFollowing = false;
	/** Bis dahin satt. Nur satte Tiere geben etwas und bekommen Nachwuchs. */
	int64 FedUntil = 0;
	FOWGAnimalTraits Traits;
};

/** Vollstaendiger Spielstand eines Charakters. Verlaesst den Server nie. */
struct FOWGCharacterRecord
{
	FOWGCharacterSummary Summary;
	bool bHasLocation = false;
	FVector Location = FVector::ZeroVector;
	double Yaw = 0.0;
	FOWGVitals Vitals;
	FGuid Group;
	TArray<FOWGItemStack> Inventory;
	/** Index ist EOWGEquipSlot */
	TArray<FOWGItemStack> Equipment;
	/** Erster Startplatz. Dort wacht man auf, solange kein Bett gesetzt ist oder es zerstoert wurde. */
	bool bHasStart = false;
	FVector Start = FVector::ZeroVector;
	FGuid Bed;
	/** Letztes Grab, solange noch etwas darin liegt */
	FGuid Grave;
	FVector GraveLocation = FVector::ZeroVector;
	/** Ein Bit je Kartenfeld, siehe OWGBiomeMap::GetMapCell */
	TArray<uint8> Explored;
	/** Alles, was der Charakter schon einmal in der Hand hatte, samt Gattungen. Bestimmt, was Handwerk und Baumenue zeigen. */
	TArray<FName> KnownItems;
	/** Schnellleiste, siehe FOWGHotbar */
	TArray<FName> Hotbar;
	TArray<FName> HotbarOffered;
	/** Rezepte fremder Epochen, die der Charakter gelernt hat */
	TArray<FName> LearnedRecipes;
	TArray<FOWGQuestProgress> Quests;
	/** Auch die Berufe: Wer einen hat, hat hier einen Eintrag. */
	TArray<FOWGSkill> Skills;
	/** Gesammelte Erfahrung ueber alle Stufen */
	int64 Experience = 0;
};
