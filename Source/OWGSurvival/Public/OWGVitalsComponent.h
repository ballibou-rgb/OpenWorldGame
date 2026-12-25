#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "OWGTypes.h"
#include "OWGVitalsComponent.generated.h"

/** Leben, Hunger, Durst und Ausdauer. Der Server rechnet einmal pro Sekunde, nur der Besitzer sieht die Werte. */
UCLASS()
class OWGSURVIVAL_API UOWGVitalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UOWGVitalsComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	const FOWGVitals& GetVitals() const { return Vitals; }
	float GetTemperature() const { return Temperature; }
	bool IsInSmoke() const { return bInSmoke; }

	// --- Nur Server
	void SetVitals(const FOWGVitals& NewVitals) { Vitals = NewVitals; }
	/** FeltTemperature enthaelt schon Feuer und Kleidung. StaminaFactor: wie schnell Ausdauer nachwaechst, 1 = normal */
	void TickSecond(float FeltTemperature, bool bNewInSmoke, float StaminaFactor);
	void Eat(int32 Food, int32 Water);
	/** false, wenn die Ausdauer nicht reicht */
	bool SpendStamina(float Amount);
	void ApplyDamage(float Damage);
	bool IsDead() const { return Vitals.Health <= 0.f; }

private:
	UPROPERTY(Replicated)
	FOWGVitals Vitals;

	UPROPERTY(Replicated)
	float Temperature = 15.f;

	UPROPERTY(Replicated)
	bool bInSmoke = false;
};
