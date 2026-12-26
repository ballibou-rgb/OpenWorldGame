#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OWGTypes.h"
#include "OWGCharacter.generated.h"

class AOWGBuilding;
class UInputAction;
class UInputMappingContext;
class UOWGInventoryComponent;
class UOWGVitalsComponent;
class USpringArmComponent;
class UPointLightComponent;
class UStaticMeshComponent;
struct FInputActionValue;
struct FOWGItemRow;

/**
 * Spielfigur in Third-Person-Sicht. Die Bewegung laeuft ueber UCharacterMovementComponent:
 * Der Client sagt sie voraus, der Server prueft und korrigiert sie.
 */
UCLASS()
class OPENWORLDGAME_API AOWGCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	explicit AOWGCharacter(const FObjectInitializer& Initializer);

	/** Weder auf einem Tier noch auf einem Boot */
	bool IsOnFoot() const { return Mount.IsNone(); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nur Server */
	void SetIdentity(const FOWGCharacterSummary& Summary);

	UOWGInventoryComponent* GetInventory() const { return Inventory; }
	UOWGVitalsComponent* GetVitals() const { return Vitals; }

	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	// --- Reiten und Boote, nur Server
	/** Aendert Aussehen und Tempo. MountId ist eine ID aus Animals oder Buildables, None = zu Fuss. */
	void SetMount(FName MountId, const FOWGAnimalTraits& Traits = FOWGAnimalTraits(), bool bOld = false);
	void SetMoveSpeed(float Speed);
	TOptional<FOWGTamedAnimalRecord> RiddenAnimal;
	TOptional<FOWGBuildingRecord> SailedBoat;

	/** Steuerruder, an dem die Figur steht. Setzt nur der Server, sieht nur der Spieler selbst. */
	UPROPERTY(ReplicatedUsing = OnRep_Helm)
	TObjectPtr<AOWGBuilding> Helm;

	/** Nur Server */
	bool bSprinting = false;

	// --- Kampf, nur Server
	bool bBlocking = false;
	/** Der Spieler hat selbst gewaehlt, was er in der Hand haelt. Dann greift er im Kampf nicht von allein zu etwas anderem. */
	bool bChoseHand = false;
	double BlockStart = 0.0;
	double DodgeUntil = 0.0;
	double StaggerUntil = 0.0;
	double DrawStart = 0.0;
	double NextAttackTime = 0.0;

	/** Ausweichrolle, auf Server und eigenem Client gleich */
	void Roll(const FVector& Direction);

	/** Nur Server: So lange haengt die Figur in einer Falle fest. */
	double HeldUntil = 0.0;
	/** Gift, das noch wirkt, als Schaden */
	float Poison = 0.f;
	/** Wirkung von Traenken: Name und Ende in Serverzeit */
	TMap<FName, double> Effects;
	double NextFishTime = 0.0;
	/** Blutet bis dahin */
	double BleedUntil = 0.0;
	/** Ab dann starrt man vor Dreck */
	double DirtyAt = 0.0;
	double NextHornTime = 0.0;
	double NextFalconTime = 0.0;
	FName LastBiome;
	/** Nur Server: uebertraegt dem eigenen Client, was gerade wirkt. */
	void SetShownEffects(const TArray<FName>& Names);
	const TArray<FName>& GetShownEffects() const { return ShownEffects; }
	/** Nur Server: haengt einen Karren hinter das Reittier. */
	void SetCart(bool bCart);
	FString LastWeather;
	/** Nur Server: steilster Hang, den die Figur hinaufkommt */
	void SetClimbAngle(float Degrees);

	/** Nur Server: begrenzt, wie schnell ein Spieler zuschlagen kann */
	double LastInteractTime = -1.0;

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void CreateInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void RequestInteract();
	/** Mausrad: Kamera heran und weg, beim Bauen dreht es das Teil */
	void ZoomIn();
	void ZoomOut();
	void Zoom(int32 Step);
	float GetCameraDistance() const;
	/** Taste Q */
	void SelectNextItem();
	/** Tasten 1 bis 9: Feld der Schnellleiste, 0: Hand leeren */
	void SelectSlot(const FInputActionValue& Value);
	void UseSelectedItem();
	void Demolish();
	void Dismount();
	void StartSprinting();
	void StopSprinting();
	void StartSneaking();
	void StopSneaking();
	void RotatePreview();
	void CancelPreview();
	void StartAttack();
	void ReleaseAttack();
	void HeavyAttack();
	void StartBlock();
	void StopBlock();
	void StopMoving();
	/** Beides -1, 0 oder 1 */
	void Steer(int32 Throttle, int32 Turn);
	/** Zuletzt an den Server geschickt: Fahrt und Ruder */
	FIntPoint SentSteering = FIntPoint(0, 0);
	/** Springt oder rollt beim Blocken zur Seite */
	void JumpOrDodge();
	void CommandPets();
	/** Punkt im Gelaende, auf den der Spieler schaut. false, wenn er nichts Grabbares trifft */
	bool AimAtTerrain(FVector& OutPoint) const;
	void UpdatePreview();
	/** Schwimmen: hoeher springen, Boote auf der Wasseroberflaeche zeigen */
	void UpdateFloating();
	bool bOnBoat = false;
	double MountHeight = 0.0;
	double ShownLift = 0.0;
	void ToggleMenu();
	void ToggleMap();
	void TogglePause();
	void OpenWorldChat();
	void OpenAllyChat();
	void RequestPlayers();
	void ToggleStats();
	void ToggleBuildMenu();
	void ToggleInventory();
	void ToggleSnapping();
	void TurnPreview(int32 Steps);
	FName GetSelectedItem() const;
	void ChangeSelection(int32 Step);

	/** Ohne Ziel: Was getroffen wird, bestimmt allein der Server. */
	UFUNCTION(Server, Reliable)
	void ServerInteract(FName SelectedItem);

	UFUNCTION(Server, Reliable)
	void ServerSteer(int32 Throttle, int32 Turn);

	UFUNCTION(Server, Reliable)
	void ServerAttack(bool bHeavy);

	/** Spannen beginnt und endet auf dem Server, damit niemand sofort voll gespannt schiesst. */
	UFUNCTION(Server, Reliable)
	void ServerStartDraw();
	UFUNCTION(Server, Reliable)
	void ServerShoot(FVector Direction);

	UFUNCTION(Server, Reliable)
	void ServerSetBlocking(bool bNewBlocking);
	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);
	UFUNCTION(Server, Reliable)
	void ServerDodge(FVector Direction);
	UFUNCTION(Server, Reliable)
	void ServerCommandPets();
	UFUNCTION(Server, Reliable)
	void ServerDig(FVector Point, bool bFill);

	bool bWantsBlock = false;

	UFUNCTION()
	void OnRep_Helm();
	UFUNCTION()
	void OnRep_Appearance();
	UFUNCTION()
	void OnRep_MoveSpeed();
	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FOWGAnimalTraits MountTraits;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	bool bMountOld = false;

	/** Fackel und Laterne in der Hand */
	void UpdateHandLight();
	/** Hebt das Modell der Figur an, etwa auf ein Reittier. 0 = steht auf dem Boden */
	void LiftModel(double Lift);
	/** Zeigt allen, was in den Haenden steckt. */
	void UpdateHeldItems();
	/** Zuletzt gezeigt, die Zeilen selbst leben in den Datentabellen */
	const FOWGItemRow* ShownMain = nullptr;
	const FOWGItemRow* ShownOff = nullptr;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Face;

	/** Die rechte Hand: neben dem Platzhalter oder am Skelett der Figur */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> HeldRoot;

	/** Vorschau von Treppen, Schraegen und Leitern */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> PreviewPieces;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> HeldHandle;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> HeldHead;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> HeldShield;

	UPROPERTY(Replicated)
	TArray<FName> ShownEffects;

	UPROPERTY(ReplicatedUsing = OnRep_MoveSpeed)
	float ClimbAngle = 45.f;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> HandLight;

	UFUNCTION()
	void OnRep_Cart();

	UPROPERTY(ReplicatedUsing = OnRep_Cart)
	bool bHasCart = false;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CartMesh;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FName Epoch;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	bool bFemale = false;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FName Mount;

	/** Kommt vom Server, damit die Vorhersage des Clients mit demselben Tempo rechnet. */
	UPROPERTY(ReplicatedUsing = OnRep_MoveSpeed)
	float MoveSpeed = 450.f;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> MountMesh;

	/** Nur beim eigenen Client sichtbar */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> PreviewMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOWGInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOWGVitalsComponent> Vitals;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InputMapping;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextItemAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SlotAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ZoomInAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ZoomOutAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> UseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DemolishAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DismountAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SneakAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AttackAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> HeavyAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PetAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MapAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> WorldChatAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> AllyChatAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PlayersAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> StatsAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BuildMenuAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InventoryAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SnapAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RotateAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CancelAction;
};
