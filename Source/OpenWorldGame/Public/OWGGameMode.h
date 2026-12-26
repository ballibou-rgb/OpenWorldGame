#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Interfaces/IHttpRequest.h"
#include "OWGWorldDatabase.h"
#include "OWGGameMode.generated.h"

class AOWGAnimal;
class AOWGBuilding;
class AOWGShip;
class AOWGCharacter;
class AOWGGameState;
class AOWGMaster;
class AOWGPlayerController;
class AOWGPlayerState;
class AOWGResourceNode;
class AOWGTerrainChunk;
class FJsonObject;
struct FOWGAnimalRow;
struct FOWGItemRow;
struct FOWGRecipeRow;
struct FOWGResourceNodeRow;
enum class EOWGDamageType : uint8;
enum class EOWGEquipSlot : uint8;
enum class EOWGToolType : uint8;
struct FHitResult;
class AOWGProjectile;
enum class EOWGQuestType : uint8;

/** Ein Treffer, bevor Block, Ruestung und Widerstand gerechnet sind */
struct FOWGHit
{
	float Damage = 0.f;
	EOWGDamageType Type{};
	float Knockback = 0.f;
	/** Laesst bluten */
	bool bBleed = false;
	/** Schaden durch Gift, verteilt ueber mehrere Sekunden */
	float Venom = 0.f;
	/** Wer zuschlaegt: Spieler oder Tier */
	AActor* Source = nullptr;
};

/**
 * Existiert nur auf dem Server und trifft dort alle Entscheidungen.
 * OWGGameMode.cpp: Start, Anmeldung, Speichern. OWGGameMode_World.cpp: Umwelt, Abbau, Bauen, Tiere.
 * OWGGameMode_Combat.cpp: Angriff auf Bauteile, Tueren, Fallen, Belagerung, Beute.
 * OWGGameMode_Fight.cpp: Kampf, Zaehmen, Begleiter. OWGGameMode_Weather.cpp: Blitze, Feuer, Regen. OWGGameMode_Dig.cpp: Graben.
 * OWGGameMode_Chat.cpp: Chat, Spielerliste. OWGGameMode_Staff.cpp: Rollen, Strafen, Zugang.
 * OWGGameMode_Agent.cpp: Anmeldung ueber die Zentrale, Meldungen an den Agent.
 * OWGGameMode_Craft.cpp: Berufe, Erfahrung, Zerlegen, Angeln, Traenke und Gift.
 * OWGGameMode_Story.cpp: Texte, Meister, Zurueckgelassene, Prunkbau, Rezeptrollen, Brieftauben.
 * OWGGameMode_Life.cpp: Zustaende, Futter, Nachwuchs, Ratten, Schloesser, Reparieren, besondere Gegenstaende.
 * OWGGameMode_Society.cpp: Aufgaben, Wissen, Handel, Gruppen, Diplomatie.
 */
UCLASS()
class OPENWORLDGAME_API AOWGGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AOWGGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	// Anfragen von Clients. Alle Werte sind ungeprueft.
	void Authenticate(AOWGPlayerController* Player, const FString& Key);
	void CreateCharacter(AOWGPlayerController* Player, const FString& Name, FName Epoch, bool bFemale);
	void SelectCharacter(AOWGPlayerController* Player, const FGuid& CharacterId);
	void Interact(AOWGCharacter* Character, FName SelectedItem);
	void UseItem(AOWGPlayerController* Player, FName Item);
	void MoveSlot(AOWGPlayerController* Player, int32 From, int32 To);
	void DropItem(AOWGPlayerController* Player, FName Item);
	void Unequip(AOWGPlayerController* Player, EOWGEquipSlot Slot);
	void Craft(AOWGPlayerController* Player, FName RecipeId);
	void Build(AOWGPlayerController* Player, FName BuildableId, const FVector& Location, uint8 Rotation, const AOWGShip* Ship);
	void Dismount(AOWGPlayerController* Player);
	void ReleaseHelm(AOWGCharacter* Character);
	void MoveStorage(AOWGPlayerController* Player, FName Item, bool bStore);
	void Demolish(AOWGPlayerController* Player);
	void RequestTrade(AOWGPlayerController* Player, AOWGPlayerState* Target);
	void ChangeOffer(AOWGPlayerController* Player, FName Item, int32 Change);
	void AcceptTrade(AOWGPlayerController* Player, int32 Revision);
	/** Player ist einer der beiden */
	void EndTrade(const AOWGPlayerController* Player, const FString& Message);
	/** Uebernimmt das Tempo nach Rennen, Last, Reittier und Gelaende. */
	void UpdateMoveSpeed(AOWGCharacter* Character) const;
	void GiveItem(AOWGPlayerController* Player, AOWGPlayerState* Target, FName Item);
	void Teach(AOWGPlayerController* Player, AOWGPlayerState* Target);
	void CreateGroup(AOWGPlayerController* Player, const FString& Name);
	void Invite(AOWGPlayerController* Player, AOWGPlayerState* Target);
	void AcceptInvite(AOWGPlayerController* Player);
	void LeaveGroup(AOWGPlayerController* Player);
	void ProposeRelation(AOWGPlayerController* Player, const FGuid& OtherParty, EOWGRelation Relation);
	void SendChat(AOWGPlayerController* Player, EOWGChatChannel Channel, const FString& Text);
	void SendPlayerList(AOWGPlayerController* Player);
	/** Minutes 0 = dauerhaft, nur bei Mute und Ban von Bedeutung */
	void Punish(AOWGPlayerController* Player, const FString& Name, EOWGPenalty Kind, int32 Minutes, const FString& Reason);
	void LiftPenalty(AOWGPlayerController* Player, const FString& Name, EOWGPenalty Kind);
	void SetStaffRole(AOWGPlayerController* Player, const FString& Name, EOWGStaffRole Role);
	void SetServerMessage(AOWGPlayerController* Player, const FString& Text);
	void SendStaffView(AOWGPlayerController* Player);

	void Attack(AOWGCharacter* Character, bool bHeavy);
	void Shoot(AOWGCharacter* Character, const FVector& Direction);
	void SetBlocking(AOWGCharacter* Character, bool bBlocking);
	void Dodge(AOWGCharacter* Character, const FVector& Direction);
	void CommandPets(AOWGCharacter* Character);
	void Repair(AOWGPlayerController* Player);
	void ChooseProfession(AOWGPlayerController* Player, FName Profession);
	static int32 CountFreeProfessions(const FOWGCharacterRecord& Record);
	/** Berufe ueberall waehlbar statt nur beim Meister */
	static bool IsFreeChoice();
	void Dig(AOWGCharacter* Character, const FVector& Point, bool bFill);

	/** Schaden aus der Umgebung. Ruestung mindert ihn, blocken laesst er sich nicht. */
	void DamagePlayer(AOWGCharacter* Character, float Damage);
	/** Aufprall nach einem Sturz, Speed in cm pro Sekunde */
	void HandleFall(AOWGCharacter* Character, double Speed);
	/** Schreibt ein Rezept der eigenen Epoche auf eine Rolle oder in ein Buch. */
	void WriteRecipe(AOWGPlayerController* Player, FName RecipeId, bool bBook);
	void SavePlayer(AOWGPlayerController* Player);

private:
	// --- Start und Speichern
	/** false im Verbindungsmenue des Clients: Dort gibt es keine Welt und keine Datenbank. */
	bool IsHostingWorld() const;
	void ShutdownWithError(const FString& Reason);
	void StartWorld();
	/** Laedt den gespeicherten Weltcode oder legt beim ersten Start einen fest. */
	bool PrepareWorldCode();
	void SendCharacters(AOWGPlayerController* Player, const FString& Message = FString());
	void UpdateRecord(AOWGPlayerController* Player);
	void SaveAll();
	/** Speichert den Spieler zusammen mit einer Aenderung an der Welt: entweder beides oder nichts. */
	void SaveWith(AOWGPlayerController* Player, TFunctionRef<bool()> SaveWorldChange);
	/** Figur eines Spielers, der gerade handeln darf, sonst nullptr. Bremst zugleich zu schnelle Anfragen. */
	AOWGCharacter* GetActingCharacter(AOWGPlayerController* Player) const;
	AOWGGameState* GetWorldState() const;

	// --- Welt
	/** NewEra 0: alles, was es in dieser Aera gibt. Sonst nur, was mit ihr neu dazukommt */
	void SpawnResourceNodes(int32 NewEra = 0);
	void SpawnMasters();
	/** Die Zurueckgelassenen hausen neben den Schriften der Vorgaenger. */
	void SpawnRemnants();
	void SpawnBuildings();
	void SpawnAnimals();
	AOWGBuilding* SpawnBuilding(const FOWGBuildingRecord& Record);
	/** Traits nullptr: auswuerfeln */
	AOWGAnimal* SpawnAnimal(FName Type, const FVector& Home, int64 BornAt, const FOWGAnimalTraits* Traits = nullptr);
	/** Rang, Koerperbau, Fell und Gebrechen eines neuen Tiers. Boost: so viel oefter ein guter Rang */
	FOWGAnimalTraits RollTraits(const FOWGAnimalRow& Row, float Boost = 1.f) const;
	/** Koerperbau und Fell kommen von den Eltern, manchmal auch nicht. */
	FOWGAnimalTraits InheritTraits(const FOWGAnimalRow& Row, const AOWGAnimal& Mother, const AOWGAnimal& Father) const;
	void RespawnAnimal(FName Type, FVector Home);
	void ScheduleAnimalRespawn(const AOWGAnimal* Animal);
	void ScheduleRespawn(AOWGResourceNode* Node, float Seconds);
	void RespawnNode(AOWGResourceNode* Node);
	FVector GetStartLocation(FName Epoch) const;

	void TickSurvival();
	void TickBuildings();
	/** Laesst Essen in Inventaren und Lagern altern. */
	void TickSpoilage();
	/** Uebernimmt die Nachricht des Betreibers aus ihrer Datei. */
	void ReadServerMessage();
	void MeasureTicks();

	// --- Zugang und Moderation
	/** Prueft Sperre und freie Plaetze und meldet das Konto an. false = abgewiesen und getrennt */
	bool AdmitPlayer(AOWGPlayerController* Player, const FString& Account);
	/** Speichert die Figur, nennt dem Spieler den Grund und trennt ihn. */
	void Disconnect(AOWGPlayerController* Player, const FString& Reason);
	/** Trennt, wer sich nach dem Verbinden nicht anmeldet und nur einen Platz belegt. */
	void CheckLogin(TWeakObjectPtr<AOWGPlayerController> Player);
	void ReadStaffFiles();
	/** Entscheidet zwischen Zentrale und Entwicklermodus. */
	bool PrepareLogin(FString& OutError);
	void StartAgentLink();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> MakeAgentRequest(const FString& Path, const TSharedRef<FJsonObject>& Data) const;
	/** Merkt eine Meldung vor. Weitere Felder darf der Aufrufer noch ergaenzen. */
	TSharedPtr<FJsonObject> AddAgentEvent(const FString& Kind, const FString& Text);
	void JoinWithTicket(AOWGPlayerController* Player, const FString& Ticket);
	void HandleJoinAnswer(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnected, TWeakObjectPtr<AOWGPlayerController> Player);
	void SendAgentStatus();
	void HandleStatusAnswer(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bConnected);
	EOWGStaffRole GetStaffRole(const FString& Account) const;
	/** Sagt es dem Spieler auch. */
	bool IsMuted(AOWGPlayerController* Player) const;
	bool CanStaffAct(AOWGPlayerController* Player) const;
	void LogStaff(const AOWGPlayerController* Player, const FString& Message);
	/** Steuerzeichen und Zeilenumbrueche raus, damit niemand fremde Zeilen vortaeuschen kann */
	static FString CleanText(const FString& Text, int32 MaxLength);
	float GetFeltTemperature(const AOWGCharacter* Character) const;
	bool IsUnderRoof(const AOWGCharacter* Character) const;
	bool IsBuildingNear(const FVector& Location, double Distance, TFunctionRef<bool(const AOWGBuilding&)> Filter) const;
	/** Alles, was die Figur bei sich hat, bleibt in einem Grab zurueck. */
	void KillPlayer(AOWGPlayerController* Player, AOWGCharacter* Character);
	/** Eigenes Bett, solange es steht, sonst der erste Startplatz */
	FVector GetWakeUpLocation(const FOWGCharacterRecord& Record) const;
	void SetBed(AOWGPlayerController* Player, AOWGBuilding* Bed);
	/** Uebertraegt Karte, Spawn und Grab zum Client. */
	void SyncPlayer(AOWGPlayerController* Player) const;

	/** bAttack: was man schlaegt, sonst was man benutzt, fuettert oder oeffnet */
	AActor* FindTarget(const AOWGCharacter* Character, bool bAttack) const;
	void HarvestNode(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGResourceNode* Node);
	void InteractWithBuilding(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item);
	void InteractWithField(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Field, FName Item);
	void InteractWithAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item);
	/** Hunter ist nullptr, wenn eine Falle das Tier erlegt hat. Dann bleibt die Beute liegen. */
	void KillAnimal(AOWGPlayerController* Hunter, AOWGAnimal* Animal);

	// --- Geschichte, siehe OWGGameMode_Story.cpp
	/** Zeigt den ersten passenden Text. Stage 0 = egal */
	void ShowStoryText(AOWGPlayerController* Player, FName Kind, FName Target, int32 Stage);
	void ReadInscription(AOWGPlayerController* Player, FName Kind, const FString& Place);
	void TalkToMaster(AOWGPlayerController* Player, const AOWGMaster* Master);
	bool IsNearMaster(const AOWGPlayerController* Player, FName Profession) const;
	void NotifyNearby(const FVector& Location, double Range, const FString& Message) const;
	void HandleAlert(AOWGAnimal& Animal, AActor& Target);
	void HandleStoryKill(AOWGPlayerController* Hunter, const AOWGAnimal* Animal);
	void TickMutter();
	void CompleteMonument(AOWGPlayerController* Player);
	void ReadScroll(AOWGPlayerController* Player, AOWGCharacter* Character, FName Item);
	bool SendPigeon(AOWGPlayerController* Player, const FString& Text);

	// --- Alltag, siehe OWGGameMode_Life.cpp
	/** Verlaengert auch. Die Meldung kommt nur, wenn er neu beginnt. */
	void GiveEffect(AOWGPlayerController* Player, AOWGCharacter* Character, FName Effect, double Seconds) const;
	void TickCondition(AOWGPlayerController* Player, AOWGCharacter* Character, float Felt, bool bInSmoke, bool bSwimming);
	void AnnounceWeather(AOWGPlayerController* Player, AOWGCharacter* Character);
	/** Wie schnell sich die Ausdauer erholt, 1 = normal */
	float GetStaminaFactor(const AOWGPlayerController* Player, const AOWGCharacter* Character) const;
	AActor* FindPrey(const AOWGAnimal& Hunter) const;
	bool NeedsFood(const AOWGAnimal& Animal) const;
	bool FeedTamed(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item);
	void TickLivestock();
	/** Jahreszeit: Wanderungen, Brunft, hungrige Raubtiere */
	void TickSeason();
	/** Ratten in der Nacht. true, wenn etwas fehlt */
	bool GnawAt(AOWGBuilding* Storage, FOWGBuildingRecord& Record);
	/** true, wenn ein beschaedigtes Teil vor der Figur steht */
	bool RepairBuilding(AOWGPlayerController* Player, AOWGCharacter* Character);
	/** Freunde, Schluesselbesitzer und bei unverschlossenen Teilen jeder, ausser der Server kennt kein PvP */
	bool CanOpen(const AOWGPlayerController* Player, const AOWGCharacter* Character, const AOWGBuilding* Building) const;
	/** true, wenn es hier um das Schloss ging und nicht ums Oeffnen */
	bool HandleLock(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item);
	bool UseSpecial(AOWGPlayerController* Player, AOWGCharacter* Character, FName Item);
	void ScareAnimals(const FVector& Location, double Range);
	void SendFalcon(AOWGPlayerController* Player, AOWGCharacter* Character);
	void BurstSmoke(const FVector& Location);
	/** Mit Pflug und Zugtier entstehen drei Aecker auf einmal. */
	void PloughBeside(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGBuildingRecord& First);

	// --- Handwerk, Berufe, Erfahrung, Traenke, siehe OWGGameMode_Craft.cpp
	/** Leer, wenn dem Rezept nichts im Weg steht ausser vielleicht Zutaten */
	FString FindRecipeProblem(const AOWGPlayerController* Player, const AOWGCharacter* Character, const FOWGRecipeRow& Recipe) const;
	/** Uebt den Beruf und nutzt das Werkzeug ab. */
	void FinishCraft(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGRecipeRow& Recipe, int32 Runs);
	void AddExperience(AOWGPlayerController* Player, int32 Amount);
	/** Pruefung bestanden und genug Erfahrung: naechste Stufe */
	void TryAdvance(AOWGPlayerController* Player);
	/** Legt Beute ins Inventar, so viel, wie das Messer hergibt. */
	void Butcher(AOWGPlayerController* Hunter, const AOWGAnimal* Animal, const TArray<FName>& Products, int32 Count);
	void Fish(AOWGPlayerController* Player, AOWGCharacter* Character, EOWGToolType Tool);
	/** Feine und seltene Zugaben aus einem abgebauten Rohstoff */
	void AddExtraDrops(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGResourceNodeRow& Row, float Share);
	/** Ein Fund nach Gewichten, oder nichts bei leerer Liste */
	void AddLuckyFind(AOWGPlayerController* Player, const TMap<FName, int32>& Weights);
	bool HasEffect(const AOWGCharacter* Character, FName Effect) const;
	/** Heilung, Gegengift und Traenke */
	bool ApplyRemedy(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGItemRow& Row);
	/** Setzt gefundene Fragmente zu einem Rezept einer anderen Epoche zusammen. */
	void ReadFragments(AOWGPlayerController* Player, AOWGCharacter* Character);
	void PoisonPlayer(AOWGCharacter* Character, float Amount);
	void TickEffects(AOWGPlayerController* Player, AOWGCharacter* Character);

	// --- Fertigkeiten und Handel, siehe OWGGameMode_Trade.cpp
	struct FTrade
	{
		TWeakObjectPtr<AOWGPlayerController> Players[2];
		TMap<FName, int32> Offers[2];
		bool bAccepted[2] = { false, false };
		int32 Revision = 0;
	};
	/** Wirkung von 0 bis Bonus aus Skills.json */
	float GetSkillBonus(const AOWGPlayerController* Player, FName Skill) const;
	void TrainSkill(AOWGPlayerController* Player, FName Skill) const;
	/** Rennen und Schwimmen: Ausdauer und Uebung, einmal pro Sekunde */
	void TickMovementSkills(AOWGPlayerController* Player, AOWGCharacter* Character, bool bSwimming);
	/** nullptr, wenn der Spieler nicht handelt. OutSide: 0 oder 1 */
	FTrade* FindTrade(const AOWGPlayerController* Player, int32& OutSide);
	/** Zerlegt das Inventar in Angebot und Rest. false, wenn die Ware nicht mehr da ist. */
	bool CollectOffer(const FTrade& Trade, int32 Side, TArray<FOWGItemStack>& OutRest, TArray<FOWGItemStack>& OutOffer) const;
	void ShowTrade(const FTrade& Trade) const;
	/** Bricht Handel ab, deren Partner weg sind. false, wenn dabei einer endete. */
	bool CheckTrades();
	TArray<FTrade> Trades;

	// --- Kampf und Begleiter
	void HitAnimal(AOWGAnimal* Animal, const FOWGHit& Hit);
	void HitPlayer(AOWGCharacter* Victim, const FOWGHit& Hit);
	void HandleStrike(AOWGAnimal& Animal, AActor& Target);
	void HandleImpact(AOWGProjectile& Projectile, const FHitResult& Impact);
	void WearDown(AOWGPlayerController* Player, AOWGCharacter* Character, EOWGEquipSlot Slot, int32 Factor = 1);
	void FeedWildAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item);
	/** Begleiter greifen an, was ihren Besitzer angreift oder was er angreift. */
	void CallPets(const FGuid& OwnerId, AActor* Target);
	/** nullptr, wenn der Charakter nicht im Spiel ist */
	AOWGPlayerController* FindPlayer(const FGuid& CharacterId) const;
	FOWGTamedAnimalRecord MakeRecord(const AOWGAnimal* Animal) const;

	// --- Graben
	void LoadTerrain();
	/** Traegt eine Grabung in alle Wuerfel ein, die sie beruehrt, und liefert diese. Ihre Netze sind danach veraltet. */
	TArray<AOWGTerrainChunk*> ApplyDig(const FOWGDig& Dig);
	/** Ist die Oberflaeche hier noch unberuehrt? */
	bool IsGroundIntact(const FVector& Location) const;
	/** Leer, wenn nichts im Weg steht */
	FString FindDigObstacle(const FGuid& Self, const FOWGDig& Dig) const;
	void SettleAfterDig(const FOWGDig& Dig);
	bool IsSolidAt(const FVector& Location) const;
	bool IsTunnelSafe(const FVector& Location) const;
	/** Merkt sich die Stelle, falls dort die Decke nicht haelt, und warnt. */
	void WatchTunnel(const FVector& Location);
	/** Laesst einstuerzen, was nach der Warnung immer noch nicht abgestuetzt ist. */
	void TickTunnels();
	void CollapseTunnel(const FVector& Location);

	// --- Angriff und Schutz
	/** Aendert ein Bauteil und speichert es. */
	void UpdateBuilding(AOWGBuilding* Building, const FOWGBuildingRecord& Record);
	void AttackBuilding(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building);
	void HurtBuilding(AOWGPlayerController* Attacker, AOWGBuilding* Building, int32 Damage);
	/** Entfernt ein Teil samt Inhalt als Beute und laesst einstuerzen, was darauf stand. */
	void DestroyBuilding(AOWGBuilding* Building);

	// --- Wetter und Feuer
	/** Hat der Ort ein Dach ueber sich? */
	bool IsCovered(const FVector& Location, const AActor* Ignored) const;
	void TickLightning();
	void StrikeLightning(const FVector& Around);
	void TickFire();
	/** Regen giesst Aecker und loescht Feuer im Freien. */
	void TickRain();
	void SetOnFire(AOWGBuilding* Building, const TCHAR* Cause);
	void Extinguish(AOWGBuilding* Building);
	/** Type ist LootSack oder Grave. Ungueltige ID, wenn es nichts abzulegen gab. */
	FGuid SpawnLoot(const FVector& Location, const TArray<FOWGItemStack>& Contents, FName Type, float Minutes, FName Style = FName());
	/** Nimmt die Markierung von der Karte, wenn das Grab leer oder verschwunden ist. */
	void ForgetGrave(const FGuid& GraveId);
	/** Niemandes Eigentum oder das eines Freundes */
	bool CanAccess(const FGuid& CharacterId, const AOWGBuilding* Building) const;
	void ToggleDoor(AOWGPlayerController* Player, AOWGBuilding* Door);
	void InteractWithTrap(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Trap);
	bool CanSeeTrap(const AOWGBuilding& Trap, const AActor* Viewer) const;
	void TickTraps();
	void TriggerTrap(AOWGBuilding* Trap, AActor* Victim);
	void FireSiege(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Engine);
	AActor* FindSiegeTarget(const AOWGCharacter* Character, const AOWGBuilding* Engine) const;
	/** Meldet Kriege, deren Vorlaufzeit gerade abgelaufen ist, und raeumt alte Beute weg. */
	void TickWars();
	void TickLoot();
	/** Zahme Hunde schlagen an, wenn sich ein Feind naehert. */
	void TickWatchdogs();
	void MountAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal);
	void TakeHelm(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Helm);
	/** Haelt den Steuermann am Ruder, solange er dort steht. */
	void TickHelm(AOWGPlayerController* Player, AOWGCharacter* Character);
	/** Schreibt gefahrene Schiffe in die Datenbank, ohne bAll nur solche, die gerade liegen. */
	void SaveShips(bool bAll);
	AOWGShip* FindShip(const FGuid& Id) const;
	void MountBoat(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Boat);
	AOWGAnimal* SpawnTamedAnimal(const FOWGTamedAnimalRecord& Record);
	void ShowStorage(AOWGPlayerController* Player, const AOWGCharacter* Character, const AOWGBuilding* Storage) const;
	/** Rezepte mit Arbeitszeit: Zutaten ins Geraet, fertig wird es von selbst. */
	void StartJob(AOWGPlayerController* Player, AOWGCharacter* Character, FName RecipeId, const FOWGRecipeRow& Recipe);
	/** Holt Fertiges ab oder meldet den Stand. false = hier gibt es nichts zu tun, weiter mit Nachlegen */
	bool CollectJob(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item);
	/** Was bei Zerstoerung herausfaellt: Inhalt und fertige Ware. Angefangenes ist verloren. */
	TArray<FOWGItemStack> GetLootOf(const FOWGBuildingRecord& Record) const;
	void RemoveBuilding(AOWGBuilding* Building);
	/** Teile, die Halt an diesem finden oder ihm geben */
	TArray<AOWGBuilding*> GetTouching(const AOWGBuilding* Building) const;
	/** Rechnet den Halt aller Teile neu, die mit Start zusammenhaengen, und liefert, was nicht mehr haelt. */
	TArray<AOWGBuilding*> UpdateSupport(const TArray<AOWGBuilding*>& Start);
	/** Nach dem Entfernen eines Teils: Was keinen Halt mehr hat, stuerzt ein. */
	void SettleAfterRemoval(const TArray<AOWGBuilding*>& Neighbors);
	/** Ertrag nach dem Ressourcen-Multiplikator des Servers */
	int32 ScaleYield(float Count) const;

	// --- Gesellschaft
	/** Gruppe des Charakters oder, ohne Gruppe, er selbst */
	FGuid GetPartyOf(const FGuid& CharacterId) const;
	FString GetPartyName(const FGuid& Party) const;
	/** Dieselbe Partei oder verbuendet */
	bool AreFriends(const FGuid& First, const FGuid& Second) const;
	/** Nach den PvP-Regeln des Servers */
	bool CanHarm(const FGuid& Attacker, const FGuid& Victim) const;
	/** Ware, die nur andere Epochen herstellen koennen */
	bool IsForeignGoods(FName Item, FName Epoch) const;
	/** Zaehlt verbrauchte fremde Waren fuer den Aufstieg. */
	void CountForeignGoods(AOWGPlayerController* Player, const TMap<FName, int32>& Used);
	/** Merkt sich neue Gegenstaende im Inventar und meldet, was man dadurch herstellen oder bauen kann. */
	void DiscoverItems(AOWGPlayerController* Player, const AOWGCharacter* Character);
	void AddProgress(AOWGPlayerController* Player, EOWGQuestType Type, FName Target, int32 Count);
	void SetGroup(AOWGPlayerController* Player, const FGuid& Group);
	/** bRemember: Wer offline ist, liest es beim naechsten Einloggen. */
	void NotifyParty(const FGuid& Party, const FString& Message, bool bRemember = false);
	void ShowEvents(AOWGPlayerController* Player);
	/** Ob die Partei in einen Krieg verwickelt ist, auch in einen erst erklaerten */
	bool HasWar(const FGuid& Party) const;
	/** Spieler hinter Target, wenn er im Spiel und nah genug ist */
	AOWGPlayerController* FindNearbyPlayer(const AOWGCharacter* Character, const AOWGPlayerState* Target) const;

	FOWGWorldDatabase Database;
	FTimerHandle AutosaveTimer;
	FTimerHandle SurvivalTimer;
	FTimerHandle BuildingTimer;
	FTimerHandle SpoilageTimer;
	FTimerHandle MessageTimer;
	FTimerHandle MeasureTimer;
	uint64 MeasuredFrame = 0;
	double MeasuredTime = 0.0;

	UPROPERTY()
	TArray<TObjectPtr<AOWGBuilding>> Buildings;

	/** Naechster erlaubter Schuss je Geschuetz, naechste Ausloesung je Dauerfalle, naechstes Bellen je Hund */
	TMap<FGuid, double> ReadyAt;
	int64 LastWarCheck = 0;
	/** Zuletzt gesehene Jahreszeit, -1 = noch keine */
	int32 LastSeason = -1;
	FTimerHandle LivestockTimer;
	UPROPERTY()
	TMap<int32, TObjectPtr<AOWGTerrainChunk>> Chunks;

	struct FWeakTunnel
	{
		FVector Location;
		double CollapseTime = 0.0;
	};
	TArray<FWeakTunnel> WeakTunnels;
	FTimerHandle TrapTimer;

	/** Charakter -> Gruppe, auch fuer Spieler, die offline sind */
	TMap<FGuid, FGuid> Memberships;

	/** Kontonummern (Anfang des Kontos) aus Betreiber.txt und der Mieter-Datei */
	TSet<FString> Operators;
	TSet<FString> Owners;
	/** Konto -> EOWGStaffRole, im Spiel vergeben */
	TMap<FString, int32> StaffRoles;

	FString AgentUrl;
	FString AgentToken;
	/** true: Nur wer eine Eintrittskarte der Zentrale hat, kommt herein. false: Entwicklermodus */
	bool bTicketLogin = false;
	bool bAgentBusy = false;
	int32 SentEvents = 0;
	FTimerHandle AgentTimer;
	TArray<TSharedPtr<FJsonObject>> AgentEvents;
	/** Konto -> EOWGStaffRole, von der Zentrale: Betreiber und Inhaber */
	TMap<FString, int32> CentralRoles;
	/** Konten, die der Betreiber ueberall gesperrt hat */
	TSet<FString> GlobalBans;
};
