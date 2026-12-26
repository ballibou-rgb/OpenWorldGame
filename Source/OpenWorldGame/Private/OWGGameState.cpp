#include "OWGGameState.h"

#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "OWGBiomeMap.h"

void AOWGGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGGameState, TimeOffset);
	DOREPLIFETIME(AOWGGameState, DaySeconds);
	DOREPLIFETIME(AOWGGameState, DaysPerSeason);
	DOREPLIFETIME(AOWGGameState, Groups);
	DOREPLIFETIME(AOWGGameState, Relations);
	DOREPLIFETIME(AOWGGameState, WorldCode);
	DOREPLIFETIME(AOWGGameState, WorldSide);
	DOREPLIFETIME(AOWGGameState, ServerMessage);
	DOREPLIFETIME(AOWGGameState, ServerTicks);
	DOREPLIFETIME(AOWGGameState, Era);
}

double AOWGGameState::GetWorldTime() const
{
	return GetServerWorldTimeSeconds() + TimeOffset;
}

float AOWGGameState::GetHour() const
{
	return float(FMath::Fmod(GetWorldTime() / DaySeconds, 1.0) * 24.0);
}

int32 AOWGGameState::GetDay() const
{
	return FMath::FloorToInt32(GetWorldTime() / DaySeconds) + 1;
}

EOWGSeason AOWGGameState::GetSeason() const
{
	return EOWGSeason(((GetDay() - 1) / DaysPerSeason) % 4);
}

bool AOWGGameState::IsNight() const
{
	const float Hour = GetHour();
	return Hour < 6.f || Hour > 20.f;
}

const FOWGGroup* AOWGGameState::FindGroup(const FGuid& Id) const
{
	return Groups.FindByPredicate([&](const FOWGGroup& Group) { return Group.Id == Id; });
}

const FOWGRelationEntry* AOWGGameState::FindRelation(const FGuid& First, const FGuid& Second) const
{
	return Relations.FindByPredicate([&](const FOWGRelationEntry& Entry) { return Entry.Connects(First, Second); });
}

EOWGRelation AOWGGameState::GetRelation(const FGuid& First, const FGuid& Second) const
{
	const FOWGRelationEntry* Entry = FindRelation(First, Second);
	return Entry ? Entry->Relation : EOWGRelation::Neutral;
}

bool AOWGGameState::IsAtWar(const FGuid& First, const FGuid& Second) const
{
	const FOWGRelationEntry* Entry = FindRelation(First, Second);
	return Entry && Entry->IsWarActive(FDateTime::UtcNow().ToUnixTimestamp());
}

void AOWGGameState::SetWorld(const FString& Code, int32 Side)
{
	WorldSide = Side;
	WorldCode = Code;
	OnRep_WorldCode();
}

void AOWGGameState::OnRep_WorldCode()
{
	OWGBiomeMap::Generate(WorldCode, WorldSide);
	WeatherSeed = OWGWeather::MakeSeed(WorldCode);
}

FOWGWeather AOWGGameState::GetWeather(const FVector& Location) const
{
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Location));
	return Biome ? OWGWeather::Get(WeatherSeed, GetWorldTime(), Location, *Biome, int32(GetSeason()), GetHour()) : FOWGWeather();
}

void AOWGGameState::MulticastLightning_Implementation(FVector Location)
{
	OnLightning.Broadcast(Location);
}
