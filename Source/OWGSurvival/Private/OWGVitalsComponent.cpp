#include "OWGVitalsComponent.h"

#include "Net/UnrealNetwork.h"

namespace
{
	float Clamp100(float Value)
	{
		return FMath::Clamp(Value, 0.f, 100.f);
	}
}

UOWGVitalsComponent::UOWGVitalsComponent()
{
	SetIsReplicatedByDefault(true);
}

void UOWGVitalsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UOWGVitalsComponent, Vitals, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOWGVitalsComponent, Temperature, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UOWGVitalsComponent, bInSmoke, COND_OwnerOnly);
}

void UOWGVitalsComponent::TickSecond(float FeltTemperature, bool bNewInSmoke)
{
	constexpr float FoodPerSecond = 100.f / (40.f * 60.f);  // satt fuer 40 Minuten
	constexpr float WaterPerSecond = 100.f / (25.f * 60.f); // nicht durstig fuer 25 Minuten
	constexpr float FreezingBelow = 0.f;
	constexpr float HotAbove = 35.f;

	Temperature = FeltTemperature;
	bInSmoke = bNewInSmoke;

	const bool bFreezing = FeltTemperature < FreezingBelow;
	Vitals.Food = Clamp100(Vitals.Food - FoodPerSecond * (bFreezing ? 2.f : 1.f));
	Vitals.Water = Clamp100(Vitals.Water - WaterPerSecond * (FeltTemperature > HotAbove ? 2.5f : 1.f));

	float HealthChange = 0.f;
	HealthChange -= Vitals.Food <= 0.f ? 0.3f : 0.f;
	HealthChange -= Vitals.Water <= 0.f ? 0.5f : 0.f;
	HealthChange -= bFreezing ? FMath::Min(1.f, (FreezingBelow - FeltTemperature) * 0.05f) : 0.f;
	HealthChange -= bInSmoke ? 1.5f : 0.f;
	if (HealthChange == 0.f && Vitals.Food > 30.f && Vitals.Water > 30.f)
	{
		HealthChange = 0.4f;
	}
	Vitals.Health = Clamp100(Vitals.Health + HealthChange);

	const bool bExhausted = Vitals.Food <= 0.f || Vitals.Water <= 0.f;
	Vitals.Stamina = Clamp100(Vitals.Stamina + (bExhausted ? 2.f : 6.f));
}

void UOWGVitalsComponent::Eat(int32 Food, int32 Water)
{
	Vitals.Food = Clamp100(Vitals.Food + Food);
	Vitals.Water = Clamp100(Vitals.Water + Water);
}

bool UOWGVitalsComponent::SpendStamina(float Amount)
{
	if (Vitals.Stamina < Amount)
	{
		return false;
	}
	Vitals.Stamina -= Amount;
	return true;
}

void UOWGVitalsComponent::ApplyDamage(float Damage)
{
	Vitals.Health = Clamp100(Vitals.Health - Damage);
}
