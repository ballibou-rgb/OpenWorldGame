#include "OWGVitalsComponent.h"

#include "Net/UnrealNetwork.h"
#include "OWGDataSubsystem.h"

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

void UOWGVitalsComponent::TickSecond(float FeltTemperature, bool bNewInSmoke, float StaminaFactor)
{
	using OWGSettings::Get;
	const float FoodPerSecond = 100.f / (Get(TEXT("FoodMinutes")) * 60.f);
	const float WaterPerSecond = 100.f / (Get(TEXT("WaterMinutes")) * 60.f);
	const float FreezingBelow = Get(TEXT("FreezingBelow"));

	Temperature = FeltTemperature;
	bInSmoke = bNewInSmoke;

	const bool bFreezing = FeltTemperature < FreezingBelow;
	const bool bHot = FeltTemperature > Get(TEXT("HotAbove"));
	Vitals.Food = Clamp100(Vitals.Food - FoodPerSecond * (bFreezing ? Get(TEXT("ColdFoodFactor")) : 1.f));
	Vitals.Water = Clamp100(Vitals.Water - WaterPerSecond * (bHot ? Get(TEXT("HeatWaterFactor")) : 1.f));

	float HealthChange = 0.f;
	HealthChange -= Vitals.Food <= 0.f ? Get(TEXT("HungerDamage")) : 0.f;
	HealthChange -= Vitals.Water <= 0.f ? Get(TEXT("ThirstDamage")) : 0.f;
	HealthChange -= bFreezing ? FMath::Min(Get(TEXT("MaxColdDamage")), (FreezingBelow - FeltTemperature) * 0.05f) : 0.f;
	HealthChange -= bInSmoke ? Get(TEXT("SmokeDamage")) : 0.f;
	const float RegenAbove = Get(TEXT("RegenAbove"));
	if (HealthChange == 0.f && Vitals.Food > RegenAbove && Vitals.Water > RegenAbove)
	{
		HealthChange = Get(TEXT("HealthRegen"));
	}
	Vitals.Health = Clamp100(Vitals.Health + HealthChange);

	const bool bExhausted = Vitals.Food <= 0.f || Vitals.Water <= 0.f;
	Vitals.Stamina = Clamp100(Vitals.Stamina + (bExhausted ? Get(TEXT("StaminaRegenExhausted")) : Get(TEXT("StaminaRegen"))) * StaminaFactor);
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
