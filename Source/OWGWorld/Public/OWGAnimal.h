#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OWGTypes.h"
#include "Templates/Function.h"
#include "OWGAnimal.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
struct FOWGAnimalRow;
struct FOWGAnimalTraitRow;

/** Alle Besonderheiten eines Tiers miteinander malgenommen */
struct FOWGAnimalFactors
{
	float Health = 1.f;
	float Damage = 1.f;
	float Speed = 1.f;
	float Size = 1.f;
	float Width = 1.f;
	float Loot = 1.f;
	float Taming = 1.f;
	int32 Experience = 0;
	bool bLeads = false;
};

/** Tier oder Boss. Das Verhalten folgt aus der Kategorie in Animals.json und laeuft nur auf dem Server. */
UCLASS()
class OWGWORLD_API AOWGAnimal : public ACharacter
{
	GENERATED_BODY()

public:
	AOWGAnimal();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, vor FinishSpawning */
	void InitAnimal(FName InType, int64 InBornAt, const FOWGAnimalTraits& InTraits);
	const FOWGAnimalTraits& GetTraits() const { return Traits; }
	/** Nur Server: etwa eine neue Narbe */
	void SetTraits(const FOWGAnimalTraits& NewTraits);
	const FOWGAnimalFactors& GetFactors() const { return Factors; }
	static FOWGAnimalFactors ComputeFactors(const FOWGAnimalTraits& Traits, bool bOld);
	/** So alt, dass die Kraefte nachlassen */
	static bool IsOldAge(const FOWGAnimalRow& Row, int64 BornAt);
	bool IsOld() const { return bOld; }
	/** Nur Client: passendes Modell, sonst das gewoehnliche mit Farbe. nullptr = gibt keins */
	static UStaticMesh* FindLook(FName Type, const FOWGAnimalTraits& Traits, bool bOld, bool bYoung, FLinearColor& OutTint);
	/** Nur Server. true, wenn das Tier daran stirbt. Es merkt sich, wer es war. */
	bool ApplyHit(int32 Damage, AActor* Attacker);
	/** Nur Server: haengt fest oder taumelt */
	void Hold(double Seconds) { HeldUntil = FMath::Max(HeldUntil, GetTimeNow() + Seconds); }
	void Stun(double Seconds) { StunnedUntil = GetTimeNow() + Seconds; }
	bool IsStunned() const { return GetTimeNow() < StunnedUntil; }
	/** Hat noch nichts Boeses bemerkt */
	bool IsUnaware() const { return !Enemy.IsValid() && GetTimeNow() > AngryUntil; }
	/** Sitzt in einer Falle und laesst sich dort auch aufgeregt fuettern */
	bool IsHeld() const { return GetTimeNow() < HeldUntil; }
	/** Beim Fuettern: beruhigt sich und fasst Vertrauen */
	void GainTrust(float Amount);
	/** Nur Server: als Begleiter angreifen */
	void Assist(AActor* Target);
	/** Nur Server: jagt mit, wen ein anderer aus dem Rudel entdeckt hat */
	void Join(AActor* Target) { Enemy = Target; }
	/** Nur Server: flieht so lange vor allem */
	void Scare(double Seconds) { ScaredUntil = GetTimeNow() + Seconds; Enemy = nullptr; }
	int32 GetStrikeDamage() const;

	/** Setzt der GameMode: Biss oder Tritt gegen Spieler und andere Tiere */
	static TFunction<void(AOWGAnimal&, AActor&)> OnStrike;
	/** Setzt der GameMode: Sichtweite gegen diesen Schleichenden, 1 = ungeuebt */
	static TFunction<float(const APawn&)> GetSneakFactor;
	/** Setzt der GameMode: Figur des Besitzers, nullptr wenn er nicht da ist */
	static TFunction<APawn*(const FGuid&)> FindOwnerPawn;

	/** Setzt der GameMode: So stark riecht dieser Spieler, 1 = normal, 2 = Tiere bemerken ihn doppelt so weit */
	static TFunction<float(const APawn&)> GetScent;
	/** Setzt der GameMode: Dieses Tier hat gerade einen Spieler als Ziel gewaehlt. */
	static TFunction<void(AOWGAnimal&, AActor&)> OnAlert;
	/** Setzt der GameMode: Beute in der Naehe fuer ein hungriges Raubtier, nullptr = keine */
	static TFunction<AActor*(AOWGAnimal&)> FindPrey;
	/** Setzt der GameMode: So viel weiter jagen Raubtiere gerade, im Winter ueber 1 */
	static float HuntFactor;
	/** Setzt der GameMode: Es ist Herbst, die Hirsche sind angriffslustig. */
	static bool bRuttingSeason;

	/** Setzt der GameMode: Ist diese Art gerade unterwegs? Haengt von Tageszeit und Jahreszeit ab. */
	static TFunction<bool(const FOWGAnimalRow&)> IsAbroad;

	const FOWGAnimalRow* GetRow() const;
	FName GetType() const { return Type; }
	int32 GetHealth() const { return Health; }
	int32 GetMaxHealth() const;
	int64 GetBornAt() const { return BornAt; }
	/** Groesse in Metern, waechst mit dem Alter */
	float GetCurrentSize() const;
	bool IsYoung() const;
	/** Mit Zusatz bei Jungtieren */
	FString GetDisplayName() const;

	// --- Nur Server, gueltig bei gezaehmten Tieren
	FGuid TamedId;
	FGuid OwnerCharacter;
	int64 ProductReadyAt = 0;
	int64 FedUntil = 0;
	/** Nur kurz da, kommt nach dem Tod nicht wieder */
	bool bGuest = false;
	/** Steht gerade auf der Winterweide */
	bool bMoved = false;
	double NextCryTime = 0.0;
	bool IsTamed() const { return TamedId.IsValid(); }
	/** Folgt dem Besitzer und kaempft fuer ihn */
	bool bFollowing = false;
	/** Vertrauen beim Zaehmen, 0 bis 100 */
	float Trust = 0.f;
	double NextFeedTime = 0.0;

	/** Nur Server: Mitte des Reviers */
	FVector Home = FVector::ZeroVector;

private:
	/** Zweimal pro Sekunde: Ziel und Richtung waehlen */
	void Think();
	/** Schleichende Spieler zaehlen, als waeren sie weiter weg. */
	APawn* FindNearestPlayer(double& OutDistance) const;
	double GetTimeNow() const;
	/** Laeuft hin und schlaegt zu. false, wenn das Ziel weg oder zu weit ist. */
	bool ChaseEnemy();
	void FollowOwner(const APawn& OwnerPawn);

	/** Nur Server: rechnet das Wachstum aus dem Geburtszeitpunkt aus. */
	void UpdateGrowth();

	/** Passt Koerper und Tempo an Art und Alter an. */
	UFUNCTION()
	void OnRep_Type();
	void UpdateLook(float Size, double Bottom);

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FName Type;

	/** 0 = neugeboren, 1 = ausgewachsen */
	UPROPERTY(ReplicatedUsing = OnRep_Type)
	float Growth = 1.f;

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FOWGAnimalTraits Traits;

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	bool bOld = false;

	FOWGAnimalFactors Factors;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;

	/** Modell aus Content/OWG/Props, falls es eines gibt */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Look;

	int64 BornAt = 0;
	double NextGrowthCheck = 0.0;
	int32 Health = 1;
	FVector MoveDirection = FVector::ZeroVector;
	float ThinkIn = 0.f;
	double WanderUntil = 0.0;
	double NextAttackTime = 0.0;
	/** Nach einem Treffer: Raubtiere jagen weiter, andere Tiere fliehen. */
	double AngryUntil = 0.0;
	double HeldUntil = 0.0;
	double StunnedUntil = 0.0;
	double ScaredUntil = 0.0;
	double NextHuntTime = 0.0;
	float Regenerated = 0.f;
	TWeakObjectPtr<AActor> Enemy;
};
