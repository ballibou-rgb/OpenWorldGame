#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "OWGDataRows.h"
#include "OWGHotbar.h"
#include "OWGTypes.h"
#include "OWGPlayerController.generated.h"

class AOWGShip;
class UOWGInventoryComponent;
class AOWGBuilding;
class AOWGPlayerState;

/** Fortschritt des eigenen Charakters. Andere Spieler bekommen ihn nicht zu sehen. */
USTRUCT()
struct FOWGProgress
{
	GENERATED_BODY()

	UPROPERTY()
	FName Epoch;

	UPROPERTY()
	int32 Stage = 1;

	UPROPERTY()
	TArray<FName> LearnedRecipes;

	UPROPERTY()
	TArray<FOWGQuestProgress> Quests;

	/** Wo man nach dem Tod aufwacht */
	UPROPERTY()
	FVector Spawn = FVector::ZeroVector;

	UPROPERTY()
	bool bHasGrave = false;

	UPROPERTY()
	FVector Grave = FVector::ZeroVector;

	UPROPERTY()
	TArray<uint8> Explored;

	UPROPERTY()
	TArray<FOWGSkill> Skills;

	UPROPERTY()
	int64 Experience = 0;

	/** Berufe, die der Charakter jetzt noch waehlen darf */
	UPROPERTY()
	int32 FreeProfessions = 0;

	/** Berufe ueberall waehlbar statt nur beim Meister */
	UPROPERTY()
	bool bFreeChoice = false;

	/** Gegenstaende und Gattungen, die der Charakter schon einmal hatte */
	UPROPERTY()
	TArray<FName> KnownItems;
};

/** Stand eines Handels aus der Sicht eines Spielers */
USTRUCT()
struct FOWGTradeView
{
	GENERATED_BODY()

	UPROPERTY()
	FString Partner;

	/** Was nach Abzug des eigenen Angebots uebrig bleibt */
	UPROPERTY()
	TArray<FOWGItemStack> Own;

	UPROPERTY()
	TArray<FOWGItemStack> OwnOffer;

	UPROPERTY()
	TArray<FOWGItemStack> PartnerOffer;

	UPROPERTY()
	bool bOwnAccepted = false;

	UPROPERTY()
	bool bPartnerAccepted = false;

	/** Steigt mit jeder Aenderung. Zugesagt wird genau dieser Stand. */
	UPROPERTY()
	int32 Revision = 0;
};

/**
 * Leitung zwischen einem Client und dem Server: Anmeldung, Charakterwahl, Meldungen.
 * Alle Regeln prueft AOWGGameMode, die Oberflaeche haengt sich an die Events.
 */
UCLASS()
class OPENWORLDGAME_API AOWGPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const FOWGProgress& GetProgress() const { return Progress; }
	/** Eigene Epoche und Stufe oder gelernt. Gilt auf Server und Client gleich. */
	bool KnowsRecipe(FName Id, const FOWGRecipeRow& Row) const;
	bool CanUse(FName Epoch, int32 Stage) const;
	/** Alle Materialien schon einmal gehabt. Vorher bleibt ein Rezept oder Bauteil im Menue unsichtbar. */
	/** Stufe im Beruf, -1 = nicht erlernt */
	int32 GetProfessionLevel(FName Profession) const;
	bool HasSeenAll(const TMap<FName, int32>& Materials) const;

	// --- Server -> Client
	/** bTicket: Der Server verlangt eine Eintrittskarte der Zentrale. Sonst Entwicklermodus mit selbst erzeugtem Schluessel. */
	UFUNCTION(Client, Reliable)
	void ClientRequestKey(bool bTicket);

	UFUNCTION(Client, Reliable)
	void ClientShowCharacters(const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message);

	UFUNCTION(Client, Reliable)
	void ClientLoadHotbar(const TArray<FName>& Items, const TArray<FName>& Offered);

	UFUNCTION(Client, Reliable)
	void ClientNotify(const FString& Message);

	/** Was passiert ist, waehrend der Spieler weg war */
	UFUNCTION(Client, Reliable)
	void ClientShowEvents(const TArray<FString>& Lines);

	/** Text der Geschichte zum Lesen. Mit Profession steht darunter ein Knopf, der den Beruf erlernt. */
	UFUNCTION(Client, Reliable)
	void ClientShowText(const FString& Title, const FString& Text, FName Profession);

	/** Beide Seiten zusammen, damit die Anzeige zueinander passt */
	UFUNCTION(Client, Reliable)
	void ClientShowStorage(const FString& Title, const TArray<FOWGItemStack>& Contents, const TArray<FOWGItemStack>& Own);

	UFUNCTION(Client, Reliable)
	void ClientShowTrade(const FOWGTradeView& View);

	UFUNCTION(Client, Reliable)
	void ClientCloseTrade();

	UFUNCTION(Client, Reliable)
	void ClientChat(EOWGChatChannel Channel, const FString& Sender, const FString& Text);

	/** Total zaehlt alle Charaktere der Welt, auch wenn die Liste gekuerzt ist. */
	UFUNCTION(Client, Reliable)
	void ClientShowPlayers(const TArray<FOWGPlayerListEntry>& Entries, int32 Total);

	/** Nennt den Grund, danach trennt der Client. Tut er es nicht, trennt der Server kurz darauf selbst. */
	UFUNCTION(Client, Reliable)
	void ClientDisconnect(const FString& Reason);

	UFUNCTION(Client, Reliable)
	void ClientShowStaff(const FOWGStaffView& View);

	// --- Client -> Server
	UFUNCTION(Server, Reliable)
	void ServerAuthenticate(const FString& Key);

	UFUNCTION(Server, Reliable)
	void ServerCreateCharacter(const FString& Name, FName Epoch, bool bFemale);

	UFUNCTION(Server, Reliable)
	void ServerSelectCharacter(FGuid CharacterId);

	UFUNCTION(Server, Reliable)
	void ServerSaveHotbar(const TArray<FName>& Items, const TArray<FName>& Offered);

	UFUNCTION(Server, Reliable)
	void ServerUseItem(FName Item);

	/** Tauscht zwei Plaetze im Inventar oder legt gleiche Ware zusammen. */
	UFUNCTION(Server, Reliable)
	void ServerMoveSlot(int32 From, int32 To);

	/** Legt einen Stapel als Beute auf den Boden. */
	UFUNCTION(Server, Reliable)
	void ServerDropItem(FName Item);

	/** Legt ein Teil ab. Angelegt wird mit ServerUseItem. */
	UFUNCTION(Server, Reliable)
	void ServerUnequip(EOWGEquipSlot Slot);

	/** Repariert alles an der Werkbank. */
	UFUNCTION(Server, Reliable)
	void ServerRepair();

	/** Endgueltig, der Server prueft Stufe und Anzahl. */
	UFUNCTION(Server, Reliable)
	void ServerChooseProfession(FName Profession);

	UFUNCTION(Server, Reliable)
	void ServerCraft(FName Recipe);

	/** Schreibt ein Rezept am Schreibpult auf. */
	UFUNCTION(Server, Reliable)
	void ServerWriteRecipe(FName Recipe, bool bBook);

	/** Auf einem Schiff gilt Location in dessen Koordinatensystem, denn es liegt beim Server vielleicht schon ein Stueck weiter. */
	UFUNCTION(Server, Reliable)
	void ServerBuild(FName Buildable, FVector Location, uint8 Rotation, const AOWGShip* Ship);

	/** Absteigen oder vom Boot gehen */
	UFUNCTION(Server, Reliable)
	void ServerDismount();

	/** Bewegt einen Stapel zwischen Inventar und geoeffnetem Lager. */
	UFUNCTION(Server, Reliable)
	void ServerMoveStorage(FName Item, bool bStore);

	/** Reisst das naechste eigene Bauteil vor der Figur ab. */
	UFUNCTION(Server, Reliable)
	void ServerDemolish();

	UFUNCTION(Server, Reliable)
	void ServerGive(AOWGPlayerState* Target, FName Item);

	/** Beginnt, sobald beide einander angefragt haben. */
	UFUNCTION(Server, Reliable)
	void ServerRequestTrade(AOWGPlayerState* Target);

	UFUNCTION(Server, Reliable)
	void ServerChangeOffer(FName Item, int32 Change);

	UFUNCTION(Server, Reliable)
	void ServerAcceptTrade(int32 Revision);

	UFUNCTION(Server, Reliable)
	void ServerEndTrade();

	UFUNCTION(Server, Reliable)
	void ServerTeach(AOWGPlayerState* Target);

	UFUNCTION(Server, Reliable)
	void ServerCreateGroup(const FString& GroupName);

	UFUNCTION(Server, Reliable)
	void ServerInvite(AOWGPlayerState* Target);

	UFUNCTION(Server, Reliable)
	void ServerAcceptInvite();

	UFUNCTION(Server, Reliable)
	void ServerLeaveGroup();

	/** Krieg beginnt nach der Vorlaufzeit des Servers, alles andere erst, wenn die Gegenseite dasselbe vorschlaegt. */
	UFUNCTION(Server, Reliable)
	void ServerProposeRelation(FGuid OtherParty, EOWGRelation Relation);

	UFUNCTION(Server, Reliable)
	void ServerChat(EOWGChatChannel Channel, const FString& Text);

	/** Die Antwort kommt mit ClientShowPlayers. */
	UFUNCTION(Server, Reliable)
	void ServerRequestPlayers();

	// Nur fuer Mods und hoeher, der Server prueft die Rechte.
	UFUNCTION(Server, Reliable)
	void ServerRequestStaff();

	UFUNCTION(Server, Reliable)
	void ServerPunish(const FString& Name, EOWGPenalty Kind, int32 Minutes, const FString& Reason);

	UFUNCTION(Server, Reliable)
	void ServerLiftPenalty(const FString& Name, EOWGPenalty Kind);

	UFUNCTION(Server, Reliable)
	void ServerSetStaffRole(const FString& Name, EOWGStaffRole NewRole);

	UFUNCTION(Server, Reliable)
	void ServerSetMessage(const FString& Text);

	// --- Events fuer die Oberflaeche, nur auf dem Client
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnShowCharacters, const TArray<FOWGCharacterSummary>&, const TArray<FName>&, const FString&);
	FOnShowCharacters OnShowCharacters;

	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnShowStorage, const FString&, const TArray<FOWGItemStack>&, const TArray<FOWGItemStack>&);
	FOnShowStorage OnShowStorage;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnShowEvents, const TArray<FString>&);
	FOnShowEvents OnShowEvents;

	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnShowText, const FString&, const FString&, FName);
	FOnShowText OnShowText;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnShowTrade, const FOWGTradeView&);
	FOnShowTrade OnShowTrade;
	FSimpleMulticastDelegate OnCloseTrade;

	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnChat, EOWGChatChannel, const FString&, const FString&);
	FOnChat OnChat;
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnOpenChat, EOWGChatChannel);
	FOnOpenChat OnOpenChat;
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnShowPlayers, const TArray<FOWGPlayerListEntry>&, int32);
	FOnShowPlayers OnShowPlayers;
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnShowStaff, const FOWGStaffView&);
	FOnShowStaff OnShowStaff;
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnDisconnected, const FString&);
	FOnDisconnected OnDisconnected;

	/** Setzt nur der Server, sieht nur der Spieler selbst. */
	UPROPERTY(Replicated)
	EOWGStaffRole StaffRole = EOWGStaffRole::None;
	/** Zur Anzeige unter "Infos" */
	UPROPERTY(Replicated)
	FString AccountNumber;

	DECLARE_MULTICAST_DELEGATE_OneParam(FOnNotify, const FString&);
	FOnNotify OnNotify;

	FSimpleMulticastDelegate OnEnterWorld;
	FSimpleMulticastDelegate OnToggleMenu;
	FSimpleMulticastDelegate OnToggleMap;
	FSimpleMulticastDelegate OnTogglePause;
	FSimpleMulticastDelegate OnToggleStats;
	FSimpleMulticastDelegate OnToggleBuildMenu;
	FSimpleMulticastDelegate OnToggleInventory;

	/** Nur Client: womit E am Ziel arbeitet, etwa Saatgut oder Futter. Waehlt man mit 1 bis 9, Q oder im Inventar. */
	FName SelectedItem;
	/** Nur Client. Aendern mit AssignHotbar, damit der Server es speichert */
	FOWGHotbar Hotbar;
	void AssignHotbar(int32 Slot, FName Item);
	/** Neue Waffen und Werkzeuge auf freie Felder legen */
	void OfferHotbar(const UOWGInventoryComponent& Inventory);
	/** Nur Client: Bauteil, das gerade platziert wird, sonst None */
	FName PendingBuildable;
	uint8 PendingRotation = 0;
	/** Umschalten mit Alt */
	bool bSnapping = true;

	virtual void AcknowledgePossession(APawn* P) override;
	virtual void PawnLeavingGame() override;

	// --- Nur Server
	/** Leer, solange der Spieler nicht angemeldet ist */
	FString Account;

	/** Gesetzt, sobald ein Charakter gewaehlt ist */
	TOptional<FOWGCharacterRecord> ActiveCharacter;

	/** Uebertraegt Stufe, Rezepte und Aufgaben aus ActiveCharacter zum Client. */
	void SyncProgress();
	/** Setzt der GameMode vor SyncProgress: Bett oder Startplatz */
	FVector SpawnMarker = FVector::ZeroVector;

	/** Gruppe, die den Spieler eingeladen hat */
	FGuid PendingInvite;
	/** Wen der Spieler zum Handeln angefragt hat */
	TWeakObjectPtr<AOWGPlayerController> TradeRequest;
	TWeakObjectPtr<AOWGBuilding> OpenStorage;
	double NextActionTime = 0.0;
	double NextChatTime = 0.0;
	double NextListTime = 0.0;
	double NextStaffTime = 0.0;
	/** Unix-Zeit, bis zu der Schreiben verboten ist */
	int64 MutedUntil = 0;
	/** Abgewiesen oder rausgeworfen, die Verbindung endet gleich */
	bool bRejected = false;
	/** Die Zentrale wird gerade gefragt */
	bool bLoginPending = false;
	/** Kennung dieser Verbindung bei der Zentrale, leer im Entwicklermodus */
	FString CentralSession;

private:
	UPROPERTY(Replicated)
	FOWGProgress Progress;
};
