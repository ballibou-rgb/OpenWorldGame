#include "OWGGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/DateTime.h"
#include "OWGAnimal.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGLand.h"
#include "OWGMaster.h"
#include "OWGPlacement.h"
#include "OWGPlayerController.h"
#include "OWGServerConfig.h"
#include "OWGSmokeCloud.h"
#include "OWGVitalsComponent.h"

// Alltag: Zustaende der Figur, Futter und Nachwuchs, Ratten, Schloesser, Reparieren, besondere Gegenstaende. Vorgabe: Docs/Spielsystem/4-feinschliff.md.

namespace
{
	const FOWGItemRow* FindGoods(FName Item)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		return Data.Find<FOWGItemRow>(Data.Items, Item);
	}

	bool Roll(float Percent)
	{
		return FMath::FRand() * 100.f < Percent;
	}

	bool IsFodder(const FOWGItemRow& Row, FName Item, EOWGDiet Diet)
	{
		const bool bMeat = Row.Group == TEXT("RawMeat") || Row.Group == TEXT("RawFish");
		const bool bPlant = Row.Category == EOWGItemCategory::Crop || Item == TEXT("Straw") || Item == TEXT("Grass") || Item == TEXT("AnimalFeed");
		return Diet == EOWGDiet::Meat ? bMeat : Diet == EOWGDiet::Plants ? bPlant : bMeat || bPlant;
	}

	bool IsLootType(FName Type)
	{
		return Type == TEXT("LootSack") || Type == TEXT("Grave");
	}

	/** Der Schluessel traegt die ID des Bauteils. */
	bool HasKey(const AOWGCharacter* Character, const AOWGBuilding* Building)
	{
		const FName Id(*Building->GetRecord().Id.ToString());
		return Character->GetInventory()->GetStacks().ContainsByPredicate([&](const FOWGItemStack& Stack) { return Stack.Item == TEXT("Key") && Stack.Note == Id; });
	}

	const TCHAR* DescribeDirection(const FVector& Way)
	{
		// Osten ist +X, Sueden ist +Y, wie auf der Karte.
		static const TCHAR* const Names[] = { TEXT("Osten"), TEXT("Südosten"), TEXT("Süden"), TEXT("Südwesten"), TEXT("Westen"), TEXT("Nordwesten"), TEXT("Norden"), TEXT("Nordosten") };
		const int32 Step = FMath::RoundToInt32(Way.Rotation().Yaw / 45.0);
		return Names[(Step % 8 + 8) % 8];
	}
}

// ---------------------------------------------------------------- Zustaende

void AOWGGameMode::GiveEffect(AOWGPlayerController* Player, AOWGCharacter* Character, FName Effect, double Seconds) const
{
	const double Until = GetWorld()->GetTimeSeconds() + Seconds;
	const bool bNew = !HasEffect(Character, Effect);
	double& Stored = Character->Effects.FindOrAdd(Effect);
	Stored = FMath::Max(Stored, Until);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGEffectRow* Row = bNew ? Data.Find<FOWGEffectRow>(Data.Effects, Effect) : nullptr;
	if (Row && !Row->Message.IsEmpty())
	{
		Player->ClientNotify(Row->Message);
	}
}

void AOWGGameMode::TickCondition(AOWGPlayerController* Player, AOWGCharacter* Character, float Felt, bool bInSmoke, bool bSwimming)
{
	constexpr double Moment = 2.5; // etwas laenger als ein Takt, damit nichts flackert
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Location = Character->GetActorLocation();
	UOWGVitalsComponent* Vitals = Character->GetVitals();
	const bool bOutside = !IsUnderRoof(Character);
	const bool bFire = IsBuildingNear(Location, OWGSettings::Get(TEXT("FireRadius")), [](const AOWGBuilding& Building) { return Building.IsLit(); });

	if (Felt < OWGSettings::Get(TEXT("FreezingBelow")))
	{
		GiveEffect(Player, Character, TEXT("Freezing"), Moment);
	}
	if (Felt > OWGSettings::Get(TEXT("HotAbove")))
	{
		GiveEffect(Player, Character, TEXT("Overheated"), Moment);
	}
	if (bInSmoke)
	{
		GiveEffect(Player, Character, TEXT("Smoke"), Moment);
	}

	// Naesse: Regen und Schwimmen, am Feuer trocknet man schnell.
	const FOWGWeather Weather = GetWorldState()->GetWeather(Location);
	if (bSwimming || (bOutside && Weather.Rain > 0.2f && !Weather.bSnow && !Character->GetInventory()->GetWorn(EOWGEquipSlot::Cloak)))
	{
		GiveEffect(Player, Character, TEXT("Wet"), OWGSettings::Get(TEXT("WetSeconds")));
	}
	else if (bFire && !bSwimming)
	{
		Character->Effects.Remove(TEXT("Wet"));
	}

	// Schmutz sammelt sich mit der Zeit und beim Zerlegen an.
	if (Character->DirtyAt <= 0.0)
	{
		Character->DirtyAt = Now + OWGSettings::Get(TEXT("CleanMinutes")) * 60.0;
	}
	if (Now > Character->DirtyAt)
	{
		GiveEffect(Player, Character, TEXT("Dirty"), Moment);
	}

	if (Now < Character->BleedUntil)
	{
		GiveEffect(Player, Character, TEXT("Bleeding"), Moment);
		Vitals->ApplyDamage(OWGSettings::Get(TEXT("BleedPerSecond")));
		if (Now > Character->DirtyAt && Roll(1.f))
		{
			GiveEffect(Player, Character, TEXT("Sick"), OWGSettings::Get(TEXT("SickMinutes")) * 60.0);
		}
	}
	if (Character->Poison > 0.f)
	{
		GiveEffect(Player, Character, TEXT("Poisoned"), Moment);
	}

	// Therme waermt und heilt, der Prunkbau und Banner machen Mut.
	if (IsBuildingNear(Location, OWGSettings::Get(TEXT("FireRadius")), [](const AOWGBuilding& Building) { return Building.IsLit() && Building.GetRecord().Type == TEXT("Thermae"); }))
	{
		GiveEffect(Player, Character, TEXT("Warm"), 1200.0);
		Vitals->ApplyDamage(-1.f);
	}
	if (IsBuildingNear(Location, 4000.0, [](const AOWGBuilding& Building) { return Building.GetRecord().Type == TEXT("GrandCathedral") || Building.GetRecord().Type == TEXT("WarBanner"); }))
	{
		GiveEffect(Player, Character, TEXT("Morale"), Moment);
	}
	if (HasEffect(Character, TEXT("Weakness")) && Vitals->GetVitals().Stamina > 80.f)
	{
		Vitals->SpendStamina(Vitals->GetVitals().Stamina - 80.f);
	}

	// Kette und Krone wirken, solange man sie traegt.
	for (int32 Slot = 1; Slot < int32(EOWGEquipSlot::Count); ++Slot)
	{
		const FOWGItemRow* Worn = Character->GetInventory()->GetWorn(EOWGEquipSlot(Slot));
		if (Worn && !Worn->Effect.IsNone())
		{
			GiveEffect(Player, Character, Worn->Effect, Moment);
		}
	}

	TArray<FName> Shown;
	for (const TPair<FName, double>& Pair : Character->Effects)
	{
		if (Now < Pair.Value)
		{
			Shown.Add(Pair.Key);
		}
	}
	Character->SetShownEffects(Shown);

	const FName Biome = OWGBiomeMap::GetBiomeAt(Location);
	if (Biome != Character->LastBiome)
	{
		Character->LastBiome = Biome;
		if (Biome == TEXT("Wasteland"))
		{
			AddProgress(Player, EOWGQuestType::Discover, Biome, 1);
		}
	}
}

float AOWGGameMode::GetStaminaFactor(const AOWGPlayerController* Player, const AOWGCharacter* Character) const
{
	float Factor = 1.f + GetSkillBonus(Player, TEXT("Endurance"));
	Factor += HasEffect(Character, TEXT("Vigor")) || HasEffect(Character, TEXT("Royal")) ? OWGSettings::Get(TEXT("PotionVigor")) : 0.f;
	Factor += HasEffect(Character, TEXT("WellFed")) ? 0.25f : 0.f;
	Factor += HasEffect(Character, TEXT("Morale")) ? 0.15f : 0.f;
	for (const TCHAR* Burden : { TEXT("Freezing"), TEXT("Sick"), TEXT("Smoke") })
	{
		Factor *= HasEffect(Character, Burden) ? 0.5f : 1.f;
	}
	return Factor;
}

void AOWGGameMode::HandleFall(AOWGCharacter* Character, double Speed)
{
	constexpr double SafeSpeed = 950.0; // etwa 4,5 m
	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	const FVector Location = Character->GetActorLocation();
	if (!Player || !Player->ActiveCharacter.IsSet() || Speed < SafeSpeed || Character->RiddenAnimal.IsSet() || OWGLand::GetWaterDepth(Location.X, Location.Y) > 0.0)
	{
		return;
	}
	const float Damage = float(Speed - SafeSpeed) * OWGSettings::Get(TEXT("FallDamage")) * (1.f - GetSkillBonus(Player, TEXT("Climbing")));
	TrainSkill(Player, TEXT("Climbing"));
	Character->GetVitals()->ApplyDamage(Damage);
	Player->ClientNotify(TEXT("Harter Aufprall."));
}

void AOWGGameMode::AnnounceWeather(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	const FString Weather = GetWorldState()->GetWeather(Character->GetActorLocation()).GetName();
	if (Weather == Character->LastWeather)
	{
		return;
	}
	Character->LastWeather = Weather;
	if (Weather == TEXT("Gewitter"))
	{
		Player->ClientNotify(TEXT("Ein Gewitter zieht auf. Metall und hohe Türme ziehen den Blitz an."));
	}
	else if (Weather == TEXT("Sandsturm"))
	{
		Player->ClientNotify(TEXT("Ein Sandsturm verdunkelt den Horizont. Suche sofort Schutz!"));
	}
	else if (Weather == TEXT("Schneesturm"))
	{
		Player->ClientNotify(TEXT("Der Schnee kommt waagerecht. Wer jetzt kein Dach hat, findet keins mehr."));
	}
}

// ---------------------------------------------------------------- Tiere: Beute, Futter, Nachwuchs, Ratten

AActor* AOWGGameMode::FindPrey(const AOWGAnimal& Hunter) const
{
	constexpr double Range = 1800.0;
	const bool bWinter = GetWorldState()->GetSeason() == EOWGSeason::Winter;
	AActor* Best = nullptr;
	double BestDistance = Range;
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		const FOWGAnimalRow* Row = It->GetRow();
		const bool bPrey = Row->Category == EOWGAnimalCategory::Game || (Row->Category == EOWGAnimalCategory::Livestock && (!It->IsTamed() || bWinter));
		const double Distance = FVector::Dist(It->GetActorLocation(), Hunter.GetActorLocation());
		if (bPrey && !It->IsHidden() && Row->FlyHeight <= 0.f && Row->Size > 0.2f && Row->Size < Hunter.GetRow()->Size * 1.6f && Distance < BestDistance)
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool AOWGGameMode::NeedsFood(const AOWGAnimal& Animal) const
{
	constexpr float Tiny = 0.25f; // Bienen und Seidenspinner versorgen sich selbst.
	return Animal.GetRow()->Size > Tiny;
}

bool AOWGGameMode::FeedTamed(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item)
{
	const FOWGItemRow* Row = FindGoods(Item);
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	if (!NeedsFood(*Animal) || !Row || !IsFodder(*Row, Item, Animal->GetRow()->Diet) || Animal->FedUntil > Now + int64(OWGSettings::Get(TEXT("FedHours")) * 1800.f)
		|| !Character->GetInventory()->RemoveItems({ { Item, 1 } }))
	{
		return false;
	}
	Animal->FedUntil = Now + int64(OWGSettings::Get(TEXT("FedHours")) * 3600.f);
	TrainSkill(Player, TEXT("Breeder"));
	Player->ClientNotify(FString::Printf(TEXT("%s frisst und ist satt."), *Animal->GetDisplayName()));
	SaveWith(Player, [&] { return Database.SaveAnimal(MakeRecord(Animal)); });
	return true;
}

void AOWGGameMode::TickLivestock()
{
	constexpr double TroughRange = 2000.0;
	constexpr double MateRange = 1500.0;
	constexpr int32 MaxHerd = 8;
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	const bool bWinter = GetWorldState()->GetSeason() == EOWGSeason::Winter;
	const int64 FedSeconds = int64(OWGSettings::Get(TEXT("FedHours")) * (bWinter ? 1800.f : 3600.f)); // Im Winter fressen sie doppelt.

	TArray<AOWGAnimal*> Tamed;
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (It->IsTamed())
		{
			Tamed.Add(*It);
		}
	}
	for (AOWGAnimal* Animal : Tamed)
	{
		const FOWGAnimalRow* Row = Animal->GetRow();
		if (Animal->FedUntil >= Now)
		{
			continue;
		}
		for (AOWGBuilding* Building : Buildings)
		{
			if (Building->GetRecord().Type != TEXT("FeedTrough") || FVector::Dist(Building->GetActorLocation(), Animal->GetActorLocation()) > TroughRange)
			{
				continue;
			}
			FOWGBuildingRecord Record = Building->GetRecord();
			const int32 Index = Record.Contents.IndexOfByPredicate([&](const FOWGItemStack& Stack) { const FOWGItemRow* Food = FindGoods(Stack.Item); return Food && IsFodder(*Food, Stack.Item, Row->Diet); });
			if (Index == INDEX_NONE)
			{
				continue;
			}
			if (--Record.Contents[Index].Count <= 0)
			{
				Record.Contents.RemoveAt(Index);
			}
			Animal->FedUntil = Now + FedSeconds;
			Database.Transaction([&] { return Database.SaveAnimal(MakeRecord(Animal)) && Database.SaveBuilding(Record); });
			Building->SetRecord(Record);
			break;
		}
	}
	for (int32 Index = 0; Index < Tamed.Num(); ++Index)
	{
		AOWGAnimal* Mother = Tamed[Index];
		const bool bBreeds = Mother->GetRow()->GrowUpMinutes > 0 && (Mother->GetRow()->Category == EOWGAnimalCategory::Livestock || Mother->GetRow()->Category == EOWGAnimalCategory::Transport);
		if (!bBreeds || Mother->IsYoung() || Mother->FedUntil < Now || !Roll(OWGSettings::Get(TEXT("BreedChance"))))
		{
			continue;
		}
		int32 Herd = 0;
		const AOWGAnimal* Father = nullptr;
		for (const AOWGAnimal* Other : Tamed)
		{
			if (Other->GetType() == Mother->GetType() && FVector::Dist(Other->GetActorLocation(), Mother->GetActorLocation()) < MateRange)
			{
				++Herd;
				Father = Other != Mother && !Other->IsYoung() && Other->FedUntil >= Now ? Other : Father;
			}
		}
		if (!Father || Herd >= MaxHerd)
		{
			continue;
		}
		FOWGTamedAnimalRecord Young = MakeRecord(Mother);
		Young.Id = FGuid::NewGuid();
		Young.BornAt = Now;
		Young.ProductReadyAt = 0;
		Young.bFollowing = false;
		Young.Traits = InheritTraits(*Mother->GetRow(), *Mother, *Father);
		Young.Location = Mother->GetActorLocation() + FVector(120.0, 0.0, 0.0);
		SpawnTamedAnimal(Young);
		Database.SaveAnimal(Young);
		NotifyParty(GetPartyOf(Mother->OwnerCharacter), FString::Printf(TEXT("Nachwuchs im Stall: %s"), *Mother->GetRow()->DisplayName), /*bRemember*/ true);
	}
}

FOWGAnimalTraits AOWGGameMode::RollTraits(const FOWGAnimalRow& Row, float Boost) const
{
	FOWGAnimalTraits Traits;
	Traits.Shade = uint8(FMath::RandRange(0, 255));
	if (Row.bHuman || Row.Category == EOWGAnimalCategory::Boss)
	{
		Traits.Shade = 128;
		return Traits;
	}
	float Dice[] = { FMath::FRand() * 100.f, FMath::FRand() * 100.f, FMath::FRand() * 100.f, FMath::FRand() * 100.f };
	FName* const Slots[] = { &Traits.Rank, &Traits.Build, &Traits.Coat, &Traits.Mark };
	UOWGDataSubsystem::Get().AnimalTraits->ForeachRow<FOWGAnimalTraitRow>(TEXT("RollTraits"), [&](const FName& Id, const FOWGAnimalTraitRow& Trait)
	{
		const int32 Kind = int32(Trait.Kind);
		if (Trait.Kind == EOWGTraitKind::Age || Row.Size < Trait.MinSize || !Slots[Kind]->IsNone())
		{
			return;
		}
		Dice[Kind] -= Trait.Chance * (Trait.Kind == EOWGTraitKind::Rank && Trait.Health > 1.f ? Boost : 1.f);
		if (Dice[Kind] < 0.f)
		{
			*Slots[Kind] = Id;
		}
	});
	return Traits;
}

FOWGAnimalTraits AOWGGameMode::InheritTraits(const FOWGAnimalRow& Row, const AOWGAnimal& Mother, const AOWGAnimal& Father) const
{
	const bool bStrongLine = Mother.GetFactors().Health > 1.f || Father.GetFactors().Health > 1.f;
	FOWGAnimalTraits Traits = RollTraits(Row, bStrongLine ? OWGSettings::Get(TEXT("BreedBoost")) : 1.f);
	Traits.Mark = FName(); // Narben vererben sich nicht.
	const float Surprise = OWGSettings::Get(TEXT("BreedSurprise"));
	if (!Roll(Surprise))
	{
		Traits.Build = (FMath::RandBool() ? Mother : Father).GetTraits().Build;
	}
	if (!Roll(Surprise))
	{
		Traits.Coat = (FMath::RandBool() ? Mother : Father).GetTraits().Coat;
	}
	return Traits;
}

bool AOWGGameMode::GnawAt(AOWGBuilding* Storage, FOWGBuildingRecord& Record)
{
	constexpr double GuardRange = 2500.0;
	const FOWGBuildableRow* Row = Storage->GetRow();
	if (!GetWorldState()->IsNight() || Row->Function != EOWGBuildFunction::Storage || Row->bRatProof || !Record.Owner.IsValid() || !Roll(OWGSettings::Get(TEXT("RatChance"))))
	{
		return false;
	}
	const int32 Index = Record.Contents.IndexOfByPredicate([&](const FOWGItemStack& Stack) { const FOWGItemRow* Food = FindGoods(Stack.Item); return Food && Food->SpoilMinutes > 0; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (It->IsTamed() && (It->GetType() == TEXT("Cat") || It->GetType() == TEXT("Dog")) && FVector::Dist(It->GetActorLocation(), Storage->GetActorLocation()) < GuardRange)
		{
			return false;
		}
	}
	if (IsBuildingNear(Storage->GetActorLocation(), 1000.0, [](const AOWGBuilding& Building) { return Building.GetRecord().Type == TEXT("RatTrap"); }))
	{
		return false;
	}
	const FString Name = FindGoods(Record.Contents[Index].Item)->DisplayName;
	Record.Contents[Index].Count -= FMath::Min(3, Record.Contents[Index].Count);
	if (Record.Contents[Index].Count <= 0)
	{
		Record.Contents.RemoveAt(Index);
	}
	AOWGAnimal* Rat = SpawnAnimal(TEXT("Rat"), Storage->GetActorLocation() + FVector(150.0, 0.0, 0.0), 0);
	Rat->bGuest = true;
	Rat->SetLifeSpan(600.f);
	NotifyParty(GetPartyOf(Record.Owner), FString::Printf(TEXT("Ratten an deinen Vorräten: %s angefressen. Fässer, Keller, Katze oder Hund helfen."), *Name), /*bRemember*/ true);
	return true;
}

void AOWGGameMode::TickSeason()
{
	constexpr double Way = 12000.0;
	const EOWGSeason Season = GetWorldState()->GetSeason();
	AOWGAnimal::HuntFactor = Season == EOWGSeason::Winter ? OWGSettings::Get(TEXT("WinterHunt")) : 1.f;
	AOWGAnimal::bRuttingSeason = Season == EOWGSeason::Autumn;
	if (int32(Season) == LastSeason)
	{
		return;
	}
	const bool bStart = LastSeason < 0;
	LastSeason = int32(Season);
	const bool bSouth = Season == EOWGSeason::Autumn || Season == EOWGSeason::Winter;
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		// Sueden ist +Y. Wer am Ziel im Wasser staende, bleibt, wo er ist.
		const FVector Goal = OWGBiomeMap::Wrap(It->Home + FVector(0.0, bSouth ? Way : -Way, 0.0));
		if (It->GetRow()->bMigrates && !It->IsTamed() && It->bMoved != bSouth && (It->bMoved || OWGLand::GetHeight(Goal.X, Goal.Y) > 50.0))
		{
			It->bMoved = bSouth;
			It->Home = FVector(Goal.X, Goal.Y, FMath::Max(0.0, OWGLand::GetHeight(Goal.X, Goal.Y)));
		}
	}
	const TCHAR* const News[] = { TEXT("Das Eis bricht. Der Frühling kommt, und die Herden ziehen nach Norden."), TEXT("Der Sommer ist da. Die Äcker brauchen Wasser."),
		TEXT("Die Blätter fallen. Die Herden ziehen nach Süden, und die Hirsche röhren. Halte Abstand!"), TEXT("Der Winter bricht an. Die Wölfe heulen näher an den Mauern als sonst.") };
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It && !bStart; ++It)
	{
		It->ClientNotify(News[LastSeason & 3]);
	}
}

// ---------------------------------------------------------------- Reparieren und Schloesser

bool AOWGGameMode::RepairBuilding(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	constexpr double Range = 400.0;
	AOWGBuilding* Best = nullptr;
	double BestDistance = Range;
	for (AOWGBuilding* Building : Buildings)
	{
		const FVector Way = Building->GetActorLocation() - Character->GetActorLocation();
		const bool bInFront = Way.Size2D() < 80.0 || FVector::DotProduct(Way.GetSafeNormal2D(), Character->GetActorForwardVector()) > 0.3;
		if (!IsLootType(Building->GetRecord().Type) && Building->GetRecord().Health < Building->GetRow()->Health && !Building->IsBurning() && bInFront && Way.Size() < BestDistance
			&& CanAccess(Player->ActiveCharacter->Summary.Id, Building))
		{
			Best = Building;
			BestDistance = Way.Size();
		}
	}
	if (!Best)
	{
		return false;
	}
	const FOWGBuildableRow* Row = Best->GetRow();
	const float Missing = 1.f - float(Best->GetRecord().Health) / float(Row->Health);
	const float Share = Missing * OWGSettings::Get(TEXT("RepairShare")) / 100.f * (1.f - GetSkillBonus(Player, TEXT("Building")));
	TMap<FName, int32> Cost;
	FString Text;
	for (const TPair<FName, int32>& Pair : Row->Cost)
	{
		const int32 Count = FMath::RoundToInt32(Pair.Value * Share);
		if (Count > 0)
		{
			Cost.Add(Pair.Key, Count);
			Text += FString::Printf(TEXT("%s%d %s"), Text.IsEmpty() ? TEXT("") : TEXT(", "), Count, *FindGoods(Pair.Key)->DisplayName);
		}
	}
	if (!Character->GetInventory()->RemoveItems(Cost))
	{
		Player->ClientNotify(FString::Printf(TEXT("%s reparieren kostet: %s"), *Row->DisplayName, *Text));
		return true;
	}
	FOWGBuildingRecord Record = Best->GetRecord();
	Record.Health = Row->Health;
	Best->SetRecord(Record);
	Character->GetInventory()->WearTool(EOWGToolType::Hammer, 1);
	TrainSkill(Player, TEXT("Building"));
	Player->ClientNotify(FString::Printf(TEXT("%s ist wieder heil."), *Row->DisplayName));
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
	return true;
}

bool AOWGGameMode::CanOpen(const AOWGPlayerController* Player, const AOWGCharacter* Character, const AOWGBuilding* Building) const
{
	return CanAccess(Player->ActiveCharacter->Summary.Id, Building) || HasKey(Character, Building)
		|| (Building->GetRecord().Lock <= 0 && GetDefault<UOWGServerConfig>()->PvpMode != EOWGPvpMode::Off);
}

bool AOWGGameMode::HandleLock(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item)
{
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	const FOWGItemRow* Row = FindGoods(Item);
	FOWGBuildingRecord Record = Building->GetRecord();
	const bool bOwn = Record.Owner.IsValid() && CanAccess(Self, Building);
	if (HasKey(Character, Building))
	{
		return false;
	}
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	if (bOwn && Row && Row->LockLevel > Record.Lock && Inventory->RemoveItems({ { Item, 1 } }))
	{
		Record.Lock = Row->LockLevel;
		UpdateBuilding(Building, Record);
		if (Inventory->AddItem(TEXT("Key"), 1))
		{
			Inventory->GetMutableStacks().Last().Note = FName(*Record.Id.ToString());
		}
		SavePlayer(Player);
		Player->ClientNotify(TEXT("Das Schloss sitzt. Deine Gruppe kommt hinein und jeder, dem du den Schlüssel gibst."));
		return true;
	}
	if (bOwn || Record.Lock <= 0)
	{
		return false; // offen oder die eigene Tuer
	}
	if (Item != TEXT("Lockpick") || !CanHarm(Self, Record.Owner))
	{
		Player->ClientNotify(CanHarm(Self, Record.Owner) ? TEXT("Verschlossen. Ein Dietrich oder rohe Gewalt hilft.") : TEXT("Verschlossen."));
		return true;
	}
	Inventory->RemoveItems({ { Item, 1 } });
	const float Chance = OWGSettings::Get(TEXT("LockpickChance")) / float(Record.Lock) * (1.f + 2.f * GetSkillBonus(Player, TEXT("Jeweler")));
	if (!Roll(Chance))
	{
		Player->ClientNotify(TEXT("Der Dietrich bricht ab."));
		NotifyParty(GetPartyOf(Record.Owner), FString::Printf(TEXT("Jemand macht sich an einem Schloss zu schaffen: %s"), *Building->GetRow()->DisplayName), /*bRemember*/ true);
		return true;
	}
	Record.Lock = 0;
	UpdateBuilding(Building, Record);
	SavePlayer(Player);
	Player->ClientNotify(TEXT("Das Schloss springt auf."));
	return true;
}

// ---------------------------------------------------------------- Besondere Gegenstaende

bool AOWGGameMode::UseSpecial(AOWGPlayerController* Player, AOWGCharacter* Character, FName Item)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Location = Character->GetActorLocation();
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	if (Item == TEXT("RecipeScroll") || Item == TEXT("RecipeBook"))
	{
		ReadScroll(Player, Character, Item);
		return true;
	}
	if (Item == TEXT("Soap"))
	{
		const bool bWater = OWGLand::GetWaterDepth(Location.X, Location.Y) > 0.0 || Inventory->RemoveItems({ { TEXT("FreshWater"), 1 } });
		if (!bWater || !Inventory->RemoveItems({ { Item, 1 } }))
		{
			Player->ClientNotify(TEXT("Zum Waschen brauchst du Wasser."));
			return true;
		}
		Character->DirtyAt = Now + OWGSettings::Get(TEXT("CleanMinutes")) * 60.0;
		Character->Effects.Remove(TEXT("Dirty"));
		GiveEffect(Player, Character, TEXT("Clean"), 1200.0);
		return true;
	}
	if (Item == TEXT("Whetstone"))
	{
		TArray<FOWGItemStack> Worn = Inventory->GetEquipment();
		FOWGItemStack& Blade = Worn[int32(EOWGEquipSlot::MainHand)];
		const FOWGItemRow* Row = FindGoods(Blade.Item);
		if (Blade.Count <= 0 || Blade.Wear <= 0 || UOWGInventoryComponent::IsBroken(Blade) || !Row || Row->DamageType == EOWGDamageType::Blunt)
		{
			Player->ClientNotify(TEXT("Nimm eine benutzte Klinge in die Hand, die noch nicht zerbrochen ist."));
			return true;
		}
		Blade.Wear = FMath::Max(0, Blade.Wear - FMath::RoundToInt32(Row->Durability * OWGSettings::Get(TEXT("WhetstoneShare")) / 100.f));
		Inventory->SetEquipment(Worn);
		Inventory->RemoveItems({ { Item, 1 } });
		Player->ClientNotify(TEXT("Die Schneide singt wieder."));
		return true;
	}
	if (Item == TEXT("Spyglass"))
	{
		if (OWGBiomeMap::Explore(Player->ActiveCharacter->Explored, Location, OWGSettings::Get(TEXT("SpyglassMeters")) * 100.0))
		{
			SyncPlayer(Player);
		}
		Player->ClientNotify(TEXT("Du suchst den Horizont ab. Die Karte zeigt jetzt mehr."));
		return true;
	}
	if (Item == TEXT("BurningGlass"))
	{
		AOWGBuilding* Hearth = nullptr;
		for (AOWGBuilding* Building : Buildings)
		{
			const EOWGBuildFunction Function = Building->GetRow()->Function;
			if (!Building->IsLit() && (Function == EOWGBuildFunction::OpenFire || Function == EOWGBuildFunction::VentedFire) && FVector::Dist(Building->GetActorLocation(), Location) < 300.0)
			{
				Hearth = Building;
			}
		}
		if (!Hearth || GetWorldState()->IsNight() || GetWorldState()->GetWeather(Location).Rain > 0.f)
		{
			Player->ClientNotify(TEXT("Dafür brauchst du Sonne und eine kalte Feuerstelle vor dir."));
			return true;
		}
		FOWGBuildingRecord Record = Hearth->GetRecord();
		Record.FuelUntil = FDateTime::UtcNow().ToUnixTimestamp() + 600;
		UpdateBuilding(Hearth, Record);
		Player->ClientNotify(TEXT("Ein Rauchfaden, dann eine Flamme. Leg bald Holz nach."));
		return true;
	}
	if (Item == TEXT("WarHorn"))
	{
		if (Now < Character->NextHornTime)
		{
			Player->ClientNotify(TEXT("Du musst erst wieder zu Atem kommen."));
			return true;
		}
		Character->NextHornTime = Now + 300.0;
		for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
		{
			AOWGCharacter* Friend = It->GetPawn<AOWGCharacter>();
			if (Friend && It->ActiveCharacter.IsSet() && AreFriends(Self, It->ActiveCharacter->Summary.Id) && FVector::Dist(Friend->GetActorLocation(), Location) < 8000.0)
			{
				GiveEffect(*It, Friend, TEXT("Morale"), 300.0);
			}
		}
		ScareAnimals(Location, 3000.0);
		return true;
	}
	if (Item == TEXT("ScentLure"))
	{
		int32 Lured = 0;
		for (TActorIterator<AOWGAnimal> It(GetWorld()); It && Lured < 4; ++It)
		{
			if (!It->IsTamed() && It->GetRow()->Category == EOWGAnimalCategory::Game && It->GetRow()->Size >= 0.8f && FVector::Dist(It->GetActorLocation(), Location) < 20000.0)
			{
				It->Home = Location;
				++Lured;
			}
		}
		Inventory->RemoveItems({ { Item, 1 } });
		Player->ClientNotify(Lured > 0 ? TEXT("Der Duft zieht übers Land. Warte still, das Wild kommt.") : TEXT("Hier ist weit und breit kein großes Wild."));
		return true;
	}
	if (Item == TEXT("FalconGlove"))
	{
		SendFalcon(Player, Character);
		return true;
	}
	return false;
}

void AOWGGameMode::ScareAnimals(const FVector& Location, double Range)
{
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (!It->IsTamed() && It->GetRow()->Category != EOWGAnimalCategory::Boss && FVector::Dist(It->GetActorLocation(), Location) < Range)
		{
			It->Scare(12.0);
		}
	}
}

void AOWGGameMode::SendFalcon(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	constexpr double Range = 15000.0;
	const double Now = GetWorld()->GetTimeSeconds();
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	const FVector Location = Character->GetActorLocation();
	bool bFalcon = false;
	TMap<FString, int32> Seen;
	auto Add = [&](const FString& Name, const FVector& Place) { ++Seen.FindOrAdd(FString::Printf(TEXT("%s im %s"), *Name, DescribeDirection(Place - Location))); };
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		const double Distance = FVector::Dist(It->GetActorLocation(), Location);
		bFalcon |= It->GetType() == TEXT("Falcon") && It->IsTamed() && It->OwnerCharacter == Self && Distance < 3000.0;
		if (!It->IsTamed() && !It->IsHidden() && Distance < Range && (It->GetRow()->Size >= 1.f || It->GetRow()->bHuman) && It->GetRow()->Category != EOWGAnimalCategory::Aquatic)
		{
			Add(It->GetRow()->DisplayName, It->GetActorLocation());
		}
	}
	if (!bFalcon || Now < Character->NextFalconTime)
	{
		Player->ClientNotify(bFalcon ? TEXT("Der Falke ruht sich aus.") : TEXT("Dafür muss dein zahmer Falke bei dir sein."));
		return;
	}
	Character->NextFalconTime = Now + 60.0;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet() && It->GetPawn() && CanHarm(Self, It->ActiveCharacter->Summary.Id) && FVector::Dist(It->GetPawn()->GetActorLocation(), Location) < Range)
		{
			Add(TEXT("Feind"), It->GetPawn()->GetActorLocation());
		}
	}
	for (TActorIterator<AOWGMaster> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Location) < Range * 3.0)
		{
			Add(TEXT("Rauchfahne"), It->GetActorLocation());
		}
	}
	FString Text;
	for (const TPair<FString, int32>& Pair : Seen)
	{
		Text += FString::Printf(TEXT("%s%d x %s"), Text.IsEmpty() ? TEXT("") : TEXT(", "), Pair.Value, *Pair.Key);
	}
	Player->ClientShowText(TEXT("Der Falke kreist"), Text.IsEmpty() ? FString(TEXT("Nichts als leeres Land.")) : Text, FName());
}

void AOWGGameMode::BurstSmoke(const FVector& Location)
{
	constexpr double Radius = 700.0;
	GetWorld()->SpawnActor<AOWGSmokeCloud>(AOWGSmokeCloud::StaticClass(), FTransform(Location));
	ScareAnimals(Location, Radius * 2.0);
	for (TActorIterator<AOWGCharacter> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Location) < Radius && !HasEffect(*It, TEXT("SmokeProof")))
		{
			It->StaggerUntil = GetWorld()->GetTimeSeconds() + OWGSettings::Get(TEXT("SmokeStagger"));
			UpdateMoveSpeed(*It);
		}
	}
}

void AOWGGameMode::PloughBeside(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGBuildingRecord& First)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGAnimalRow* Mount = Character->RiddenAnimal.IsSet() ? Data.Find<FOWGAnimalRow>(Data.Animals, Character->RiddenAnimal->Type) : nullptr;
	const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, First.Type);
	if (!Mount || Mount->CarryBonus <= 0 || Character->GetInventory()->CountItem(TEXT("Plough")) <= 0)
	{
		return;
	}
	for (const double Side : { -1.0, 1.0 })
	{
		FOWGBuildingRecord Record = First;
		Record.Id = FGuid::NewGuid();
		Record.Location = First.Location + FRotator(0.0, First.Yaw, 0.0).RotateVector(FVector(0.0, Side * Row->SizeY * 100.0, 0.0));
		Record.Location.Z += OWGLand::GetHeight(Record.Location.X, Record.Location.Y) - OWGLand::GetHeight(First.Location.X, First.Location.Y);
		if (!FOWGPlacement::Check(*Character, *Row, Record.Location, Record.Yaw).IsEmpty() || !Character->GetInventory()->RemoveItems(Row->Cost))
		{
			continue;
		}
		SpawnBuilding(Record);
		AddProgress(Player, EOWGQuestType::Build, First.Type, 1);
		SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
	}
}
