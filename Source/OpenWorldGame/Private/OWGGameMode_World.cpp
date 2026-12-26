#include "OWGGameMode.h"

#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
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
#include "OWGResourceNode.h"
#include "OWGServerConfig.h"
#include "OWGShip.h"
#include "OWGTerrainChunk.h"
#include "OWGVitalsComponent.h"
#include "OWGWorldGenerator.h"
#include "TimerManager.h"

namespace
{
	int64 UnixNow()
	{
		return FDateTime::UtcNow().ToUnixTimestamp();
	}

	const FOWGItemRow* FindItem(FName Item)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		return Data.Find<FOWGItemRow>(Data.Items, Item);
	}

	bool IsFuel(FName Item, const FOWGItemRow& Row)
	{
		static const TSet<FName> Fuels = { TEXT("Charcoal"), TEXT("Coal"), TEXT("Peat"), TEXT("Resin"), TEXT("TrainOil"), TEXT("OliveOil"), TEXT("Tallow"), TEXT("Candle"), TEXT("LampEther") };
		return Row.Heat > 0 || Fuels.Contains(Item);
	}

	int64 GetRespawnSeconds(const FOWGResourceNodeRow& Row)
	{
		return int64(Row.RespawnSeconds * OWGSettings::Get(TEXT("ResourceRespawnFactor")));
	}

	bool IsFire(const AOWGBuilding& Building)
	{
		const EOWGBuildFunction Function = Building.GetRow()->Function;
		return Building.IsLit() && (Function == EOWGBuildFunction::OpenFire || Function == EOWGBuildFunction::VentedFire);
	}

	constexpr double StationRange = 600.0;

	bool IsStationFor(const AOWGBuilding& Building, const FOWGRecipeRow& Recipe)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		// Am Kamin laesst sich genauso kochen wie am Lagerfeuer.
		return Data.Find<FOWGBuildableRow>(Data.Buildables, Recipe.Station)->Function == EOWGBuildFunction::OpenFire
			? IsFire(Building) : Building.GetRecord().Type == Recipe.Station;
	}

	FString DescribeMissingStation(const FOWGRecipeRow& Recipe)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGBuildableRow* Station = Data.Find<FOWGBuildableRow>(Data.Buildables, Recipe.Station);
		return FString::Printf(TEXT("Dafür brauchst du in der Nähe: %s%s"),
			*Station->DisplayName, Station->Function == EOWGBuildFunction::OpenFire ? TEXT(" (brennend)") : TEXT(""));
	}

	/** Sekunden je Durchgang, mindestens 1 */
	int64 GetJobSeconds(const FOWGRecipeRow& Recipe)
	{
		return FMath::Max<int64>(1, int64(Recipe.Seconds * OWGSettings::Get(TEXT("WorkTimeFactor"))));
	}

	/** Rezept der laufenden Arbeit oder nullptr */
	const FOWGRecipeRow* FindJob(const FOWGBuildingRecord& Record)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		return Record.JobCount > 0 ? Data.Find<FOWGRecipeRow>(Data.Recipes, Record.JobRecipe) : nullptr;
	}

	int32 CountFinished(const FOWGBuildingRecord& Record, const FOWGRecipeRow& Recipe)
	{
		return int32(FMath::Clamp<int64>((UnixNow() - Record.JobStartedAt) / GetJobSeconds(Recipe), 0, Record.JobCount));
	}

	enum class EPlace : uint8
	{
		Land,
		Water,
		Any
	};

	/** Zufaelliger Platz am Boden einer Kachel, fuer denselben Random-Stand immer gleich. false = nach vielen Versuchen nichts Passendes */
	bool FindRandomPlace(FOWGWorldRandom& Random, int32 Tile, EPlace Place, FVector& Out)
	{
		constexpr int32 Attempts = 16;
		constexpr int32 Size = int32(OWGBiomeMap::TileSize) - 600; // etwas Abstand zum Nachbarbiom
		constexpr double DryHeight = 30.0;
		constexpr double MinNormal = 0.75; // steiler waechst und steht nichts
		for (int32 Attempt = 0; Attempt < Attempts; ++Attempt)
		{
			const int32 X = Random.Next(Size) - Size / 2;
			const int32 Y = Random.Next(Size) - Size / 2;
			Out = OWGBiomeMap::GetTileCenter(Tile) + FVector(double(X), double(Y), 0.0);
			Out.Z = OWGLand::GetHeight(Out.X, Out.Y);
			const bool bLand = Out.Z > DryHeight && OWGLand::GetNormal(Out.X, Out.Y).Z > MinNormal;
			if (Place == EPlace::Any || (Place == EPlace::Land ? bLand : Out.Z < -OWGLand::SwimDepth))
			{
				return true;
			}
		}
		return false;
	}

	FVector GetFeet(const AOWGCharacter* Character)
	{
		return Character->GetActorLocation() - FVector(0.0, 0.0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	}

	/** Suess oder salzig? Neben dem Biom selbst zaehlt das naechste offene Wasser. */
	EOWGWaterType GetWaterType(const FVector& Location)
	{
		const EOWGWaterType Here = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Location))->WaterType;
		for (double Radius = 5000.0; Here == EOWGWaterType::None && Radius <= 20000.0; Radius += 5000.0)
		{
			for (int32 Step = 0; Step < 8; ++Step)
			{
				const FVector Near = Location + FRotator(0.0, Step * 45.0, 0.0).Vector() * Radius;
				const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Near));
				if (Biome->bOpenWater)
				{
					return Biome->WaterType;
				}
			}
		}
		return Here == EOWGWaterType::None ? EOWGWaterType::Fresh : Here;
	}
}

// ---------------------------------------------------------------- Welt fuellen

FVector AOWGGameMode::GetStartLocation(FName Epoch) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const TArray<int32> Tiles = OWGBiomeMap::GetTilesOf(Data.Find<FOWGEpochRow>(Data.Epochs, Epoch)->StartBiome);
	// Ein ebener, trockener Platz. Findet sich keiner, zaehlt der hoechste.
	constexpr int32 Attempts = 60;
	constexpr double DryHeight = 100.0;
	constexpr double FlatNormal = 0.96;
	const double Spread = OWGBiomeMap::TileSize * 0.4;
	FVector Best(0.0, 0.0, -TNumericLimits<double>::Max());
	for (int32 Attempt = 0; Attempt < Attempts; ++Attempt)
	{
		FVector Place = OWGBiomeMap::GetTileCenter(Tiles[FMath::RandRange(0, Tiles.Num() - 1)])
			+ FVector(FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-Spread, Spread), 0.0);
		Place.Z = OWGLand::GetHeight(Place.X, Place.Y);
		const bool bGood = Place.Z > DryHeight && OWGLand::GetNormal(Place.X, Place.Y).Z > FlatNormal;
		if (bGood || Place.Z > Best.Z)
		{
			Best = Place;
		}
		if (bGood)
		{
			break;
		}
	}
	return Best + FVector(0.0, 0.0, 150.0);
}

void AOWGGameMode::SpawnResourceNodes(int32 NewEra)
{
	const int32 Era = GetWorldState()->Era;
	TMap<FString, int64> DepletedNodes;
	Database.LoadDepletedNodes(DepletedNodes);
	const int64 Now = UnixNow();
	const FString& WorldCode = GetWorldState()->GetWorldCode();

	UOWGDataSubsystem::Get().ResourceNodes->ForeachRow<FOWGResourceNodeRow>(TEXT("SpawnResourceNodes"),
		[&](const FName& Type, const FOWGResourceNodeRow& Row)
	{
		if (NewEra > 0 ? Row.MinEra != NewEra : Row.MinEra > Era)
		{
			return;
		}
		for (int32 Tile = 0; Tile < OWGBiomeMap::GetTileCount(); ++Tile)
		{
			if (!Row.Biomes.Contains(OWGBiomeMap::GetBiomeOfTile(Tile)))
			{
				continue;
			}
			// Seltenes gibt es nur auf manchen Kacheln, auf welchen, steht mit dem Weltcode fest.
			if (Row.EveryTiles > 1 && FOWGWorldRandom(FString::Printf(TEXT("%s/%s@%d"), *WorldCode, *Type.ToString(), Tile)).Next(Row.EveryTiles) != 0)
			{
				continue;
			}
			for (int32 Index = 0; Index < Row.PerTile; ++Index)
			{
				// Jeder Platz haengt nur von Weltcode und ID ab. Neue Rohstoffe verschieben deshalb keine vorhandenen.
				const FString NodeId = FString::Printf(TEXT("%d.%s.%d"), Tile, *Type.ToString(), Index);
				FOWGWorldRandom Random(WorldCode + TEXT("/") + NodeId);
				FVector Place;
				if (!FindRandomPlace(Random, Tile, EPlace::Land, Place))
				{
					continue; // Hier ist nur Wasser oder Steilhang.
				}
				// Etwas im Boden, damit am Hang nichts in der Luft steht
				const FTransform Transform(Place - FVector(0.0, 0.0, 10.0));

				// Zeitstempel statt Timer im Spielstand: Rohstoffe wachsen auch nach, waehrend der Server aus ist.
				const int64* DepletedAt = DepletedNodes.Find(NodeId);
				int64 Remaining = DepletedAt ? *DepletedAt + GetRespawnSeconds(Row) - Now : 0;
				if (DepletedAt && Remaining <= 0 && !IsGroundIntact(Transform.GetLocation()))
				{
					Remaining = 600; // Hier ist ein Loch. Erst wieder wachsen, wenn es zu ist.
				}
				if (DepletedAt && Remaining <= 0)
				{
					Database.DeleteDepletedNode(NodeId);
				}

				AOWGResourceNode* Node = GetWorld()->SpawnActorDeferred<AOWGResourceNode>(
					AOWGResourceNode::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
				Node->InitNode(NodeId, Type, Remaining > 0);
				Node->FinishSpawning(Transform);
				if (Remaining > 0)
				{
					ScheduleRespawn(Node, float(Remaining));
				}
			}
		}
	});
}

void AOWGGameMode::ScheduleRespawn(AOWGResourceNode* Node, float Seconds)
{
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(
		Timer, FTimerDelegate::CreateUObject(this, &AOWGGameMode::RespawnNode, Node), FMath::Max(Seconds, 1.f), /*bLoop*/ false);
}

void AOWGGameMode::RespawnNode(AOWGResourceNode* Node)
{
	if (!IsValid(Node))
	{
		return;
	}
	// Nicht mitten in ein Haus wachsen, das inzwischen dort steht
	if (!IsGroundIntact(Node->GetActorLocation()) || IsBuildingNear(Node->GetActorLocation(), 500.0, [](const AOWGBuilding&) { return true; }))
	{
		ScheduleRespawn(Node, 600.f);
		return;
	}
	Node->SetDepleted(false);
	Database.DeleteDepletedNode(Node->GetNodeId());
}

AOWGBuilding* AOWGGameMode::SpawnBuilding(const FOWGBuildingRecord& Record)
{
	AOWGShip* Ship = FindShip(Record.Ship);
	const FTransform Place(FRotator(0.0, Record.Yaw, 0.0), Record.Location);
	const FTransform Transform = Ship ? Place * Ship->GetActorTransform() : Place;
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const bool bKeel = Data.Find<FOWGBuildableRow>(Data.Buildables, Record.Type)->Function == EOWGBuildFunction::Keel;
	AOWGBuilding* Building = GetWorld()->SpawnActorDeferred<AOWGBuilding>(
		bKeel ? AOWGShip::StaticClass() : AOWGBuilding::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Building->InitBuilding(Record);
	Building->FinishSpawning(Transform);
	if (Ship)
	{
		Building->PutOnShip(*Ship);
	}
	// Der Kiel ist fuer das, was darauf steht, der feste Boden.
	Building->bGrounded = bKeel || (!Ship && FOWGPlacement::IsOnTerrain(GetWorld(), *Building->GetRow(), Record.Location, Record.Yaw));
	Buildings.Add(Building);
	return Building;
}

AOWGShip* AOWGGameMode::FindShip(const FGuid& Id) const
{
	for (AOWGBuilding* Building : Buildings)
	{
		if (Id.IsValid() && Building->GetRecord().Id == Id)
		{
			return Cast<AOWGShip>(Building);
		}
	}
	return nullptr;
}

void AOWGGameMode::SaveShips(bool bAll)
{
	for (AOWGBuilding* Building : Buildings)
	{
		AOWGShip* Ship = Cast<AOWGShip>(Building);
		if (Ship && Ship->bUnsaved && (bAll || !Ship->IsMoving()))
		{
			// Die Teile darauf stehen relativ zum Kiel in der Datenbank, also genuegt er.
			Ship->bUnsaved = !Database.SaveBuilding(Ship->GetRecord());
		}
	}
}

void AOWGGameMode::SpawnBuildings()
{
	TArray<FOWGBuildingRecord> Records;
	Database.LoadBuildings(Records);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	// Zuerst die Kiele, sonst faende das, was darauf steht, sein Schiff nicht.
	for (const bool bOnShip : { false, true })
	{
		for (const FOWGBuildingRecord& Record : Records)
		{
			// Bauteile, die ein Update aus den Daten entfernt hat, bleiben in der Datenbank, erscheinen aber nicht. Teile ohne ihr Schiff ebenso.
			if (Record.Ship.IsValid() == bOnShip && Data.Find<FOWGBuildableRow>(Data.Buildables, Record.Type) && (!bOnShip || FindShip(Record.Ship)))
			{
				SpawnBuilding(Record);
			}
		}
	}

	// Beim Laden nur ausrechnen, nichts einstuerzen lassen: Ein Update der Werte soll niemandem das Haus nehmen.
	TArray<AOWGBuilding*> All;
	for (AOWGBuilding* Building : Buildings)
	{
		All.Add(Building);
	}
	UpdateSupport(All);
}

AOWGAnimal* AOWGGameMode::SpawnAnimal(FName Type, const FVector& Home, int64 BornAt, const FOWGAnimalTraits* Traits)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGAnimalRow* Row = Data.Find<FOWGAnimalRow>(Data.Animals, Type);
	const FOWGAnimalTraits Own = Traits ? *Traits : RollTraits(*Row);
	const float Size = Row->Size * AOWGAnimal::ComputeFactors(Own, AOWGAnimal::IsOldAge(*Row, BornAt)).Size;
	const double HalfHeight = Size * 50.0 + 5.0;
	// Zahme Tiere koennen auch im Keller oder Tunnel stehen, alle anderen auf dem Boden oder im Wasser.
	const bool bUnderground = OWGLand::GetDepth(Home) > 150.0 && OWGLand::GetWaterDepth(Home.X, Home.Y) <= 0.0;
	const double Lowest = (bUnderground ? Home.Z : OWGLand::GetStandHeight(Home.X, Home.Y)) + HalfHeight;
	const FTransform Transform(FVector(Home.X, Home.Y, FMath::Max(Home.Z, Lowest)));
	AOWGAnimal* Animal = GetWorld()->SpawnActorDeferred<AOWGAnimal>(AOWGAnimal::StaticClass(), Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	Animal->InitAnimal(Type, BornAt, Own);
	Animal->Home = Home;
	Animal->FinishSpawning(Transform);
	return Animal;
}

void AOWGGameMode::RespawnAnimal(FName Type, FVector Home)
{
	SpawnAnimal(Type, Home, UnixNow()); // Neue Tiere kommen als Jungtiere zur Welt.
}

void AOWGGameMode::ScheduleAnimalRespawn(const AOWGAnimal* Animal)
{
	if (Animal->bGuest)
	{
		return;
	}
	// Im Winter wird das Wild knapp.
	const bool bScarce = Animal->GetRow()->Category == EOWGAnimalCategory::Game && GetWorldState()->GetSeason() == EOWGSeason::Winter;
	const float Seconds = Animal->GetRow()->RespawnMinutes * 60.f * OWGSettings::Get(TEXT("AnimalRespawnFactor")) * (bScarce ? OWGSettings::Get(TEXT("WinterScarcity")) : 1.f);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer,
		FTimerDelegate::CreateUObject(this, &AOWGGameMode::RespawnAnimal, Animal->GetType(), Animal->Home),
		FMath::Max(1.f, Seconds), /*bLoop*/ false);
}

void AOWGGameMode::SpawnAnimals()
{
	const FString& WorldCode = GetWorldState()->GetWorldCode();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	Data.Animals->ForeachRow<FOWGAnimalRow>(TEXT("SpawnAnimals"), [&](const FName& Type, const FOWGAnimalRow& Row)
	{
		if (Row.Category == EOWGAnimalCategory::Catch)
		{
			return; // laeuft nicht herum, siehe Fish
		}
		for (const FName Biome : Row.Biomes)
		{
			const TArray<int32> Tiles = OWGBiomeMap::GetTilesOf(Biome);
			// Die Anzahl gilt fuer die kleinste Welt, groessere bekommen entsprechend mehr.
			const int32 Count = Row.PerBiome * OWGBiomeMap::GetTileCount() / (OWGBiomeMap::MinSide * OWGBiomeMap::MinSide);
			for (int32 Index = 0; Index < Count && !Tiles.IsEmpty(); ++Index)
			{
				FOWGWorldRandom Random(FString::Printf(TEXT("%s/%s.%s.%d"), *WorldCode, *Biome.ToString(), *Type.ToString(), Index));
				const int32 Tile = Tiles[Random.Next(Tiles.Num())];
				// Beim Serverstart gemischtes Alter: etwa jedes dritte Tier waechst noch.
				const int64 GrowSeconds = int64(Row.GrowUpMinutes * 60 * OWGSettings::Get(TEXT("AnimalGrowFactor")));
				const bool bElder = FMath::FRand() * 100.f < OWGSettings::Get(TEXT("AnimalOldShare"));
				const int64 Age = GrowSeconds <= 0 ? 0 : bElder ? int64(GrowSeconds * (OWGSettings::Get(TEXT("AnimalOldAfter")) + 1.0)) : FMath::RandRange(int64(0), GrowSeconds * 3);
				FVector Place;
				const bool bAquatic = Row.Category == EOWGAnimalCategory::Aquatic;
				if (!FindRandomPlace(Random, Tile, bAquatic ? EPlace::Water : EPlace::Land, Place))
				{
					FindRandomPlace(Random, Tile, EPlace::Any, Place);
				}
				SpawnAnimal(Type, Place, UnixNow() - Age);
			}
		}
	});

	TArray<FOWGTamedAnimalRecord> Tamed;
	Database.LoadAnimals(Tamed);
	for (const FOWGTamedAnimalRecord& Record : Tamed)
	{
		if (Data.Find<FOWGAnimalRow>(Data.Animals, Record.Type))
		{
			SpawnTamedAnimal(Record);
		}
	}
}

AOWGAnimal* AOWGGameMode::SpawnTamedAnimal(const FOWGTamedAnimalRecord& Record)
{
	AOWGAnimal* Animal = SpawnAnimal(Record.Type, Record.Location, Record.BornAt, &Record.Traits);
	Animal->TamedId = Record.Id;
	Animal->OwnerCharacter = Record.Owner;
	Animal->ProductReadyAt = Record.ProductReadyAt;
	Animal->bFollowing = Record.bFollowing;
	Animal->FedUntil = Record.FedUntil;
	return Animal;
}

// ---------------------------------------------------------------- Ueberleben

bool AOWGGameMode::IsBuildingNear(const FVector& Location, double Distance, TFunctionRef<bool(const AOWGBuilding&)> Filter) const
{
	for (const AOWGBuilding* Building : Buildings)
	{
		if (FVector::Dist(Building->GetActorLocation(), Location) < Distance && Filter(*Building))
		{
			return true;
		}
	}
	return false;
}

bool AOWGGameMode::IsCovered(const FVector& Location, const AActor* Ignored) const
{
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Ignored);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByObjectType(Hit, Location, Location + FVector(0.0, 0.0, 3000.0),
			FCollisionObjectQueryParams(ECC_WorldStatic), Params)
		&& (Cast<AOWGBuilding>(Hit.GetActor()) || AOWGTerrainChunk::IsTerrain(Hit.GetActor())); // Hoehlen schuetzen auch
}

bool AOWGGameMode::IsUnderRoof(const AOWGCharacter* Character) const
{
	return IsCovered(Character->GetActorLocation(), Character);
}

float AOWGGameMode::GetFeltTemperature(const AOWGCharacter* Character) const
{
	const float FireWarmth = OWGSettings::Get(TEXT("FireWarmth"));
	const float ComfortTemperature = OWGSettings::Get(TEXT("ClothingComfort"));

	const AOWGGameState* State = GetWorldState();
	const FVector Location = Character->GetActorLocation();
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Location));
	float Temperature = OWGWeather::GetAirTemperature(*Biome, int32(State->GetSeason()), State->IsNight());
	if (!IsUnderRoof(Character))
	{
		const FOWGWeather Weather = State->GetWeather(Location);
		Temperature -= Weather.Rain * OWGSettings::Get(TEXT("RainChill")) + Weather.Wind * OWGSettings::Get(TEXT("WindChill"));
		// Metall wird in der Sonne zum Ofen, Leder und Chitin nicht.
		if (Temperature > ComfortTemperature && !State->IsNight() && Weather.Rain <= 0.f)
		{
			static const TSet<FName> Metals = { TEXT("Steel"), TEXT("SteelPlate"), TEXT("IronIngot"), TEXT("IronRings"), TEXT("BronzeIngot") };
			Temperature += Character->GetInventory()->SumEquipped([](const FOWGItemRow& Row) { return Row.Armor > 0 && Metals.Contains(Row.RepairItem) ? 1 : 0; }) * OWGSettings::Get(TEXT("MetalHeat"));
		}
	}
	if (HasEffect(Character, TEXT("Wet")))
	{
		Temperature -= OWGSettings::Get(TEXT("WetChill"));
	}
	if (IsBuildingNear(Location, OWGSettings::Get(TEXT("FireRadius")), IsFire))
	{
		Temperature += FireWarmth;
	}

	// Kleidung hilft gegen Kaelte, macht bei Waerme aber nicht zusaetzlich heiss.
	int32 Warmth = Character->GetInventory()->SumEquipped([](const FOWGItemRow& Row) { return Row.Warmth; });
	const AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	Warmth += FMath::RoundToInt32(GetSkillBonus(Player, TEXT("ColdHardening"))) + (HasEffect(Character, TEXT("Warm")) || HasEffect(Character, TEXT("Royal")) ? FMath::RoundToInt32(OWGSettings::Get(TEXT("PotionWarmth"))) : 0);
	const float Shade = GetSkillBonus(Player, TEXT("HeatHardening")) + (HasEffect(Character, TEXT("Cool")) ? OWGSettings::Get(TEXT("PotionCooling")) : 0.f);
	if (Temperature > ComfortTemperature)
	{
		Temperature = FMath::Max(ComfortTemperature, Temperature - Shade);
	}
	return Temperature < ComfortTemperature ? FMath::Min(Temperature + Warmth, ComfortTemperature) : Temperature;
}

void AOWGGameMode::TickSurvival()
{
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		AOWGCharacter* Character = It->GetPawn<AOWGCharacter>();
		if (!Character)
		{
			continue;
		}
		UpdateMoveSpeed(Character);
		DiscoverItems(*It, Character);
		if (OWGBiomeMap::Explore(It->ActiveCharacter->Explored, Character->GetActorLocation(), OWGSettings::Get(TEXT("MapRevealMeters")) * 100.0 * (Character->SailedBoat.IsSet() ? 1.0 + GetSkillBonus(*It, TEXT("Seafaring")) : 1.0)))
		{
			SyncPlayer(*It);
		}
		const bool bSwimming = !Character->SailedBoat.IsSet()
			&& OWGLand::IsSwimming(GetFeet(Character));
		TickMovementSkills(*It, Character, bSwimming);
		if (Character->GetCharacterMovement()->IsCrouching() && Character->GetVelocity().Size2D() > 50.0)
		{
			TrainSkill(*It, TEXT("Sneaking"));
		}

		TickHelm(*It, Character);
		TickEffects(*It, Character);
		const float Felt = GetFeltTemperature(Character);
		if (Felt < OWGSettings::Get(TEXT("FreezingBelow")) + 5.f || Felt > OWGSettings::Get(TEXT("HotAbove")) - 5.f)
		{
			TrainSkill(*It, Felt < 20.f ? TEXT("ColdHardening") : TEXT("HeatHardening"));
		}
		const bool bInSmoke = IsUnderRoof(Character) && !HasEffect(Character, TEXT("SmokeProof"))
			&& IsBuildingNear(Character->GetActorLocation(), OWGSettings::Get(TEXT("FireRadius")), [](const AOWGBuilding& Building)
			{
				return Building.IsLit() && Building.GetRow()->Function == EOWGBuildFunction::OpenFire;
			});
		Character->GetVitals()->TickSecond(Felt, bInSmoke, GetStaminaFactor(*It, Character));
		TickCondition(*It, Character, Felt, bInSmoke, bSwimming);
		AnnounceWeather(*It, Character);
		if (Character->GetVitals()->IsDead())
		{
			KillPlayer(*It, Character);
			continue;
		}
	}
	CheckTrades();
	TickWatchdogs();
	TickLightning();
}

void AOWGGameMode::TickBuildings()
{
	for (AOWGBuilding* Building : Buildings)
	{
		Building->UpdateTimedState();
	}
	SaveShips(/*bAll*/ false);
	TickLoot();
	TickWars();
	TickTunnels();
	TickRain();
	TickFire();
	TickMutter();
	TickSeason();
}

void AOWGGameMode::TickSpoilage()
{
	constexpr int32 Interval = 60;
	const float CoolFactor = FMath::Max(1.f, OWGSettings::Get(TEXT("CoolStorageFactor")));

	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		AOWGCharacter* Character = It->GetPawn<AOWGCharacter>();
		if (Character && UOWGInventoryComponent::Spoil(Character->GetInventory()->GetMutableStacks(), Interval))
		{
			It->ClientNotify(TEXT("Etwas in deinem Inventar ist verdorben."));
		}
	}

	Database.Transaction([&]
	{
		for (AOWGBuilding* Building : Buildings)
		{
			FOWGBuildingRecord Record = Building->GetRecord();
			if (!Record.Contents.IsEmpty())
			{
				const bool bCool = Building->GetRow()->Function == EOWGBuildFunction::CoolStorage;
				UOWGInventoryComponent::Spoil(Record.Contents, bCool ? FMath::RoundToInt32(Interval / CoolFactor) : Interval);
				GnawAt(Building, Record);
				Building->SetRecord(Record);
				Database.SaveBuilding(Record);
			}
		}
		return true;
	});
}

void AOWGGameMode::UpdateMoveSpeed(AOWGCharacter* Character) const
{
	const float WalkSpeed = OWGSettings::Get(TEXT("WalkSpeed"));
	const float SwimSpeed = OWGSettings::Get(TEXT("SwimSpeed"));
	const float StrandedSpeed = OWGSettings::Get(TEXT("StrandedBoatSpeed"));

	// Tragkraft: Grundwert, dazu die Stufe und das Reittier
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGAnimalRow* Mount = Character->RiddenAnimal.IsSet() ? Data.Find<FOWGAnimalRow>(Data.Animals, Character->RiddenAnimal->Type) : nullptr;
	const FOWGAnimalFactors MountFactors = Mount ? AOWGAnimal::ComputeFactors(Character->RiddenAnimal->Traits, AOWGAnimal::IsOldAge(*Mount, Character->RiddenAnimal->BornAt)) : FOWGAnimalFactors();
	const AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	const int32 Stage = Player && Player->ActiveCharacter.IsSet() ? Player->ActiveCharacter->Summary.Stage : 1;
	// Ein Karren im Gepaeck haengt sich an jedes Lasttier.
	const bool bCart = Mount && Mount->CarryBonus > 0 && Character->GetInventory()->CountItem(TEXT("Cart")) > 0;
	Character->GetInventory()->SetCarryLimit(OWGSettings::Get(TEXT("CarryBase")) + (Stage - 1) * OWGSettings::Get(TEXT("CarryPerStage"))
		+ GetSkillBonus(Player, TEXT("Carrying")) + (Mount ? Mount->CarryBonus * MountFactors.Damage : 0.f) + (bCart ? OWGSettings::Get(TEXT("CartCarry")) : 0.f));
	Character->SetCart(bCart);
	Character->SetClimbAngle(OWGSettings::Get(TEXT("ClimbAngle")) * (1.f + GetSkillBonus(Player, TEXT("Climbing"))));

	if (GetWorld()->GetTimeSeconds() < Character->HeldUntil)
	{
		Character->SetMoveSpeed(0.f);
		return;
	}
	const bool bInWater = OWGLand::IsSwimming(GetFeet(Character));
	const float CombatFactor = GetWorld()->GetTimeSeconds() < Character->StaggerUntil ? 0.3f : Character->bBlocking ? 0.5f : 1.f;
	float Speed = (bInWater ? SwimSpeed : WalkSpeed) * Character->GetInventory()->GetSpeedFactor() * CombatFactor;
	if (Character->bSprinting && !Character->bBlocking && !bInWater)
	{
		Speed *= OWGSettings::Get(TEXT("SprintSpeedFactor"));
	}
	if (Character->SailedBoat.IsSet())
	{
		Speed = bInWater ? Data.Find<FOWGBuildableRow>(Data.Buildables, Character->SailedBoat->Type)->Speed * (1.f + GetSkillBonus(Player, TEXT("Seafaring"))) : StrandedSpeed;
	}
	else if (Mount && !bInWater)
	{
		Speed = Mount->Speed * MountFactors.Speed * Character->GetInventory()->GetSpeedFactor() * (1.f + GetSkillBonus(Player, TEXT("Riding"))) * (bCart ? OWGSettings::Get(TEXT("CartSpeed")) : 1.f);
	}
	if (HasEffect(Character, TEXT("Poisoned")))
	{
		Speed *= 0.85f;
	}
	Character->SetMoveSpeed(Speed);
}

void AOWGGameMode::DamagePlayer(AOWGCharacter* Character, float Damage)
{
	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	if (!Player || !Player->ActiveCharacter.IsSet())
	{
		return;
	}
	const int32 Armor = FMath::Min(Character->GetInventory()->SumEquipped([](const FOWGItemRow& Row) { return Row.Armor; }),
		FMath::RoundToInt32(OWGSettings::Get(TEXT("MaxArmor"))));
	const float Guard = Armor * (HasEffect(Character, TEXT("Rage")) ? 0.8f : 1.f); // Im Rausch deckt man sich schlechter.
	Character->GetVitals()->ApplyDamage(Damage * (100.f - Guard) / 100.f);
	if (Character->GetVitals()->IsDead())
	{
		KillPlayer(Player, Character);
	}
}

FVector AOWGGameMode::GetWakeUpLocation(const FOWGCharacterRecord& Record) const
{
	for (const AOWGBuilding* Building : Buildings)
	{
		if (Record.Bed.IsValid() && Building->GetRecord().Id == Record.Bed)
		{
			return Building->GetActorLocation() + FVector(0.0, 0.0, Building->GetRow()->SizeZ * 100.0 + 100.0);
		}
	}
	return Record.Start;
}

void AOWGGameMode::SyncPlayer(AOWGPlayerController* Player) const
{
	Player->SpawnMarker = GetWakeUpLocation(Player->ActiveCharacter.GetValue());
	Player->SyncProgress();
}

void AOWGGameMode::SetBed(AOWGPlayerController* Player, AOWGBuilding* Bed)
{
	if (Bed->GetShip())
	{
		// So gewollt: Sonst waere ein Hausboot ein Startplatz, der ueberall hinfaehrt.
		Player->ClientNotify(TEXT("Ein Bett auf dem Schiff setzt keinen Startplatz. Dafür brauchst du eines an Land."));
		return;
	}
	Player->ActiveCharacter->Bed = Bed->GetRecord().Id;
	SyncPlayer(Player);
	SavePlayer(Player);
	Player->ClientNotify(TEXT("Hier wachst du ab jetzt auf, wenn du stirbst."));
}

void AOWGGameMode::KillPlayer(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	Dismount(Player);
	Character->HeldUntil = 0.0;

	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	const FVector DeathLocation = Character->GetActorLocation();
	EndTrade(Player, TEXT("Handel abgebrochen."));
	Character->bSprinting = false;
	for (FOWGSkill& Skill : Record.Skills)
	{
		Skill.Level *= 1.f - OWGSettings::Get(TEXT("SkillLossPercent")) / 100.f;
	}
	const TArray<FOWGItemStack> Belongings = Character->GetInventory()->TakeEverything();
	const bool bHadBelongings = !Belongings.IsEmpty();

	FOWGVitals Vitals;
	Vitals.Food = OWGSettings::Get(TEXT("RespawnFood"));
	Vitals.Water = OWGSettings::Get(TEXT("RespawnWater"));
	Character->GetVitals()->SetVitals(Vitals);
	Character->Effects.Reset();
	Character->Poison = 0.f;
	Character->BleedUntil = 0.0;
	GiveEffect(Player, Character, TEXT("Weakness"), OWGSettings::Get(TEXT("WeaknessMinutes")) * 60.0);
	Character->TeleportTo(GetWakeUpLocation(Record), FRotator::ZeroRotator);
	UpdateMoveSpeed(Character);

	// Grab und leeres Inventar gemeinsam speichern, sonst koennte ein Absturz alles verdoppeln.
	SaveWith(Player, [&]
	{
		if (bHadBelongings)
		{
			Record.Grave = SpawnLoot(DeathLocation, Belongings, TEXT("Grave"), OWGSettings::Get(TEXT("GraveLifetimeMinutes")), Record.Summary.Epoch);
			Record.GraveLocation = DeathLocation;
		}
		return true;
	});
	SyncPlayer(Player);
	ShowStoryText(Player, TEXT("Death"), FName(), bHadBelongings ? 1 : 2);
}

// ---------------------------------------------------------------- Interaktion

int32 AOWGGameMode::ScaleYield(float Count) const
{
	return FMath::Max(1, FMath::RoundToInt32(Count * GetDefault<UOWGServerConfig>()->ResourceMultiplier));
}

AActor* AOWGGameMode::FindTarget(const AOWGCharacter* Character, bool bAttack) const
{
	constexpr float Range = 220.f;
	const FGuid& Self = Character->GetController<AOWGPlayerController>()->ActiveCharacter->Summary.Id;
	const FVector Origin = Character->GetActorLocation();

	FCollisionObjectQueryParams ObjectTypes(ECC_WorldStatic);
	ObjectTypes.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Character);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(
		Overlaps, Origin, FQuat::Identity, ObjectTypes, FCollisionShape::MakeSphere(Range), Params);

	auto IsInteractive = [&](AActor* Actor)
	{
		if (Cast<AOWGMaster>(Actor))
		{
			return !bAttack;
		}
		if (const AOWGResourceNode* Node = Cast<AOWGResourceNode>(Actor))
		{
			return !Node->IsDepleted();
		}
		if (const AOWGBuilding* Building = Cast<AOWGBuilding>(Actor))
		{
			const bool bHarmful = CanHarm(Self, Building->GetRecord().Owner);
			if (bAttack)
			{
				return bHarmful;
			}
			const EOWGBuildFunction Function = Building->GetRow()->Function;
			if (Function == EOWGBuildFunction::Trap && !Building->GetRow()->bReusable)
			{
				// Fremde Fallen reagieren nur, wenn man sie ueberhaupt bemerkt hat.
				return CanSeeTrap(*Building, Character->GetController());
			}
			if (Building->IsBurning())
			{
				return true; // Loeschen darf jeder.
			}
			// Tueren und Lager des Feindes: vielleicht sind sie offen oder das Schloss gibt nach.
			const bool bOpens = Function == EOWGBuildFunction::Door || Function == EOWGBuildFunction::Storage || Function == EOWGBuildFunction::CoolStorage;
			return Function != EOWGBuildFunction::Structure && Function != EOWGBuildFunction::Keel && Function != EOWGBuildFunction::Trap && (bOpens || !bHarmful);
		}
		if (const AOWGCharacter* Other = Cast<AOWGCharacter>(Actor))
		{
			const AOWGPlayerController* OtherPlayer = Other->GetController<AOWGPlayerController>();
			return bAttack && OtherPlayer && OtherPlayer->ActiveCharacter.IsSet() && CanHarm(Self, OtherPlayer->ActiveCharacter->Summary.Id);
		}
		const AOWGAnimal* Animal = Cast<AOWGAnimal>(Actor);
		return Animal && (bAttack == (!Animal->IsTamed() || CanHarm(Self, Animal->OwnerCharacter)) || (!bAttack && !Animal->IsTamed()));
	};

	AActor* Best = nullptr;
	double BestDistance = TNumericLimits<double>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		const FVector Offset = Actor ? Actor->GetActorLocation() - Origin : FVector::ZeroVector;
		const double Distance = Offset.Size2D();
		// Nur, was ungefaehr vor der Figur steht. Auf einem Acker darf man auch mitten drin stehen.
		const bool bInFront = Distance < 50.0
			|| FVector::DotProduct(Offset.GetSafeNormal2D(), Character->GetActorForwardVector()) > 0.3;
		if (Actor && bInFront && Distance < BestDistance && IsInteractive(Actor))
		{
			Best = Actor;
			BestDistance = Distance;
		}
	}
	return Best;
}

void AOWGGameMode::Interact(AOWGCharacter* Character, FName SelectedItem)
{
	constexpr double Interval = 0.6;
	const float StaminaCost = OWGSettings::Get(TEXT("StaminaPerAction"));

	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !Player->ActiveCharacter.IsSet() || Now - Character->LastInteractTime < Interval)
	{
		return;
	}
	Character->LastInteractTime = Now;
	if (Character->Helm)
	{
		ReleaseHelm(Character);
		return;
	}

	const FName Item = Character->GetInventory()->CountItem(SelectedItem) > 0 ? SelectedItem : FName();
	const FOWGItemRow* InHand = Character->GetInventory()->GetWorn(EOWGEquipSlot::MainHand);
	if (InHand && InHand->ToolType == EOWGToolType::Hammer && RepairBuilding(Player, Character))
	{
		return;
	}
	AActor* Target = FindTarget(Character, /*bAttack*/ false);
	if (Target && !Character->GetVitals()->SpendStamina(StaminaCost))
	{
		Player->ClientNotify(TEXT("Du bist erschöpft."));
		return;
	}

	if (AOWGResourceNode* Node = Cast<AOWGResourceNode>(Target))
	{
		HarvestNode(Player, Character, Node);
	}
	else if (const AOWGMaster* Master = Cast<AOWGMaster>(Target))
	{
		TalkToMaster(Player, Master);
	}
	else if (AOWGAnimal* Animal = Cast<AOWGAnimal>(Target))
	{
		InteractWithAnimal(Player, Character, Animal, Item);
	}
	else if (AOWGBuilding* Building = Cast<AOWGBuilding>(Target))
	{
		InteractWithBuilding(Player, Character, Building, Item);
	}
	else
	{
		// Nichts vor der Figur, aber vielleicht Wasser: trinken und schoepfen
		constexpr double WaterReach = 150.0;
		const FVector Feet = GetFeet(Character);
		const FVector Ahead = Feet + Character->GetActorForwardVector() * WaterReach;
		if (!OWGLand::IsSwimming(Feet) && (Feet.Z > WaterReach || OWGLand::GetWaterDepth(Ahead.X, Ahead.Y) <= 0.0))
		{
			return;
		}
		const FOWGItemRow* Hand = Character->GetInventory()->GetWorn(EOWGEquipSlot::MainHand);
		if (Hand && (Hand->ToolType == EOWGToolType::Rod || Hand->ToolType == EOWGToolType::Net || Hand->ToolType == EOWGToolType::Harpoon))
		{
			Fish(Player, Character, Hand->ToolType);
			return;
		}
		const bool bFresh = GetWaterType(Feet) == EOWGWaterType::Fresh;
		if (bFresh)
		{
			Character->GetVitals()->Eat(0, 25);
		}
		// Mit Gefaess gleich alles vollmachen
		const int32 Free = Character->GetInventory()->GetFreeVessels();
		const bool bTaken = Free > 0 && Character->GetInventory()->AddItem(bFresh ? TEXT("FreshWater") : TEXT("SaltWater"), Free);
		Player->ClientNotify(FString::Printf(TEXT("%s %s"), bFresh ? TEXT("Du trinkst.") : TEXT("Salzwasser kannst du nicht trinken."),
			bTaken ? *FString::Printf(TEXT("+%d Wasser geschöpft."), Free) : TEXT("Mitnehmen geht nur mit freiem Eimer, Schlauch oder Krug.")));
	}
}

void AOWGGameMode::HarvestNode(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGResourceNode* Node)
{
	const FOWGResourceNodeRow* Row = Node->GetRow();
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	if (!Row->ReadKind.IsNone())
	{
		ReadInscription(Player, Row->ReadKind, Node->GetNodeId());
		return;
	}
	const bool bWater = Row->DropItem == TEXT("FreshWater") || Row->DropItem == TEXT("SaltWater");
	if (Row->DropItem == TEXT("FreshWater"))
	{
		Character->GetVitals()->Eat(0, 25);
	}
	if (bWater && Inventory->GetFreeVessels() <= 0)
	{
		Player->ClientNotify(TEXT("Kein Gefäß zur Hand. Wasser trägt man nicht in bloßen Händen."));
		return;
	}
	constexpr int32 PerTier = 1000; // Erst zaehlt die Stufe, dann das Tempo.
	const FOWGItemRow* HandBefore = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	int32 ToolDamage = Row->RequiredTool == EOWGToolType::None ? 1 : Inventory->TakeInHand(
		[&](const FOWGItemRow& Tool) { return Tool.ToolType == Row->RequiredTool ? Tool.Tier * PerTier + Tool.ToolPower : 0; });
	Character->bChoseHand &= Inventory->GetWorn(EOWGEquipSlot::MainHand) == HandBefore;
	const int32 Tier = ToolDamage / PerTier;
	ToolDamage %= PerTier;
	const bool bByHand = ToolDamage <= 0;
	if (bByHand && !Row->bToolOptional)
	{
		Player->ClientNotify(TEXT("Dafür fehlt dir das passende Werkzeug."));
		return;
	}
	if (!bByHand && Tier < Row->MinTier)
	{
		// Prallt ab und leidet trotzdem.
		WearDown(Player, Character, EOWGEquipSlot::MainHand, FMath::RoundToInt32(OWGSettings::Get(TEXT("WeakToolWear"))));
		Player->ClientNotify(FString::Printf(TEXT("Werkzeug zu schwach. %s braucht Stufe %d, deins hat %d."), *Row->DisplayName, Row->MinTier, Tier));
		return;
	}
	if (bByHand)
	{
		ToolDamage = Row->Health;
	}
	else if (Row->RequiredTool != EOWGToolType::None)
	{
		if (Inventory->IsBlunt(EOWGEquipSlot::MainHand))
		{
			ToolDamage = FMath::Max(1, FMath::RoundToInt32(ToolDamage * OWGSettings::Get(TEXT("BluntFactor"))));
		}
		// Hartes nutzt staerker ab als Weiches.
		WearDown(Player, Character, EOWGEquipSlot::MainHand, Tier == Row->MinTier && Tier > 0 ? 2 : 1);
	}
	const FName Skill = Row->RequiredTool == EOWGToolType::Axe ? TEXT("Woodcutting") : Row->RequiredTool == EOWGToolType::Pickaxe ? TEXT("Mining")
		: Row->RequiredTool == EOWGToolType::Shovel ? TEXT("Digging") : TEXT("Gathering");
	const int32 Damage = FMath::RoundToInt32(ToolDamage * (1.f + GetSkillBonus(Player, Skill)));
	TrainSkill(Player, Skill);
	if (Damage < Node->GetHealth())
	{
		Node->ApplyDamage(Damage);
		Player->ClientNotify(FString::Printf(TEXT("%s: %d / %d"), *Row->DisplayName, Node->GetHealth(), Row->Health));
		return;
	}

	const float Share = (bByHand && Row->RequiredTool != EOWGToolType::None ? 0.5f : 1.f) * (Skill == TEXT("Gathering") ? 1.f + GetSkillBonus(Player, Skill) : 1.f);
	const int32 Count = bWater ? FMath::Min(Inventory->GetFreeVessels(), ScaleYield(float(Row->DropCount))) : ScaleYield(float(Row->DropCount) * Share);
	if (!Inventory->AddItem(Row->DropItem, Count))
	{
		Player->ClientNotify(TEXT("Dein Inventar ist voll."));
		return;
	}
	Node->SetDepleted(true);
	ScheduleRespawn(Node, float(GetRespawnSeconds(*Row)));
	Player->ClientNotify(FString::Printf(TEXT("+%d %s"), Count, *FindItem(Row->DropItem)->DisplayName));
	AddExtraDrops(Player, Character, *Row, Share);
	AddProgress(Player, EOWGQuestType::Gather, Row->DropItem, Count);
	SaveWith(Player, [&] { return Database.SaveDepletedNode(Node->GetNodeId(), UnixNow()); });
}

void AOWGGameMode::InteractWithBuilding(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item)
{
	if (Building->IsBurning())
	{
		UOWGInventoryComponent* Inventory = Character->GetInventory();
		if (Inventory->RemoveItems({ { TEXT("FreshWater"), 1 } }) || Inventory->RemoveItems({ { TEXT("SaltWater"), 1 } }))
		{
			Extinguish(Building);
			Player->ClientNotify(TEXT("Gelöscht!"));
		}
		else
		{
			Player->ClientNotify(TEXT("Es brennt! Zum Löschen brauchst du Wasser."));
		}
		return;
	}
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	if (Building->GetRow()->Function == EOWGBuildFunction::Trap && !Building->GetRow()->bReusable)
	{
		InteractWithTrap(Player, Character, Building);
		return;
	}
	const EOWGBuildFunction Function = Building->GetRow()->Function;
	const bool bStorage = Function == EOWGBuildFunction::Storage || Function == EOWGBuildFunction::CoolStorage;
	if (bStorage || Function == EOWGBuildFunction::Door)
	{
		if (HandleLock(Player, Character, Building, Item))
		{
			return;
		}
		if (!CanOpen(Player, Character, Building))
		{
			Player->ClientNotify(TEXT("Verschlossen."));
		}
		else if (bStorage)
		{
			Player->OpenStorage = Building;
			ShowStorage(Player, Character, Building);
		}
		else
		{
			ToggleDoor(Player, Building);
		}
		return;
	}
	if (Function == EOWGBuildFunction::Inscription)
	{
		const FName Epoch = Building->GetRow()->Epoch;
		ReadInscription(Player, Epoch == TEXT("Roman") ? TEXT("Tablet") : Epoch == TEXT("Medieval") ? TEXT("Chronicle") : TEXT("Runes"), Building->GetRecord().Id.ToString());
		return;
	}
	if (CanHarm(Self, Building->GetRecord().Owner))
	{
		AttackBuilding(Player, Character, Building);
		return;
	}
	if (Building->GetRow()->Function == EOWGBuildFunction::Field)
	{
		InteractWithField(Player, Character, Building, Item);
		return;
	}
	if (Function == EOWGBuildFunction::Helm)
	{
		TakeHelm(Player, Character, Building);
		return;
	}
	const bool bSiege = Function == EOWGBuildFunction::Siege || Function == EOWGBuildFunction::Ballista;
	const bool bBed = Function == EOWGBuildFunction::Bed;
	if (bSiege || bBed || Function == EOWGBuildFunction::Boat)
	{
		if (!CanAccess(Self, Building))
		{
			Player->ClientNotify(TEXT("Das gehört jemand anderem."));
		}
		else if (bBed)
		{
			SetBed(Player, Building);
		}
		else if (bSiege)
		{
			FireSiege(Player, Character, Building);
		}
		else
		{
			MountBoat(Player, Character, Building);
		}
		return;
	}

	if (CollectJob(Player, Character, Building, Item))
	{
		return;
	}

	// Feuer und Lampen nachfuellen
	const int64 SecondsPerFuel = int64(OWGSettings::Get(TEXT("FuelMinutes")) * 60.f);
	const int64 MaxBurnTime = int64(OWGSettings::Get(TEXT("FireMaxMinutes")) * 60.f);
	const FOWGItemRow* ItemRow = FindItem(Item);
	if (!ItemRow || !IsFuel(Item, *ItemRow))
	{
		Player->ClientNotify(TEXT("Wähle Holz, Kohle, Öl, Talg oder Kerzen zum Nachlegen."));
		return;
	}
	FOWGBuildingRecord Record = Building->GetRecord();
	const int64 Now = UnixNow();
	if (Record.FuelUntil - Now > MaxBurnTime - SecondsPerFuel)
	{
		Player->ClientNotify(TEXT("Mehr Brennstoff passt nicht hinein."));
		return;
	}
	Character->GetInventory()->RemoveItems({ { Item, 1 } });
	Record.FuelUntil = FMath::Max(Record.FuelUntil, Now) + SecondsPerFuel;
	Building->SetRecord(Record);
	Player->ClientNotify(FString::Printf(TEXT("Brennt noch %d Minuten."), int32((Record.FuelUntil - Now) / 60)));
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
}

void AOWGGameMode::InteractWithField(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Field, FName Item)
{
	const float BaseYield = OWGSettings::Get(TEXT("CropYield"));
	const float FertilizerBonus = OWGSettings::Get(TEXT("FertilizerFactor"));
	const double WateringSpeedup = OWGSettings::Get(TEXT("WateringFactor"));

	UOWGInventoryComponent* Inventory = Character->GetInventory();
	FOWGBuildingRecord Record = Field->GetRecord();
	const int64 Now = UnixNow();
	if (!AreFriends(Player->ActiveCharacter->Summary.Id, Record.Owner))
	{
		Player->ClientNotify(TEXT("Dieser Acker gehört jemand anderem."));
		return;
	}

	if (Record.Crop.IsNone())
	{
		const FOWGItemRow* Row = FindItem(Item);
		const bool bFertilizer = Item == TEXT("TurboFertilizer") || Item == TEXT("Manure") || Item == TEXT("Compost") || Item == TEXT("Ash");
		if (bFertilizer && !Record.bFertilized)
		{
			Record.bFertilized = true;
			Player->ClientNotify(TEXT("Der Acker ist gedüngt."));
		}
		else if (Row && Row->GrowMinutes > 0)
		{
			const FName Biome = OWGBiomeMap::GetBiomeAt(Record.Location);
			if (!Row->Biomes.Contains(Biome))
			{
				Player->ClientNotify(FString::Printf(TEXT("%s wächst in diesem Biom nicht."), *Row->DisplayName));
				return;
			}
			if (GetWorldState()->GetSeason() == EOWGSeason::Winter)
			{
				Player->ClientNotify(TEXT("Im Winter kannst du nicht säen."));
				return;
			}
			Record.Crop = Item;
			const int32 GrowMinutes = FMath::Max(1, FMath::RoundToInt32(Row->GrowMinutes * OWGSettings::Get(TEXT("GrowTimeFactor"))));
			Record.RipeAt = Now + int64(GrowMinutes) * 60;
			Player->ClientNotify(FString::Printf(TEXT("%s gesät, reif in %d Minuten."), *Row->DisplayName, GrowMinutes));
		}
		else
		{
			Player->ClientNotify(TEXT("Wähle Saatgut oder Dünger (Mist, Kompost, Asche)."));
			return;
		}
		Inventory->RemoveItems({ { Item, 1 } });
	}
	else if (Record.RipeAt > Now && Item == TEXT("TurboFertilizer") && !Record.bFertilized && Inventory->RemoveItems({ { Item, 1 } }))
	{
		Record.bFertilized = true;
		Record.RipeAt = Now + int64((Record.RipeAt - Now) / OWGSettings::Get(TEXT("TurboGrowth")));
		Player->ClientNotify(TEXT("Der Dünger schießt in die Halme."));
	}
	else if (Record.RipeAt > Now)
	{
		if (Record.bWatered || !Inventory->RemoveItems({ { TEXT("FreshWater"), 1 } }))
		{
			const TCHAR* Hint = Record.bWatered ? TEXT("") : TEXT(" Mit Süßwasser geht es schneller.");
			Player->ClientNotify(FString::Printf(TEXT("Reif in %d Minuten.%s"), int32((Record.RipeAt - Now) / 60 + 1), Hint));
			return;
		}
		Record.bWatered = true;
		Record.RipeAt = Now + int64((Record.RipeAt - Now) * WateringSpeedup);
		Player->ClientNotify(TEXT("Du bewässerst den Acker."));
	}
	else
	{
		const FName Crop = Record.Crop;
		// Mit der Sichel sauber geerntet, ohne geht die Haelfte verloren.
		const bool bSickle = Inventory->GetToolTier(EOWGToolType::Sickle) > 0;
		const int32 Count = ScaleYield(BaseYield * (Record.bFertilized ? FertilizerBonus : 1.f) * (bSickle ? 1.f : 0.5f)
			* (1.f + GetSkillBonus(Player, TEXT("Gathering")) + GetSkillBonus(Player, TEXT("Farmer"))));
		if (!Inventory->AddItem(Crop, Count))
		{
			Player->ClientNotify(TEXT("Dein Inventar ist voll."));
			return;
		}
		Record.Crop = FName();
		Record.RipeAt = 0;
		Record.bFertilized = false;
		Record.bWatered = false;
		Player->ClientNotify(FString::Printf(TEXT("Geerntet: +%d %s%s"), Count, *FindItem(Crop)->DisplayName, bSickle ? TEXT("") : TEXT(" (mit Sichel wäre es doppelt so viel)")));
		Inventory->WearTool(EOWGToolType::Sickle, 1);
		TrainSkill(Player, TEXT("Gathering"));
		TrainSkill(Player, TEXT("Farmer"));
		AddProgress(Player, EOWGQuestType::Harvest, Crop, Count);
	}

	Field->SetRecord(Record);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
}

void AOWGGameMode::InteractWithAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item)
{
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	const FOWGAnimalRow* Row = Animal->GetRow();
	const int64 Now = UnixNow();
	if (!Animal->IsTamed())
	{
		FeedWildAnimal(Player, Character, Animal, Item);
		return;
	}

	const FString Name = Animal->GetDisplayName();
	if (AreFriends(Self, Animal->OwnerCharacter) && FeedTamed(Player, Character, Animal, Item))
	{
		return;
	}
	const bool bHungry = NeedsFood(*Animal) && Animal->FedUntil < Now;
	const bool bCanCollect = !bHungry && AreFriends(Self, Animal->OwnerCharacter) && !Row->Renewables.IsEmpty() && !Animal->IsYoung();
	if (bCanCollect && Now >= Animal->ProductReadyAt)
	{
		for (const FName Product : Row->Renewables)
		{
			Character->GetInventory()->AddItem(Product, ScaleYield(OWGSettings::Get(TEXT("AnimalProductCount"))));
		}
		Animal->ProductReadyAt = Now + int64(Row->ProductMinutes) * 60;
		Player->ClientNotify(FString::Printf(TEXT("%s versorgt und Erträge eingesammelt."), *Name));
		SaveWith(Player, [&] { return Database.SaveAnimal(MakeRecord(Animal)); });
		return;
	}
	if (Row->Category == EOWGAnimalCategory::Transport && Self == Animal->OwnerCharacter && !Animal->IsYoung())
	{
		MountAnimal(Player, Character, Animal);
		return;
	}
	const FString More = bHungry ? FString(TEXT(", hungrig. Füttere es oder füll einen Futtertrog.")) : bCanCollect ? FString::Printf(TEXT(", liefert in %d Minuten wieder etwas"), int32((Animal->ProductReadyAt - Now) / 60 + 1)) : FString();
	Player->ClientNotify(FString::Printf(TEXT("%s: %d / %d Leben%s"), *Name, Animal->GetHealth(), Animal->GetMaxHealth(), *More));
}

void AOWGGameMode::KillAnimal(AOWGPlayerController* Hunter, AOWGAnimal* Animal)
{
	const FOWGAnimalRow* Row = Animal->GetRow();
	// Grosse Tiere geben mehr als kleine, Jungtiere weniger und anderes als ausgewachsene.
	const int32 Count = ScaleYield(FMath::Max(1.f, Animal->GetCurrentSize() * Animal->GetFactors().Loot * OWGSettings::Get(TEXT("AnimalLootPerMeter"))));
	const TArray<FName>& Products = Animal->IsYoung() ? Row->YoungProducts : Row->Products;
	const FGuid TamedId = Animal->TamedId;

	if (Hunter)
	{
		if (Row->bHuman)
		{
			Hunter->ClientNotify(FString::Printf(TEXT("%s bricht zusammen. Du durchsuchst, was bleibt."), *Row->DisplayName));
			for (const FName Product : Products)
			{
				Hunter->GetPawn<AOWGCharacter>()->GetInventory()->AddItem(Product, 1);
			}
		}
		else
		{
			Hunter->ClientNotify(FString::Printf(TEXT("%s erlegt."), *Animal->GetDisplayName()));
			Butcher(Hunter, Animal, Products, Count);
			Hunter->GetPawn<AOWGCharacter>()->DirtyAt -= OWGSettings::Get(TEXT("BloodyMinutes")) * 60.0;
		}
		AddLuckyFind(Hunter, Row->RandomDrops);
		AddExperience(Hunter, Animal->GetFactors().Experience);
		HandleStoryKill(Hunter, Animal);
		AddProgress(Hunter, EOWGQuestType::Hunt, Animal->GetType(), 1);
		if (Row->Category == EOWGAnimalCategory::Boss)
		{
			AddProgress(Hunter, EOWGQuestType::Hunt, TEXT("Boss"), 1);
			AddExperience(Hunter, FMath::RoundToInt32(OWGSettings::Get(TEXT("XpBoss"))));
			TryAdvance(Hunter);
		}
	}
	else
	{
		TArray<FOWGItemStack> Loot;
		for (const FName Product : Products)
		{
			FOWGItemStack& Stack = Loot.AddDefaulted_GetRef();
			Stack.Item = Product;
			Stack.Count = FMath::Min(Count, FindItem(Product)->MaxStack);
			Stack.SpoilIn = FindItem(Product)->SpoilMinutes * 60;
		}
		SpawnLoot(Animal->GetActorLocation(), Loot, TEXT("LootSack"), OWGSettings::Get(TEXT("LootLifetimeMinutes")));
	}

	if (!TamedId.IsValid())
	{
		ScheduleAnimalRespawn(Animal);
	}
	Animal->Destroy();
	auto ForgetAnimal = [&] { return !TamedId.IsValid() || Database.DeleteAnimal(TamedId); };
	if (Hunter)
	{
		SaveWith(Hunter, ForgetAnimal);
	}
	else
	{
		ForgetAnimal();
	}
}

// ---------------------------------------------------------------- Reiten, Boote, Lager

void AOWGGameMode::MountAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal)
{
	if (Character->RiddenAnimal.IsSet() || Character->SailedBoat.IsSet())
	{
		return;
	}
	// In der Datenbank bleibt das Tier stehen, wo es war. Selbst nach einem Absturz geht es nicht verloren.
	FOWGTamedAnimalRecord Record = MakeRecord(Animal);
	Character->SetMount(Record.Type, Record.Traits, Animal->IsOld());
	Character->RiddenAnimal = MoveTemp(Record);
	Animal->Destroy();
	UpdateMoveSpeed(Character);
	Player->ClientNotify(TEXT("Aufgesessen. Mit C steigst du ab."));
}

void AOWGGameMode::TakeHelm(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Helm)
{
	if (!CanAccess(Player->ActiveCharacter->Summary.Id, Helm))
	{
		Player->ClientNotify(TEXT("Das gehört jemand anderem."));
		return;
	}
	for (TActorIterator<AOWGCharacter> It(GetWorld()); It; ++It)
	{
		// Auch zwei Ruder auf einem Schiff bekommen nur einen Steuermann.
		if (It->Helm && It->Helm->GetShip() == Helm->GetShip())
		{
			Player->ClientNotify(TEXT("Am Ruder steht schon jemand."));
			return;
		}
	}
	Character->Helm = Helm;
	Player->ClientNotify(TEXT("Du stehst am Ruder. W und S: Fahrt, A und D: lenken, E oder C: loslassen."));
}

void AOWGGameMode::ReleaseHelm(AOWGCharacter* Character)
{
	if (AOWGShip* Ship = Character->Helm ? Cast<AOWGShip>(Character->Helm->GetAttachParentActor()) : nullptr)
	{
		Ship->Steer(nullptr, 0.f, 0.f);
	}
	Character->Helm = nullptr;
}

void AOWGGameMode::TickHelm(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	constexpr double Reach = 300.0;
	if (!Character->Helm)
	{
		return;
	}
	if (!IsValid(Character->Helm) || !Character->Helm->GetShip()
		|| FVector::Dist(Character->Helm->GetActorLocation(), Character->GetActorLocation()) > Reach)
	{
		ReleaseHelm(Character);
		return;
	}
	if (Character->Helm->GetShip()->IsMoving())
	{
		TrainSkill(Player, TEXT("Seafaring"));
	}
}

void AOWGGameMode::MountBoat(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Boat)
{
	if (Character->RiddenAnimal.IsSet() || Character->SailedBoat.IsSet())
	{
		return;
	}
	FOWGBuildingRecord Record = Boat->GetRecord();
	RemoveBuilding(Boat);
	Character->SetMount(Record.Type);
	Character->SailedBoat = MoveTemp(Record);
	UpdateMoveSpeed(Character);
	Player->ClientNotify(TEXT("Leinen los! Mit C gehst du von Bord."));
}

void AOWGGameMode::Dismount(AOWGPlayerController* Player)
{
	AOWGCharacter* Character = Player->GetPawn<AOWGCharacter>();
	if (!Character || !Database.IsOpen())
	{
		return;
	}
	ReleaseHelm(Character);
	// Beim Herunterfahren nur noch speichern, neue Objekte darf die Welt dann nicht mehr bekommen.
	const bool bCanSpawn = !GetWorld()->bIsTearingDown;
	const FVector Feet = Character->GetActorLocation() - FVector(0.0, 0.0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	if (Character->RiddenAnimal.IsSet())
	{
		FOWGTamedAnimalRecord Record = Character->RiddenAnimal.GetValue();
		Character->RiddenAnimal.Reset();
		Record.Location = OWGBiomeMap::Wrap(Feet + Character->GetActorRightVector() * 200.0);
		Database.SaveAnimal(Record);
		if (bCanSpawn)
		{
			SpawnTamedAnimal(Record);
		}
	}
	else if (Character->SailedBoat.IsSet())
	{
		FOWGBuildingRecord Record = Character->SailedBoat.GetValue();
		Character->SailedBoat.Reset();
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, Record.Type);
		Record.Location = OWGBiomeMap::Wrap(Feet + Character->GetActorRightVector() * (Row->SizeY * 50.0 + 80.0));
		Record.Location.Z = FOWGPlacement::GetFloatHeight(*Row, Record.Location);
		Record.Yaw = float(Character->GetActorRotation().Yaw);
		Database.SaveBuilding(Record);
		if (bCanSpawn)
		{
			SpawnBuilding(Record);
		}
	}
	else
	{
		return;
	}
	Character->SetMount(FName());
	UpdateMoveSpeed(Character);
}

void AOWGGameMode::ShowStorage(AOWGPlayerController* Player, const AOWGCharacter* Character, const AOWGBuilding* Storage) const
{
	Player->ClientShowStorage(Storage->GetRow()->DisplayName, Storage->GetRecord().Contents, Character->GetInventory()->GetStacks());
}

void AOWGGameMode::MoveStorage(AOWGPlayerController* Player, FName Item, bool bStore)
{
	constexpr double Range = 600.0;

	AOWGCharacter* Character = GetActingCharacter(Player);
	AOWGBuilding* Storage = Player->OpenStorage.Get();
	const FOWGItemRow* Row = FindItem(Item);
	// Zugriff neu pruefen: Seit dem Oeffnen kann ein Krieg begonnen haben.
	if (!Character || !Storage || !Row || FVector::Dist(Storage->GetActorLocation(), Character->GetActorLocation()) > Range
		|| !CanOpen(Player, Character, Storage))
	{
		return;
	}

	FOWGBuildingRecord Record = Storage->GetRecord();
	TArray<FOWGItemStack>& Own = Character->GetInventory()->GetMutableStacks();
	TArray<FOWGItemStack>& From = bStore ? Own : Record.Contents;
	TArray<FOWGItemStack>& To = bStore ? Record.Contents : Own;
	int32 Available = 0;
	for (const FOWGItemStack& Stack : From)
	{
		Available += Stack.Item == Item ? Stack.Count : 0;
	}
	if (!UOWGInventoryComponent::Move(From, To, Item, FMath::Min(Available, Row->MaxStack)))
	{
		Player->ClientNotify(TEXT("Dafür ist kein Platz."));
		return;
	}
	Storage->SetRecord(Record);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
	// Leere Beute raeumt TickLoot weg, die Anzeige bleibt bis dahin gueltig.
	if (Record.Contents.IsEmpty())
	{
		ForgetGrave(Record.Id);
	}
	ShowStorage(Player, Character, Storage);
}

// ---------------------------------------------------------------- Handwerk und Bauen

void AOWGGameMode::UseItem(AOWGPlayerController* Player, FName Item)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	const FOWGItemRow* Row = FindItem(Item);
	if (!Character || !Row)
	{
		return;
	}
	if (Row->Slot != EOWGEquipSlot::None)
	{
		if (Character->GetInventory()->Equip(Item))
		{
			Character->bChoseHand |= Row->Slot == EOWGEquipSlot::MainHand;
			UpdateMoveSpeed(Character);
			Player->ClientNotify(FString::Printf(TEXT("%s angelegt."), *Row->DisplayName));
		}
		return;
	}
	if (Character->GetInventory()->CountItem(Item) > 0 && UseSpecial(Player, Character, Item))
	{
		return;
	}
	if (Item == TEXT("RecipeFragment"))
	{
		ReadFragments(Player, Character);
		return;
	}
	if (Row->Food <= 0 && Row->Water <= 0 && Row->Heal <= 0 && !Row->bCuresPoison && !Row->bStopsBleeding && !Row->bCuresSickness && Row->Effect.IsNone())
	{
		Player->ClientNotify(FString::Printf(TEXT("%s kannst du nicht essen, trinken oder anlegen."), *Row->DisplayName));
		return;
	}
	if (Character->GetInventory()->RemoveItems({ { Item, 1 } }))
	{
		Character->GetVitals()->Eat(Row->Food, Row->Water);
		ApplyRemedy(Player, Character, *Row);
		if (Row->Food >= FMath::RoundToInt32(OWGSettings::Get(TEXT("MealFood"))))
		{
			GiveEffect(Player, Character, TEXT("WellFed"), OWGSettings::Get(TEXT("WellFedMinutes")) * 60.0);
		}
	}
}

void AOWGGameMode::MoveSlot(AOWGPlayerController* Player, int32 From, int32 To)
{
	if (AOWGCharacter* Character = GetActingCharacter(Player))
	{
		Character->GetInventory()->MoveSlot(From, To);
	}
}

void AOWGGameMode::DropItem(AOWGPlayerController* Player, FName Item)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	const FOWGItemRow* Row = FindItem(Item);
	if (!Character || !Row)
	{
		return;
	}
	TArray<FOWGItemStack>& Stacks = Character->GetInventory()->GetMutableStacks();
	const int32 Index = Stacks.IndexOfByPredicate([&](const FOWGItemStack& Stack) { return Stack.Item == Item; });
	if (Index == INDEX_NONE)
	{
		return;
	}
	const FOWGItemStack Dropped = Stacks[Index];
	Stacks.RemoveAt(Index);
	UpdateMoveSpeed(Character);
	SaveWith(Player, [&]
	{
		SpawnLoot(Character->GetActorLocation(), { Dropped }, TEXT("LootSack"), OWGSettings::Get(TEXT("LootLifetimeMinutes")));
		return true;
	});
	Player->ClientNotify(FString::Printf(TEXT("%d x %s abgelegt."), Dropped.Count, *Row->DisplayName));
}

void AOWGGameMode::Unequip(AOWGPlayerController* Player, EOWGEquipSlot Slot)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	if (Character && !Character->GetInventory()->Unequip(Slot))
	{
		Player->ClientNotify(TEXT("Ablegen geht nicht: Der Platz ist leer oder dein Inventar voll."));
	}
}

void AOWGGameMode::Craft(AOWGPlayerController* Player, FName RecipeId)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGRecipeRow* Recipe = Data.Find<FOWGRecipeRow>(Data.Recipes, RecipeId);
	if (!Character || !Recipe)
	{
		return;
	}
	if (!Player->KnowsRecipe(RecipeId, *Recipe))
	{
		Player->ClientNotify(TEXT("Dieses Rezept kennst du nicht."));
		return;
	}
	const FString Problem = FindRecipeProblem(Player, Character, *Recipe);
	if (!Problem.IsEmpty())
	{
		Player->ClientNotify(Problem);
		return;
	}

	if (Recipe->Seconds > 0.f)
	{
		StartJob(Player, Character, RecipeId, *Recipe);
		return;
	}
	if (!Recipe->Station.IsNone() && !IsBuildingNear(Character->GetActorLocation(), StationRange,
		[&](const AOWGBuilding& Building) { return IsStationFor(Building, *Recipe); }))
	{
		Player->ClientNotify(DescribeMissingStation(*Recipe));
		return;
	}

	UOWGInventoryComponent* Inventory = Character->GetInventory();
	if (!Inventory->Pay(Recipe->Ingredients, Recipe->Heat, Recipe->Fuel, Recipe->Output, Recipe->Count))
	{
		Player->ClientNotify(TEXT("Dir fehlen Zutaten oder Platz im Inventar."));
		return;
	}
	Inventory->ImproveLast(Recipe->Output, GetSkillBonus(Player, Recipe->Profession));
	for (const TPair<FName, int32>& Pair : Recipe->Byproducts)
	{
		Inventory->AddItem(Pair.Key, Pair.Value);
	}
	FinishCraft(Player, Character, *Recipe, 1);
	Player->ClientNotify(FString::Printf(TEXT("Hergestellt: %d x %s"), Recipe->Count, *FindItem(Recipe->Output)->DisplayName));
	AddProgress(Player, EOWGQuestType::Craft, Recipe->Output, Recipe->Count);
	CountForeignGoods(Player, Recipe->Ingredients);
	SavePlayer(Player);
}

void AOWGGameMode::StartJob(AOWGPlayerController* Player, AOWGCharacter* Character, FName RecipeId, const FOWGRecipeRow& Recipe)
{
	const int32 MaxJobs = FMath::Max(1, FMath::RoundToInt32(OWGSettings::Get(TEXT("StationQueue"))));
	// Das Geraet mit der wenigsten Arbeit. Es kann immer nur eine Sache auf einmal.
	AOWGBuilding* Best = nullptr;
	bool bAnyNear = false;
	for (AOWGBuilding* Building : Buildings)
	{
		if (FVector::Dist(Building->GetActorLocation(), Character->GetActorLocation()) >= StationRange || Building->IsBurning()
			|| !IsStationFor(*Building, Recipe) || !CanAccess(Player->ActiveCharacter->Summary.Id, Building))
		{
			continue;
		}
		bAnyNear = true;
		const FOWGBuildingRecord& Record = Building->GetRecord();
		const bool bFits = !FindJob(Record) || (Record.JobRecipe == RecipeId && Record.JobCount < MaxJobs);
		if (bFits && (!Best || Record.JobCount < Best->GetRecord().JobCount))
		{
			Best = Building;
		}
	}
	if (!Best)
	{
		Player->ClientNotify(bAnyNear ? FString(TEXT("Alle passenden Geräte sind voll oder mit etwas anderem beschäftigt.")) : DescribeMissingStation(Recipe));
		return;
	}
	if (!Character->GetInventory()->Pay(Recipe.Ingredients, Recipe.Heat, Recipe.Fuel))
	{
		Player->ClientNotify(TEXT("Dir fehlen Zutaten oder Brennstoff."));
		return;
	}
	FinishCraft(Player, Character, Recipe, 1);
	UpdateMoveSpeed(Character);

	FOWGBuildingRecord Record = Best->GetRecord();
	const int64 Seconds = GetJobSeconds(Recipe);
	if (!FindJob(Record))
	{
		Record.JobCount = 0;
	}
	if (Record.JobCount == 0 || CountFinished(Record, Recipe) == Record.JobCount)
	{
		// Das Geraet stand still: Was schon fertig ist, bleibt fertig, der neue Durchgang beginnt jetzt.
		Record.JobStartedAt = UnixNow() - Record.JobCount * Seconds;
	}
	Record.JobRecipe = RecipeId;
	++Record.JobCount;
	const int64 Remaining = Record.JobStartedAt + Record.JobCount * Seconds - UnixNow();
	Best->SetRecord(Record);
	Player->ClientNotify(FString::Printf(TEXT("%s: %s, alles fertig in %d Sekunden. Abholen mit E."),
		*Best->GetRow()->DisplayName, *FindItem(Recipe.Output)->DisplayName, int32(Remaining)));
	CountForeignGoods(Player, Recipe.Ingredients);
	// Zutaten und Arbeit gemeinsam speichern, sonst koennte ein Absturz sie verdoppeln.
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
}

bool AOWGGameMode::CollectJob(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building, FName Item)
{
	FOWGBuildingRecord Record = Building->GetRecord();
	const FOWGRecipeRow* Recipe = FindJob(Record);
	const bool bStation = Building->GetRow()->Function == EOWGBuildFunction::Station;
	if (!Recipe)
	{
		if (bStation)
		{
			Player->ClientNotify(FString::Printf(TEXT("%s: Wähle im Inventar ein Rezept."), *Building->GetRow()->DisplayName));
		}
		return bStation;
	}
	if (!CanAccess(Player->ActiveCharacter->Summary.Id, Building))
	{
		if (bStation)
		{
			Player->ClientNotify(TEXT("Das gehört jemand anderem."));
		}
		return bStation;
	}

	const FOWGItemRow* Output = FindItem(Recipe->Output);
	const int32 Finished = CountFinished(Record, *Recipe);
	if (Finished == 0)
	{
		const FOWGItemRow* InHand = FindItem(Item);
		if (!bStation && InHand && IsFuel(Item, *InHand))
		{
			return false; // Am Feuer lieber nachlegen
		}
		const int64 Remaining = Record.JobStartedAt + GetJobSeconds(*Recipe) - UnixNow();
		Player->ClientNotify(FString::Printf(TEXT("%s: nächstes in %d Sekunden, noch %d Durchgänge."), *Output->DisplayName, int32(Remaining), Record.JobCount));
		return true;
	}

	int32 Taken = 0;
	while (Taken < Finished && Character->GetInventory()->AddItem(Recipe->Output, Recipe->Count))
	{
		++Taken;
		Character->GetInventory()->ImproveLast(Recipe->Output, GetSkillBonus(Player, Recipe->Profession));
		for (const TPair<FName, int32>& Pair : Recipe->Byproducts)
		{
			Character->GetInventory()->AddItem(Pair.Key, Pair.Value);
		}
	}
	if (Taken == 0)
	{
		Player->ClientNotify(TEXT("Dein Inventar ist voll."));
		return true;
	}
	UpdateMoveSpeed(Character);
	Record.JobCount -= Taken;
	Record.JobStartedAt += Taken * GetJobSeconds(*Recipe);
	if (Record.JobCount == 0)
	{
		Record.JobRecipe = FName();
	}
	Building->SetRecord(Record);
	const int32 Count = Taken * Recipe->Count;
	Player->ClientNotify(Record.JobCount > 0
		? FString::Printf(TEXT("+%d %s, noch %d Durchgänge"), Count, *Output->DisplayName, Record.JobCount)
		: FString::Printf(TEXT("+%d %s"), Count, *Output->DisplayName));
	AddProgress(Player, EOWGQuestType::Craft, Recipe->Output, Count);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
	return true;
}

TArray<FOWGItemStack> AOWGGameMode::GetLootOf(const FOWGBuildingRecord& Record) const
{
	TArray<FOWGItemStack> Loot = Record.Contents;
	if (const FOWGRecipeRow* Recipe = FindJob(Record))
	{
		const FOWGItemRow* Row = FindItem(Recipe->Output);
		for (int32 Count = CountFinished(Record, *Recipe) * Recipe->Count; Count > 0; Count -= Row->MaxStack)
		{
			FOWGItemStack& Stack = Loot.AddDefaulted_GetRef();
			Stack.Item = Recipe->Output;
			Stack.Count = FMath::Min(Count, Row->MaxStack);
			Stack.SpoilIn = Row->SpoilMinutes * 60;
		}
	}
	return Loot;
}

void AOWGGameMode::Build(AOWGPlayerController* Player, FName BuildableId, const FVector& Location, uint8 Rotation, const AOWGShip* Ship)
{
	const int64 InitialBurnTime = int64(OWGSettings::Get(TEXT("FireStartMinutes")) * 60.f);

	AOWGCharacter* Character = GetActingCharacter(Player);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, BuildableId);
	if (!Character || !Row)
	{
		return;
	}
	if (!Player->CanUse(Row->Epoch, Row->Stage))
	{
		Player->ClientNotify(TEXT("Das kannst du noch nicht bauen."));
		return;
	}

	if (Row->Function == EOWGBuildFunction::Field && Character->GetInventory()->GetToolPower(EOWGToolType::Hoe) <= 0)
	{
		Player->ClientNotify(TEXT("Zum Umgraben brauchst du eine Hacke."));
		return;
	}
	if (Row->bNeedsHammer && Character->GetInventory()->GetToolTier(EOWGToolType::Hammer) <= 0)
	{
		Player->ClientNotify(TEXT("Dafür brauchst du einen Bauhammer."));
		return;
	}
	const float Yaw = Rotation % FOWGPlacement::RotationSteps * (360.f / FOWGPlacement::RotationSteps);
	if (Ship && !CanAccess(Player->ActiveCharacter->Summary.Id, Ship))
	{
		Player->ClientNotify(TEXT("Das Schiff gehört jemand anderem."));
		return;
	}
	const FVector Place = Ship ? Ship->GetActorTransform().TransformPosition(Location) : Location;
	const FString Problem = Location.ContainsNaN() ? FString(TEXT("Ungültiger Platz."))
		: FOWGPlacement::Check(*Character, *Row, Place, Yaw + (Ship ? float(Ship->GetActorRotation().Yaw) : 0.f), Ship);
	if (!Problem.IsEmpty())
	{
		Player->ClientNotify(Problem);
		return;
	}
	if (!Character->GetInventory()->RemoveItems(Row->Cost))
	{
		Player->ClientNotify(TEXT("Dir fehlt Baumaterial."));
		return;
	}

	const bool bBurns = Row->Function == EOWGBuildFunction::OpenFire || Row->Function == EOWGBuildFunction::VentedFire
		|| Row->Function == EOWGBuildFunction::Light;
	FOWGBuildingRecord Record;
	Record.Id = FGuid::NewGuid();
	Record.Type = BuildableId;
	Record.Owner = Player->ActiveCharacter->Summary.Id;
	Record.Style = Player->ActiveCharacter->Summary.Epoch;
	Record.Location = Location;
	Record.Yaw = Yaw;
	Record.Ship = Ship ? Ship->GetRecord().Id : FGuid();
	Record.Health = FMath::RoundToInt32(Row->Health * (1.f + GetSkillBonus(Player, TEXT("Building")))); // Wer gut baut, baut haltbarer.
	Record.FuelUntil = bBurns ? UnixNow() + InitialBurnTime : 0;
	UpdateSupport({ SpawnBuilding(Record) });
	Player->ClientNotify(FString::Printf(TEXT("Gebaut: %s"), *Row->DisplayName));
	if (Row->bNeedsHammer)
	{
		Character->GetInventory()->WearTool(EOWGToolType::Hammer, 1);
		TrainSkill(Player, TEXT("Mason"));
	}
	TrainSkill(Player, TEXT("Building"));
	AddProgress(Player, EOWGQuestType::Build, BuildableId, 1);
	CountForeignGoods(Player, Row->Cost);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
	if (Row->Function == EOWGBuildFunction::Field)
	{
		PloughBeside(Player, Character, Record);
	}
	if (BuildableId == TEXT("GrandCathedral"))
	{
		CompleteMonument(Player);
	}
}

void AOWGGameMode::RemoveBuilding(AOWGBuilding* Building)
{
	const FVector Location = Building->GetActorLocation();
	const bool bUnderground = OWGLand::GetDepth(Location) > 100.0;
	Buildings.Remove(Building);
	Building->Destroy();
	if (bUnderground)
	{
		WatchTunnel(Location + FVector(0.0, 0.0, 100.0)); // Das war vielleicht die Stuetze.
	}
}

void AOWGGameMode::Demolish(AOWGPlayerController* Player)
{
	constexpr double Range = 500.0;

	AOWGCharacter* Character = GetActingCharacter(Player);
	if (!Character)
	{
		return;
	}
	AOWGBuilding* Nearest = nullptr;
	double NearestDistance = Range;
	for (AOWGBuilding* Building : Buildings)
	{
		const FVector Offset = Building->GetActorLocation() - Character->GetActorLocation();
		const bool bInFront = FVector::DotProduct(Offset.GetSafeNormal2D(), Character->GetActorForwardVector()) > 0.3;
		if (bInFront && Offset.Size() < NearestDistance && Building->GetRecord().Owner == Player->ActiveCharacter->Summary.Id)
		{
			Nearest = Building;
			NearestDistance = Offset.Size();
		}
	}
	if (!Nearest)
	{
		Player->ClientNotify(TEXT("Hier steht nichts, das dir gehört."));
		return;
	}

	const AOWGShip* Keel = Cast<AOWGShip>(Nearest);
	if (Keel && !Keel->GetParts().IsEmpty())
	{
		Player->ClientNotify(TEXT("Bau erst alles ab, was auf dem Kiel steht."));
		return;
	}
	if (!Nearest->GetRecord().Contents.IsEmpty())
	{
		Player->ClientNotify(TEXT("Räum das Lager erst aus."));
		return;
	}
	if (FindJob(Nearest->GetRecord()))
	{
		Player->ClientNotify(TEXT("Darin wird noch gearbeitet. Hol erst alles ab."));
		return;
	}

	for (const TPair<FName, int32>& Cost : Nearest->GetRow()->Cost)
	{
		const int32 Refund = int32(Cost.Value * OWGSettings::Get(TEXT("DemolishRefund")) / 100.f * (1.f + GetSkillBonus(Player, TEXT("Building"))));
		if (Refund > 0)
		{
			Character->GetInventory()->AddItem(Cost.Key, Refund);
		}
	}
	const FGuid Id = Nearest->GetRecord().Id;
	Player->ClientNotify(FString::Printf(TEXT("%s abgerissen, ein Teil des Materials ist zurück."), *Nearest->GetRow()->DisplayName));
	const TArray<AOWGBuilding*> Neighbors = GetTouching(Nearest);
	RemoveBuilding(Nearest);
	SaveWith(Player, [&] { return Database.DeleteBuilding(Id); });
	SettleAfterRemoval(Neighbors);
}
