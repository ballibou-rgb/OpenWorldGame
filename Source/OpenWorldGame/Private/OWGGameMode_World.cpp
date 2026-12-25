#include "OWGGameMode.h"

#include "Components/CapsuleComponent.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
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
#include "OWGPlacement.h"
#include "OWGPlayerController.h"
#include "OWGResourceNode.h"
#include "OWGServerConfig.h"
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
		static const TSet<FName> Fuels = { TEXT("Charcoal"), TEXT("Coal"), TEXT("Peat"), TEXT("Resin"), TEXT("TrainOil"), TEXT("OliveOil") };
		return Row.Category == EOWGItemCategory::Wood || Fuels.Contains(Item);
	}

	/** Zum Kaempfen: echte Waffen vor Werkzeug, das zur Not auch geht */
	int32 GetWeaponValue(const FOWGItemRow& Row)
	{
		return Row.Damage + (Row.Category == EOWGItemCategory::Weapon ? 1000 : 0);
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

	/** Zufaelliger Platz auf einer Kachel, fuer denselben Random-Stand immer gleich */
	FVector GetRandomLocation(FOWGWorldRandom& Random, int32 Tile)
	{
		constexpr int32 Size = int32(OWGBiomeMap::TileSize) - 600; // etwas Abstand zum Nachbarbiom
		const int32 X = Random.Next(Size) - Size / 2;
		const int32 Y = Random.Next(Size) - Size / 2;
		return OWGBiomeMap::GetTileCenter(Tile) + FVector(double(X), double(Y), 0.0);
	}
}

// ---------------------------------------------------------------- Welt fuellen

FVector AOWGGameMode::GetStartLocation(FName Epoch) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const TArray<int32> Tiles = OWGBiomeMap::GetTilesOf(Data.Find<FOWGEpochRow>(Data.Epochs, Epoch)->StartBiome);
	const int32 Tile = Tiles[FMath::RandRange(0, Tiles.Num() - 1)];
	const double Spread = OWGBiomeMap::TileSize * 0.4;
	return OWGBiomeMap::GetTileCenter(Tile) + FVector(FMath::FRandRange(-Spread, Spread), FMath::FRandRange(-Spread, Spread), 150.0);
}

void AOWGGameMode::SpawnResourceNodes()
{
	TMap<FString, int64> DepletedNodes;
	Database.LoadDepletedNodes(DepletedNodes);
	const int64 Now = UnixNow();
	const FString& WorldCode = GetWorldState()->GetWorldCode();

	UOWGDataSubsystem::Get().ResourceNodes->ForeachRow<FOWGResourceNodeRow>(TEXT("SpawnResourceNodes"),
		[&](const FName& Type, const FOWGResourceNodeRow& Row)
	{
		for (int32 Tile = 0; Tile < OWGBiomeMap::TileCount; ++Tile)
		{
			if (!Row.Biomes.Contains(OWGBiomeMap::GetBiomeOfTile(Tile)))
			{
				continue;
			}
			for (int32 Index = 0; Index < Row.PerTile; ++Index)
			{
				// Jeder Platz haengt nur von Weltcode und ID ab. Neue Rohstoffe verschieben deshalb keine vorhandenen.
				const FString NodeId = FString::Printf(TEXT("%d.%s.%d"), Tile, *Type.ToString(), Index);
				FOWGWorldRandom Random(WorldCode + TEXT("/") + NodeId);
				const FTransform Transform(GetRandomLocation(Random, Tile));

				// Zeitstempel statt Timer im Spielstand: Rohstoffe wachsen auch nach, waehrend der Server aus ist.
				const int64* DepletedAt = DepletedNodes.Find(NodeId);
				const int64 Remaining = DepletedAt ? *DepletedAt + GetRespawnSeconds(Row) - Now : 0;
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
	if (IsBuildingNear(Node->GetActorLocation(), 500.0, [](const AOWGBuilding&) { return true; }))
	{
		ScheduleRespawn(Node, 600.f);
		return;
	}
	Node->SetDepleted(false);
	Database.DeleteDepletedNode(Node->GetNodeId());
}

AOWGBuilding* AOWGGameMode::SpawnBuilding(const FOWGBuildingRecord& Record)
{
	const FTransform Transform(FRotator(0.0, Record.Yaw, 0.0), Record.Location);
	AOWGBuilding* Building = GetWorld()->SpawnActorDeferred<AOWGBuilding>(
		AOWGBuilding::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Building->InitBuilding(Record);
	Building->FinishSpawning(Transform);
	Building->bGrounded = FOWGPlacement::IsOnTerrain(GetWorld(), *Building->GetRow(), Record.Location, Record.Yaw);
	Buildings.Add(Building);
	return Building;
}

void AOWGGameMode::SpawnBuildings()
{
	TArray<FOWGBuildingRecord> Records;
	Database.LoadBuildings(Records);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	for (const FOWGBuildingRecord& Record : Records)
	{
		// Bauteile, die ein Update aus den Daten entfernt hat, bleiben in der Datenbank, erscheinen aber nicht.
		if (Data.Find<FOWGBuildableRow>(Data.Buildables, Record.Type))
		{
			SpawnBuilding(Record);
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

AOWGAnimal* AOWGGameMode::SpawnAnimal(FName Type, const FVector& Home, int64 BornAt)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const float Size = Data.Find<FOWGAnimalRow>(Data.Animals, Type)->Size;
	const FTransform Transform(FVector(Home.X, Home.Y, FMath::Max(Home.Z, Size * 50.0 + 5.0)));
	AOWGAnimal* Animal = GetWorld()->SpawnActorDeferred<AOWGAnimal>(AOWGAnimal::StaticClass(), Transform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	Animal->InitAnimal(Type, BornAt);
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
	const float Seconds = Animal->GetRow()->RespawnMinutes * 60.f * OWGSettings::Get(TEXT("AnimalRespawnFactor"));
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
		for (const FName Biome : Row.Biomes)
		{
			const TArray<int32> Tiles = OWGBiomeMap::GetTilesOf(Biome);
			for (int32 Index = 0; Index < Row.PerBiome && !Tiles.IsEmpty(); ++Index)
			{
				FOWGWorldRandom Random(FString::Printf(TEXT("%s/%s.%s.%d"), *WorldCode, *Biome.ToString(), *Type.ToString(), Index));
				const int32 Tile = Tiles[Random.Next(Tiles.Num())];
				// Beim Serverstart gemischtes Alter: etwa jedes dritte Tier waechst noch.
				const int64 GrowSeconds = int64(Row.GrowUpMinutes * 60 * OWGSettings::Get(TEXT("AnimalGrowFactor")));
				const int64 Age = GrowSeconds > 0 ? FMath::RandRange(int64(0), GrowSeconds * 3) : 0;
				SpawnAnimal(Type, GetRandomLocation(Random, Tile), UnixNow() - Age);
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
	AOWGAnimal* Animal = SpawnAnimal(Record.Type, Record.Location, Record.BornAt);
	Animal->TamedId = Record.Id;
	Animal->OwnerCharacter = Record.Owner;
	Animal->ProductReadyAt = Record.ProductReadyAt;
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
		&& Cast<AOWGBuilding>(Hit.GetActor()) != nullptr;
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
	}
	if (IsBuildingNear(Location, OWGSettings::Get(TEXT("FireRadius")), IsFire))
	{
		Temperature += FireWarmth;
	}

	// Kleidung hilft gegen Kaelte, macht bei Waerme aber nicht zusaetzlich heiss.
	const int32 Warmth = Character->GetInventory()->SumEquipped([](const FOWGItemRow& Row) { return Row.Warmth; });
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
		if (OWGBiomeMap::Explore(It->ActiveCharacter->Explored, Character->GetActorLocation(), OWGSettings::Get(TEXT("MapRevealMeters")) * 100.0))
		{
			SyncPlayer(*It);
		}
		// Schwimmen kostet mehr Ausdauer, als nachwaechst. Wer nicht mehr kann, ertrinkt.
		const float SwimStamina = OWGSettings::Get(TEXT("StaminaSwimming")); // 7 reicht bei voller Ausdauer knapp fuer eine Kachel
		const float DrownDamage = OWGSettings::Get(TEXT("DrownDamage"));
		const bool bSwimming = !Character->SailedBoat.IsSet()
			&& OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Character->GetActorLocation()))->bOpenWater;
		if (bSwimming && !Character->GetVitals()->SpendStamina(SwimStamina))
		{
			Character->GetVitals()->ApplyDamage(DrownDamage);
		}

		const bool bInSmoke = IsUnderRoof(Character)
			&& IsBuildingNear(Character->GetActorLocation(), OWGSettings::Get(TEXT("FireRadius")), [](const AOWGBuilding& Building)
			{
				return Building.IsLit() && Building.GetRow()->Function == EOWGBuildFunction::OpenFire;
			});
		Character->GetVitals()->TickSecond(GetFeltTemperature(Character), bInSmoke);
		if (Character->GetVitals()->IsDead())
		{
			KillPlayer(*It, Character);
			continue;
		}
	}
	TickWatchdogs();
	TickLightning();
}

void AOWGGameMode::TickBuildings()
{
	for (AOWGBuilding* Building : Buildings)
	{
		Building->UpdateTimedState();
	}
	TickLoot();
	TickWars();
	TickRain();
	TickFire();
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
	const AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	const int32 Stage = Player && Player->ActiveCharacter.IsSet() ? Player->ActiveCharacter->Summary.Stage : 1;
	Character->GetInventory()->SetCarryLimit(OWGSettings::Get(TEXT("CarryBase")) + (Stage - 1) * OWGSettings::Get(TEXT("CarryPerStage"))
		+ (Mount ? Mount->CarryBonus : 0));

	if (GetWorld()->GetTimeSeconds() < Character->HeldUntil)
	{
		Character->SetMoveSpeed(0.f);
		return;
	}
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Character->GetActorLocation()));
	float Speed = (Biome->bOpenWater ? SwimSpeed : WalkSpeed) * Character->GetInventory()->GetSpeedFactor();
	if (Character->SailedBoat.IsSet())
	{
		const bool bAfloat = Biome->WaterType != EOWGWaterType::None;
		Speed = bAfloat ? Data.Find<FOWGBuildableRow>(Data.Buildables, Character->SailedBoat->Type)->Speed : StrandedSpeed;
	}
	else if (Mount && !Biome->bOpenWater)
	{
		Speed = Mount->Speed * Character->GetInventory()->GetSpeedFactor();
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
	Character->GetVitals()->ApplyDamage(Damage * (100 - Armor) / 100.f);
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
	const TArray<FOWGItemStack> Belongings = Character->GetInventory()->TakeEverything();
	const bool bHadBelongings = !Belongings.IsEmpty();

	FOWGVitals Vitals;
	Vitals.Food = OWGSettings::Get(TEXT("RespawnFood"));
	Vitals.Water = OWGSettings::Get(TEXT("RespawnWater"));
	Character->GetVitals()->SetVitals(Vitals);
	Character->TeleportTo(GetWakeUpLocation(Record), FRotator::ZeroRotator);
	UpdateMoveSpeed(Character);

	// Grab und leeres Inventar gemeinsam speichern, sonst koennte ein Absturz alles verdoppeln.
	SaveWith(Player, [&]
	{
		if (bHadBelongings)
		{
			Record.Grave = SpawnLoot(DeathLocation, Belongings, TEXT("Grave"), OWGSettings::Get(TEXT("GraveLifetimeMinutes")));
			Record.GraveLocation = DeathLocation;
		}
		return true;
	});
	SyncPlayer(Player);
	Player->ClientNotify(bHadBelongings
		? TEXT("Du bist gestorben. Deine Sachen liegen in deinem Grab, die Stelle steht auf der Karte (M).")
		: TEXT("Du bist gestorben."));
}

// ---------------------------------------------------------------- Interaktion

int32 AOWGGameMode::ScaleYield(float Count) const
{
	return FMath::Max(1, FMath::RoundToInt32(Count * GetDefault<UOWGServerConfig>()->ResourceMultiplier));
}

AActor* AOWGGameMode::FindTarget(const AOWGCharacter* Character) const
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
		if (const AOWGResourceNode* Node = Cast<AOWGResourceNode>(Actor))
		{
			return !Node->IsDepleted();
		}
		if (const AOWGBuilding* Building = Cast<AOWGBuilding>(Actor))
		{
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
			return (Function != EOWGBuildFunction::Structure && Function != EOWGBuildFunction::Station && Function != EOWGBuildFunction::Trap)
				|| CanHarm(Self, Building->GetRecord().Owner);
		}
		if (const AOWGCharacter* Other = Cast<AOWGCharacter>(Actor))
		{
			const AOWGPlayerController* OtherPlayer = Other->GetController<AOWGPlayerController>();
			return OtherPlayer && OtherPlayer->ActiveCharacter.IsSet() && CanHarm(Self, OtherPlayer->ActiveCharacter->Summary.Id);
		}
		return Cast<AOWGAnimal>(Actor) != nullptr;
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

	const FName Item = Character->GetInventory()->CountItem(SelectedItem) > 0 ? SelectedItem : FName();
	AActor* Target = FindTarget(Character);
	if (Target && !Character->GetVitals()->SpendStamina(StaminaCost))
	{
		Player->ClientNotify(TEXT("Du bist erschöpft."));
		return;
	}

	if (AOWGResourceNode* Node = Cast<AOWGResourceNode>(Target))
	{
		HarvestNode(Player, Character, Node);
	}
	else if (AOWGAnimal* Animal = Cast<AOWGAnimal>(Target))
	{
		InteractWithAnimal(Player, Character, Animal, Item);
	}
	else if (AOWGBuilding* Building = Cast<AOWGBuilding>(Target))
	{
		InteractWithBuilding(Player, Character, Building, Item);
	}
	else if (AOWGCharacter* Victim = Cast<AOWGCharacter>(Target))
	{
		Character->GetInventory()->TakeInHand(GetWeaponValue);
		const int32 Damage = Character->GetInventory()->GetAttackDamage();
		Victim->GetController<AOWGPlayerController>()->ClientNotify(
			FString::Printf(TEXT("%s greift dich an!"), *Player->ActiveCharacter->Summary.Name));
		DamagePlayer(Victim, float(Damage));
	}
	else
	{
		// Nichts vor der Figur: In einem Suesswasser-Biom trinkt sie.
		const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Character->GetActorLocation()));
		if (Biome->WaterType == EOWGWaterType::Fresh)
		{
			Character->GetVitals()->Eat(0, 25);
			Player->ClientNotify(TEXT("Du trinkst."));
		}
		else if (Biome->WaterType == EOWGWaterType::Salt)
		{
			Player->ClientNotify(TEXT("Salzwasser kannst du nicht trinken."));
		}
	}
}

void AOWGGameMode::HarvestNode(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGResourceNode* Node)
{
	const FOWGResourceNodeRow* Row = Node->GetRow();
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const int32 Damage = Row->RequiredTool == EOWGToolType::None ? 1 : Inventory->TakeInHand(
		[&](const FOWGItemRow& Tool) { return Tool.ToolType == Row->RequiredTool ? Tool.ToolPower : 0; });
	if (Damage <= 0)
	{
		Player->ClientNotify(TEXT("Dafür fehlt dir das passende Werkzeug."));
		return;
	}
	if (Damage < Node->GetHealth())
	{
		Node->ApplyDamage(Damage);
		Player->ClientNotify(FString::Printf(TEXT("%s: %d / %d"), *Row->DisplayName, Node->GetHealth(), Row->Health));
		return;
	}

	const int32 Count = ScaleYield(float(Row->DropCount));
	if (!Inventory->AddItem(Row->DropItem, Count))
	{
		Player->ClientNotify(TEXT("Dein Inventar ist voll."));
		return;
	}
	Node->SetDepleted(true);
	ScheduleRespawn(Node, float(GetRespawnSeconds(*Row)));
	Player->ClientNotify(FString::Printf(TEXT("+%d %s"), Count, *FindItem(Row->DropItem)->DisplayName));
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
	const EOWGBuildFunction Function = Building->GetRow()->Function;
	const bool bStorage = Function == EOWGBuildFunction::Storage || Function == EOWGBuildFunction::CoolStorage;
	const bool bSiege = Function == EOWGBuildFunction::Siege || Function == EOWGBuildFunction::Ballista;
	const bool bBed = Function == EOWGBuildFunction::Bed;
	if (bStorage || bSiege || bBed || Function == EOWGBuildFunction::Boat || Function == EOWGBuildFunction::Door)
	{
		if (!CanAccess(Self, Building))
		{
			Player->ClientNotify(Function == EOWGBuildFunction::Door ? TEXT("Verschlossen.") : TEXT("Das gehört jemand anderem."));
		}
		else if (Function == EOWGBuildFunction::Door)
		{
			ToggleDoor(Player, Building);
		}
		else if (bBed)
		{
			SetBed(Player, Building);
		}
		else if (bSiege)
		{
			FireSiege(Player, Character, Building);
		}
		else if (bStorage)
		{
			Player->OpenStorage = Building;
			ShowStorage(Player, Character, Building);
		}
		else
		{
			MountBoat(Player, Character, Building);
		}
		return;
	}

	// Feuer und Lampen nachfuellen
	const int64 SecondsPerFuel = int64(OWGSettings::Get(TEXT("FuelMinutes")) * 60.f);
	const int64 MaxBurnTime = int64(OWGSettings::Get(TEXT("FireMaxMinutes")) * 60.f);
	const FOWGItemRow* ItemRow = FindItem(Item);
	if (!ItemRow || !IsFuel(Item, *ItemRow))
	{
		Player->ClientNotify(TEXT("Wähle Holz, Kohle oder Öl zum Nachlegen."));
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
		const bool bFertilizer = Item == TEXT("Manure") || Item == TEXT("Compost") || Item == TEXT("Ash");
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
		const int32 Count = ScaleYield(BaseYield * (Record.bFertilized ? FertilizerBonus : 1.f));
		if (!Inventory->AddItem(Crop, Count))
		{
			Player->ClientNotify(TEXT("Dein Inventar ist voll."));
			return;
		}
		Record.Crop = FName();
		Record.RipeAt = 0;
		Record.bFertilized = false;
		Record.bWatered = false;
		Player->ClientNotify(FString::Printf(TEXT("Geerntet: +%d %s"), Count, *FindItem(Crop)->DisplayName));
		AddProgress(Player, EOWGQuestType::Harvest, Crop, Count);
	}

	Field->SetRecord(Record);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
}

void AOWGGameMode::InteractWithAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item)
{
	const int64 ProductInterval = int64(OWGSettings::Get(TEXT("AnimalProductMinutes")) * 60.f);
	const float TameChance = OWGSettings::Get(TEXT("TameChance")) / 100.f;

	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	const FOWGAnimalRow* Row = Animal->GetRow();
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const int64 Now = UnixNow();

	auto SaveAnimal = [&]
	{
		FOWGTamedAnimalRecord Record;
		Record.Id = Animal->TamedId;
		Record.Type = Animal->GetType();
		Record.Owner = Animal->OwnerCharacter;
		Record.Location = Animal->Home;
		Record.ProductReadyAt = Animal->ProductReadyAt;
		Record.BornAt = Animal->GetBornAt();
		return Database.SaveAnimal(Record);
	};

	if (Animal->IsTamed() && !CanHarm(Self, Animal->OwnerCharacter))
	{
		if (Animal->IsYoung())
		{
			Player->ClientNotify(FString::Printf(TEXT("%s ist noch zu jung."), *Animal->GetDisplayName()));
			return;
		}
		const bool bNothingToCollect = Row->Renewables.IsEmpty() || Now < Animal->ProductReadyAt;
		if (Row->Category == EOWGAnimalCategory::Transport && Self == Animal->OwnerCharacter && bNothingToCollect)
		{
			MountAnimal(Player, Character, Animal);
			return;
		}
		if (!AreFriends(Self, Animal->OwnerCharacter) || Row->Renewables.IsEmpty())
		{
			Player->ClientNotify(FString::Printf(TEXT("%s (zahm)"), *Row->DisplayName));
			return;
		}
		if (Now < Animal->ProductReadyAt)
		{
			Player->ClientNotify(FString::Printf(TEXT("%s liefert in %d Minuten wieder etwas."),
				*Row->DisplayName, int32((Animal->ProductReadyAt - Now) / 60 + 1)));
			return;
		}
		for (const FName Product : Row->Renewables)
		{
			Inventory->AddItem(Product, ScaleYield(OWGSettings::Get(TEXT("AnimalProductCount"))));
		}
		Animal->ProductReadyAt = Now + ProductInterval;
		Player->ClientNotify(FString::Printf(TEXT("%s versorgt und Erträge eingesammelt."), *Row->DisplayName));
		SaveWith(Player, SaveAnimal);
		return;
	}

	const FOWGItemRow* ItemRow = FindItem(Item);
	if (!Animal->IsTamed() && Row->bTameable && ItemRow && ItemRow->Food > 0)
	{
		Inventory->RemoveItems({ { Item, 1 } });
		if (FMath::FRand() > TameChance)
		{
			Player->ClientNotify(FString::Printf(TEXT("%s frisst, bleibt aber scheu."), *Row->DisplayName));
			return;
		}
		ScheduleAnimalRespawn(Animal);
		Animal->TamedId = FGuid::NewGuid();
		Animal->OwnerCharacter = Self;
		Animal->Home = Animal->GetActorLocation();
		Animal->ProductReadyAt = Now + ProductInterval;
		Player->ClientNotify(FString::Printf(TEXT("%s ist jetzt zahm."), *Row->DisplayName));
		AddProgress(Player, EOWGQuestType::Tame, Animal->GetType(), 1);
		SaveWith(Player, SaveAnimal);
		return;
	}

	Inventory->TakeInHand(GetWeaponValue);
	const int32 Damage = Inventory->GetAttackDamage();
	if (!Animal->ApplyHit(Damage))
	{
		Player->ClientNotify(FString::Printf(TEXT("%s: %d / %d"), *Animal->GetDisplayName(), Animal->GetHealth(), Animal->GetMaxHealth()));
		return;
	}

	KillAnimal(Player, Animal);
}

void AOWGGameMode::KillAnimal(AOWGPlayerController* Hunter, AOWGAnimal* Animal)
{
	const FOWGAnimalRow* Row = Animal->GetRow();
	// Grosse Tiere geben mehr als kleine, Jungtiere weniger und anderes als ausgewachsene.
	const int32 Count = ScaleYield(FMath::Max(1.f, Animal->GetCurrentSize() * OWGSettings::Get(TEXT("AnimalLootPerMeter"))));
	const TArray<FName>& Products = Animal->IsYoung() ? Row->YoungProducts : Row->Products;
	const FGuid TamedId = Animal->TamedId;

	if (Hunter)
	{
		for (const FName Product : Products)
		{
			// Was nicht mehr ins Inventar passt, bleibt liegen und verdirbt.
			Hunter->GetPawn<AOWGCharacter>()->GetInventory()->AddItem(Product, Count);
		}
		Hunter->ClientNotify(FString::Printf(TEXT("%s erlegt."), *Animal->GetDisplayName()));
		AddProgress(Hunter, EOWGQuestType::Hunt, Animal->GetType(), 1);
		if (Row->Category == EOWGAnimalCategory::Boss)
		{
			AddProgress(Hunter, EOWGQuestType::Hunt, TEXT("Boss"), 1);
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
	FOWGTamedAnimalRecord Record;
	Record.Id = Animal->TamedId;
	Record.Type = Animal->GetType();
	Record.Owner = Animal->OwnerCharacter;
	Record.Location = Animal->Home;
	Record.ProductReadyAt = Animal->ProductReadyAt;
	Record.BornAt = Animal->GetBornAt();
	Animal->Destroy();
	Character->SetMount(Record.Type);
	Character->RiddenAnimal = MoveTemp(Record);
	UpdateMoveSpeed(Character);
	Player->ClientNotify(TEXT("Aufgesessen. Mit C steigst du ab."));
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
	// Beim Herunterfahren nur noch speichern, neue Objekte darf die Welt dann nicht mehr bekommen.
	const bool bCanSpawn = !GetWorld()->bIsTearingDown;
	const FVector Feet = Character->GetActorLocation() - FVector(0.0, 0.0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

	if (Character->RiddenAnimal.IsSet())
	{
		FOWGTamedAnimalRecord Record = Character->RiddenAnimal.GetValue();
		Character->RiddenAnimal.Reset();
		Record.Location = Feet + Character->GetActorRightVector() * 200.0;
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
		Record.Location = Feet + Character->GetActorRightVector() * (Row->SizeY * 50.0 + 80.0);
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
		|| !CanAccess(Player->ActiveCharacter->Summary.Id, Storage))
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
			UpdateMoveSpeed(Character);
			Player->ClientNotify(FString::Printf(TEXT("%s angelegt."), *Row->DisplayName));
		}
		return;
	}
	if (Row->Food <= 0 && Row->Water <= 0)
	{
		Player->ClientNotify(FString::Printf(TEXT("%s kannst du nicht essen, trinken oder anlegen."), *Row->DisplayName));
		return;
	}
	if (Character->GetInventory()->RemoveItems({ { Item, 1 } }))
	{
		Character->GetVitals()->Eat(Row->Food, Row->Water);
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
	constexpr double StationRange = 600.0;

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

	if (!Recipe->Station.IsNone())
	{
		const FOWGBuildableRow* Station = Data.Find<FOWGBuildableRow>(Data.Buildables, Recipe->Station);
		const bool bNeedsFire = Station->Function == EOWGBuildFunction::OpenFire;
		const bool bFound = IsBuildingNear(Character->GetActorLocation(), StationRange, [&](const AOWGBuilding& Building)
		{
			// Am Kamin laesst sich genauso kochen wie am Lagerfeuer.
			return bNeedsFire ? IsFire(Building) : Building.GetRecord().Type == Recipe->Station;
		});
		if (!bFound)
		{
			Player->ClientNotify(FString::Printf(TEXT("Dafür brauchst du in der Nähe: %s%s"),
				*Station->DisplayName, bNeedsFire ? TEXT(" (brennend)") : TEXT("")));
			return;
		}
	}

	if (!Character->GetInventory()->Exchange(Recipe->Ingredients, Recipe->Output, Recipe->Count))
	{
		Player->ClientNotify(TEXT("Dir fehlen Zutaten oder Platz im Inventar."));
		return;
	}
	Player->ClientNotify(FString::Printf(TEXT("Hergestellt: %d x %s"), Recipe->Count, *FindItem(Recipe->Output)->DisplayName));
	AddProgress(Player, EOWGQuestType::Craft, Recipe->Output, Recipe->Count);
	CountForeignGoods(Player, Recipe->Ingredients);
	SavePlayer(Player);
}

void AOWGGameMode::Build(AOWGPlayerController* Player, FName BuildableId, const FVector& Location, uint8 Rotation)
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
	const float Yaw = Rotation % FOWGPlacement::RotationSteps * (360.f / FOWGPlacement::RotationSteps);
	const FString Problem = Location.ContainsNaN() ? FString(TEXT("Ungültiger Platz.")) : FOWGPlacement::Check(*Character, *Row, Location, Yaw);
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
	Record.Location = Location;
	Record.Yaw = Yaw;
	Record.Health = Row->Health;
	Record.FuelUntil = bBurns ? UnixNow() + InitialBurnTime : 0;
	UpdateSupport({ SpawnBuilding(Record) });
	Player->ClientNotify(FString::Printf(TEXT("Gebaut: %s"), *Row->DisplayName));
	AddProgress(Player, EOWGQuestType::Build, BuildableId, 1);
	CountForeignGoods(Player, Row->Cost);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
}

void AOWGGameMode::RemoveBuilding(AOWGBuilding* Building)
{
	Buildings.Remove(Building);
	Building->Destroy();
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

	if (!Nearest->GetRecord().Contents.IsEmpty())
	{
		Player->ClientNotify(TEXT("Räum das Lager erst aus."));
		return;
	}

	for (const TPair<FName, int32>& Cost : Nearest->GetRow()->Cost)
	{
		const int32 Refund = int32(Cost.Value * OWGSettings::Get(TEXT("DemolishRefund")) / 100.f);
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
