#include "OWGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/DateTime.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGResourceNode.h"
#include "OWGVitalsComponent.h"

namespace
{
	bool Chance(float Percent)
	{
		return FMath::FRand() * 100.f < Percent;
	}

	double GetTop(const AOWGBuilding& Building)
	{
		return Building.GetActorLocation().Z + Building.GetRow()->SizeZ * 100.0;
	}
}

// ---------------------------------------------------------------- Blitze

void AOWGGameMode::TickLightning()
{
	// Nur dort, wo jemand ist. Verlassene Gegenden brennen nicht heimlich ab.
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		const AOWGCharacter* Character = It->GetPawn<AOWGCharacter>();
		if (Character)
		{
			const FVector Location = Character->GetActorLocation();
			const float Storm = GetWorldState()->GetWeather(Location).Storm;
			if (Storm > 0.f && Chance(Storm * OWGSettings::Get(TEXT("LightningPerMinute")) / 60.f * 100.f))
			{
				StrikeLightning(Location);
			}
		}
	}
}

void AOWGGameMode::StrikeLightning(const FVector& Around)
{
	// Alles, was herausragt, ist ein moegliches Ziel. Die Hoehe zaehlt im Quadrat, ein Turm also viel mehr als ein Mensch.
	// Der freie Boden bekommt auch ein Gewicht, damit nicht jeder Blitz etwas trifft.
	const double Radius = OWGSettings::Get(TEXT("LightningRadius")) * 100.0;
	const double Angle = FMath::FRandRange(0.0, 360.0);
	const FVector Point = Around + FRotator(0.0, Angle, 0.0).Vector() * FMath::Sqrt(FMath::FRandRange(0.0, 1.0)) * Radius;
	constexpr double Reach = 4000.0;     // so weit zieht etwas Hohes den Blitz an
	constexpr double GroundWeight = 9.0; // wie ein 3 m hoher Gegenstand
	AActor* Target = nullptr;
	double TotalWeight = GroundWeight;
	auto Consider = [&](AActor* Actor, double Top)
	{
		if (FVector::Dist2D(Actor->GetActorLocation(), Point) < Reach)
		{
			const double Weight = FMath::Max(0.0, Top / 100.0) * FMath::Max(0.0, Top / 100.0);
			TotalWeight += Weight;
			if (FMath::FRandRange(0.0, TotalWeight) < Weight)
			{
				Target = Actor;
			}
		}
	};
	for (AOWGBuilding* Building : Buildings)
	{
		Consider(Building, GetTop(*Building));
	}
	for (TActorIterator<AOWGResourceNode> It(GetWorld()); It; ++It)
	{
		if (!It->IsDepleted() && It->GetRow()->bIsTree)
		{
			Consider(*It, (It->GetRow()->Height + It->GetRow()->CrownHeight) * 100.0);
		}
	}
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		AOWGCharacter* Character = It->GetPawn<AOWGCharacter>();
		if (Character && !IsUnderRoof(Character))
		{
			Consider(Character, Character->GetActorLocation().Z + 90.0);
		}
	}

	GetWorldState()->MulticastLightning(Target ? Target->GetActorLocation() : Point);
	if (AOWGCharacter* Character = Cast<AOWGCharacter>(Target))
	{
		// Am Schaden vorbei, den die Ruestung mindert: Metall schuetzt nicht vor Blitzen.
		AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
		Player->ClientNotify(TEXT("Du wurdest vom Blitz getroffen!"));
		Character->GetVitals()->ApplyDamage(OWGSettings::Get(TEXT("LightningDamage")));
		if (Character->GetVitals()->IsDead())
		{
			KillPlayer(Player, Character);
		}
	}
	else if (AOWGResourceNode* Tree = Cast<AOWGResourceNode>(Target))
	{
		Tree->SetDepleted(true);
		ScheduleRespawn(Tree, float(Tree->GetRow()->RespawnSeconds) * OWGSettings::Get(TEXT("ResourceRespawnFactor")));
		Database.SaveDepletedNode(Tree->GetNodeId(), FDateTime::UtcNow().ToUnixTimestamp());
	}
	else if (AOWGBuilding* Building = Cast<AOWGBuilding>(Target))
	{
		FOWGBuildingRecord Record = Building->GetRecord();
		Record.Health -= FMath::RoundToInt32(OWGSettings::Get(TEXT("LightningBuildingDamage")));
		if (Record.Health <= 0)
		{
			NotifyParty(GetPartyOf(Record.Owner), FString::Printf(TEXT("Blitzschlag hat zerstört: %s"), *Building->GetRow()->DisplayName), /*bRemember*/ true);
			DestroyBuilding(Building);
			return;
		}
		UpdateBuilding(Building, Record);
		SetOnFire(Building, TEXT("Blitzschlag"));
	}
}

// ---------------------------------------------------------------- Feuer

void AOWGGameMode::SetOnFire(AOWGBuilding* Building, const TCHAR* Cause)
{
	FOWGBuildingRecord Record = Building->GetRecord();
	if (Record.bBurning || Building->GetRow()->Flammability <= 0.f)
	{
		return;
	}
	Record.bBurning = true;
	UpdateBuilding(Building, Record);
	NotifyParty(GetPartyOf(Record.Owner), FString::Printf(TEXT("Es brennt: %s (%s)"), *Building->GetRow()->DisplayName, Cause), /*bRemember*/ true);
}

void AOWGGameMode::Extinguish(AOWGBuilding* Building)
{
	FOWGBuildingRecord Record = Building->GetRecord();
	Record.bBurning = false;
	UpdateBuilding(Building, Record);
}

void AOWGGameMode::TickFire()
{
	constexpr double BurnReach = 250.0;
	const float SpreadChance = OWGSettings::Get(TEXT("FireSpreadChance"));

	// Der Brand veraendert die Liste der Bauteile, deshalb erst sammeln und vor jedem Schritt pruefen, ob es das Teil noch gibt.
	TArray<TWeakObjectPtr<AOWGBuilding>> Burning;
	TArray<TWeakObjectPtr<AOWGBuilding>> Sparking;
	for (AOWGBuilding* Building : Buildings)
	{
		if (Building->IsBurning())
		{
			Burning.Add(Building);
		}
		else if (Building->IsLit() && Building->GetRow()->Function == EOWGBuildFunction::OpenFire)
		{
			Sparking.Add(Building);
		}
	}

	for (const TWeakObjectPtr<AOWGBuilding>& Entry : Sparking)
	{
		if (Entry.IsValid())
		{
			for (AOWGBuilding* Neighbor : GetTouching(Entry.Get()))
			{
				if (Chance(OWGSettings::Get(TEXT("SparkChance")) * Neighbor->GetRow()->Flammability))
				{
					SetOnFire(Neighbor, TEXT("Funkenflug"));
				}
			}
		}
	}

	for (const TWeakObjectPtr<AOWGBuilding>& Entry : Burning)
	{
		AOWGBuilding* Building = Entry.Get();
		if (!IsValid(Building) || !Building->IsBurning())
		{
			continue;
		}
		for (AOWGBuilding* Neighbor : GetTouching(Building))
		{
			if (Chance(SpreadChance * Neighbor->GetRow()->Flammability))
			{
				SetOnFire(Neighbor, TEXT("Feuer greift über"));
			}
		}
		for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
		{
			AOWGCharacter* Character = It->GetPawn<AOWGCharacter>();
			if (Character && FVector::Dist(Character->GetActorLocation(), Building->GetActorLocation()) < BurnReach && !HasEffect(Character, TEXT("FireProof")))
			{
				DamagePlayer(Character, OWGSettings::Get(TEXT("FirePlayerDamage")));
			}
		}

		FOWGBuildingRecord Record = Building->GetRecord();
		Record.Health -= FMath::RoundToInt32(OWGSettings::Get(TEXT("FireTickDamage")));
		if (Record.Health > 0)
		{
			UpdateBuilding(Building, Record);
			continue;
		}
		NotifyParty(GetPartyOf(Record.Owner), FString::Printf(TEXT("Abgebrannt: %s"), *Building->GetRow()->DisplayName), /*bRemember*/ true);
		DestroyBuilding(Building);
	}
}

// ---------------------------------------------------------------- Regen

void AOWGGameMode::TickRain()
{
	constexpr float WateringRain = 0.25f;
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	for (AOWGBuilding* Building : Buildings)
	{
		FOWGBuildingRecord Record = Building->GetRecord();
		const EOWGBuildFunction Function = Building->GetRow()->Function;
		const bool bThirsty = Function == EOWGBuildFunction::Field && !Record.Crop.IsNone() && !Record.bWatered && Record.RipeAt > Now;
		const bool bFlame = Building->IsLit() && (Function == EOWGBuildFunction::OpenFire || Function == EOWGBuildFunction::Light);
		if (!bThirsty && !bFlame && !Record.bBurning)
		{
			continue;
		}
		// Ein Aquaedukt bewaessert, was in seiner Naehe waechst.
		if (bThirsty && IsBuildingNear(Building->GetActorLocation(), OWGSettings::Get(TEXT("AqueductMeters")) * 100.0, [](const AOWGBuilding& Other) { return Other.GetRecord().Type == TEXT("AqueductArch"); }))
		{
			Record.bWatered = true;
			Record.RipeAt = Now + int64((Record.RipeAt - Now) * OWGSettings::Get(TEXT("WateringFactor")));
			UpdateBuilding(Building, Record);
			continue;
		}
		const FOWGWeather Weather = GetWorldState()->GetWeather(Building->GetActorLocation());
		if (Weather.Rain <= 0.f || Weather.bSnow || IsCovered(FVector(Building->GetActorLocation().X, Building->GetActorLocation().Y, GetTop(*Building) + 10.0), Building))
		{
			continue;
		}

		const bool bPutOut = Chance(Weather.Rain * OWGSettings::Get(TEXT("RainExtinguishChance")));
		if (bThirsty && Weather.Rain > WateringRain)
		{
			Record.bWatered = true;
			Record.RipeAt = Now + int64((Record.RipeAt - Now) * OWGSettings::Get(TEXT("WateringFactor")));
		}
		else if (bPutOut && (bFlame || Record.bBurning))
		{
			Record.bBurning = false;
			Record.FuelUntil = bFlame ? Now : Record.FuelUntil;
		}
		else
		{
			continue;
		}
		UpdateBuilding(Building, Record);
	}
}
