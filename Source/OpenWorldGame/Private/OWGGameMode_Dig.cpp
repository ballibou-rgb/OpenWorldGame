#include "OWGGameMode.h"

#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGLand.h"
#include "OWGLog.h"
#include "OWGPlacement.h"
#include "OWGPlayerController.h"
#include "OWGResourceNode.h"
#include "OWGTerrainChunk.h"
#include "OWGTestArena.h"
#include "OWGVitalsComponent.h"
#include "OWGWeather.h"

namespace
{
	/** Erzadern: folgen allein aus Weltcode und Ort, liegen also fuer alle an derselben Stelle. None = nur Gestein */
	FName GetOreAt(uint32 Seed, const FVector& Location)
	{
		constexpr double VeinSize = 350.0;
		constexpr double RegionSize = 2500.0;
		if (OWGWeather::Noise(Seed + 100, Location.X / VeinSize, Location.Y / VeinSize, Location.Z / VeinSize)
			< 1.0 - OWGSettings::Get(TEXT("OreRichness")) / 100.0)
		{
			return FName();
		}
		// Welches Erz: Jede Sorte hat ihr eigenes Feld, mal Haeufigkeit. Das staerkste gewinnt.
		FName Best;
		double BestValue = 0.0;
		uint32 Offset = 200;
		UOWGDataSubsystem::Get().Items->ForeachRow<FOWGItemRow>(TEXT("GetOreAt"), [&](const FName& Name, const FOWGItemRow& Row)
		{
			if (Row.VeinShare > 0.f)
			{
				++Offset;
				const double Value = Row.VeinShare
					* OWGWeather::Noise(Seed + Offset, Location.X / RegionSize, Location.Y / RegionSize, Location.Z / RegionSize);
				if (OWGLand::GetDepth(Location) >= Row.VeinDepth * 100.0 && Value > BestValue)
				{
					Best = Name;
					BestValue = Value;
				}
			}
		});
		return Best;
	}

	AOWGTestArena* FindGround(UWorld* World)
	{
		TActorIterator<AOWGTestArena> It(World);
		return It ? *It : nullptr;
	}
}

void AOWGGameMode::LoadTerrain()
{
	TArray<FOWGDig> Digs;
	Database.LoadDigs(Digs);
	for (const FOWGDig& Dig : Digs)
	{
		ApplyDig(Dig);
	}
	AOWGTestArena* Ground = FindGround(GetWorld());
	// Erst alle Grabungen sammeln, dann jedes Netz nur einmal bauen
	for (const TPair<int32, TObjectPtr<AOWGTerrainChunk>>& Pair : Chunks)
	{
		Pair.Value->Rebuild();
		// Beim Serverstart laeuft BeginPlay erst spaeter, die Gebaeude brauchen den Boden aber gleich.
		if (Ground && OWGTerrain::HasSurface(Pair.Value->GetChunk()))
		{
			Ground->SetHole(Pair.Value->GetChunk(), true);
		}
	}
	if (Ground)
	{
		Ground->RebuildGround();
	}
	UE_LOG(LogOWG, Display, TEXT("Gelaende: %d Grabungen in %d Wuerfeln"), Digs.Num(), Chunks.Num());
}

TArray<AOWGTerrainChunk*> AOWGGameMode::ApplyDig(const FOWGDig& Dig)
{
	TArray<AOWGTerrainChunk*> Touched;
	auto FindOrSpawn = [this](const FIntVector& Position)
	{
		const int32 Id = OWGTerrain::GetId(Position);
		AOWGTerrainChunk* Chunk = Chunks.FindRef(Id);
		if (!Chunk)
		{
			Chunk = GetWorld()->SpawnActorDeferred<AOWGTerrainChunk>(AOWGTerrainChunk::StaticClass(),
				FTransform(OWGTerrain::GetOrigin(Position)), nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			Chunk->FinishSpawning(FTransform(OWGTerrain::GetOrigin(Position)));
			Chunks.Add(Id, Chunk);
		}
		return Chunk;
	};
	for (const FIntVector& Position : OWGTerrain::GetTouched(Dig))
	{
		AOWGTerrainChunk* Chunk = FindOrSpawn(Position);
		Chunk->AddDig(Dig);
		Touched.AddUnique(Chunk);
		// Der Boden bekommt hier eine Luecke. Am Hang laeuft die Oberflaeche durch mehrere Wuerfel, dann braucht es sie alle.
		if (OWGTerrain::HasSurface(Position))
		{
			const FIntPoint Range = OWGTerrain::GetSurfaceRange(Position.X, Position.Y);
			for (int32 Z = Range.X; Z <= Range.Y; ++Z)
			{
				Touched.AddUnique(FindOrSpawn(FIntVector(Position.X, Position.Y, Z)));
			}
		}
	}
	return Touched;
}

bool AOWGGameMode::IsGroundIntact(const FVector& Location) const
{
	constexpr double Margin = 60.0;
	const double Height = OWGLand::GetHeight(Location.X, Location.Y);
	return IsSolidAt(FVector(Location.X, Location.Y, Height - Margin)) && !IsSolidAt(FVector(Location.X, Location.Y, Height + Margin));
}

void AOWGGameMode::Dig(AOWGCharacter* Character, const FVector& Point, bool bFill)
{
	constexpr double Pause = 0.7;
	constexpr double MapEdge = 500.0;
	constexpr double MaxHeight = 800.0;
	constexpr double MinVolume = 0.05;
	constexpr double WadingDepth = 150.0; // Kanaele muessen bis ins flache Wasser reichen.

	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const FOWGItemRow* Tool = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !Player->ActiveCharacter.IsSet() || Point.ContainsNaN() || Now < Character->NextAttackTime || Now < Character->StaggerUntil
		|| Character->RiddenAnimal.IsSet() || Character->SailedBoat.IsSet() || !Tool
		|| (Tool->ToolType != EOWGToolType::Shovel && (bFill || Tool->ToolType != EOWGToolType::Pickaxe)))
	{
		return;
	}
	Character->NextAttackTime = Now + Pause;

	// Der Client nennt nur einen Punkt. Der Server schaut selbst von der Figur aus nach, was dort als Erstes kommt.
	const FVector Eyes = Character->GetActorLocation() + FVector(0.0, 0.0, 60.0);
	const FVector Toward = (Point - Eyes).GetSafeNormal();
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Character);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, Eyes, Eyes + Toward * OWGSettings::Get(TEXT("DigReach")),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params) || !AOWGTerrainChunk::IsTerrain(Hit.GetActor()))
	{
		Player->ClientNotify(TEXT("Da kommst du nicht hin."));
		return;
	}

	const double Radius = OWGSettings::Get(TEXT("DigRadius")) * FMath::Clamp(Tool->ToolPower / 10.0, 0.6, 1.5);
	const FVector Center = Hit.ImpactPoint + Toward * (bFill ? 0.0 : Radius * 0.3);
	FOWGDig Dig;
	Dig.X = int16(FMath::RoundToInt32(Center.X / FOWGDig::Step));
	Dig.Y = int16(FMath::RoundToInt32(Center.Y / FOWGDig::Step));
	Dig.Z = int16(FMath::RoundToInt32(Center.Z / FOWGDig::Step));
	Dig.Radius = uint8(FMath::Clamp(FMath::RoundToInt32(Radius / FOWGDig::Step), 3, 200));
	Dig.bFill = bFill;

	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Center));
	const double Depth = OWGLand::GetDepth(Center);
	const bool bRock = Depth > OWGSettings::Get(TEXT("EarthDepthMeters")) * 100.0;
	FString Problem;
	if (FMath::Abs(Center.X) > OWGBiomeMap::GetHalfSize() - MapEdge
		|| FMath::Abs(Center.Y) > OWGBiomeMap::GetHalfSize() - MapEdge)
	{
		Problem = TEXT("Hier läuft die Welt zusammen. Grab ein paar Schritte weiter.");
	}
	else if (OWGLand::GetWaterDepth(Center.X, Center.Y) > WadingDepth)
	{
		Problem = TEXT("So tief im Wasser kannst du nicht graben.");
	}
	else if (Depth + Radius > OWGSettings::Get(TEXT("DigDepthMeters")) * 100.0)
	{
		Problem = TEXT("Tiefer geht es nicht, hier ist fester Fels.");
	}
	else if (bFill && Radius - Depth > MaxHeight)
	{
		Problem = TEXT("Höher kannst du nicht aufschütten.");
	}
	else if (!bFill && bRock && Tool->ToolType != EOWGToolType::Pickaxe)
	{
		Problem = TEXT("Das ist Gestein. Dafür brauchst du eine Spitzhacke.");
	}
	else if (bFill && GetWorld()->OverlapAnyTestByObjectType(Dig.GetCenter(), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(float(Dig.GetRadius()))))
	{
		Problem = TEXT("Da steht jemand.");
	}
	else
	{
		Problem = FindDigObstacle(Player->ActiveCharacter->Summary.Id, Dig);
	}
	if (!Problem.IsEmpty())
	{
		Player->ClientNotify(Problem);
		return;
	}

	// Wie viel bewegt sich wirklich?
	double Volume = 0.0;
	for (const FIntVector& Position : OWGTerrain::GetTouched(Dig))
	{
		const AOWGTerrainChunk* Chunk = Chunks.FindRef(OWGTerrain::GetId(Position));
		if (Chunk && Chunk->IsFull())
		{
			Player->ClientNotify(TEXT("Hier ist schon alles umgegraben."));
			return;
		}
		Volume += Chunk ? Chunk->GetField().Measure(Dig) : OWGTerrain::FField(Position).Measure(Dig);
	}
	if (FMath::Abs(Volume) < MinVolume)
	{
		return;
	}
	const FName Skill = bRock ? TEXT("Mining") : TEXT("Digging");
	if (!Character->GetVitals()->SpendStamina(OWGSettings::Get(TEXT("StaminaPerAction")) * (1.f - GetSkillBonus(Player, TEXT("Digging")))))
	{
		Player->ClientNotify(TEXT("Du bist erschöpft."));
		return;
	}

	const double Amount = FMath::Abs(Volume) * OWGSettings::Get(TEXT("ItemsPerCubicMeter"));
	if (bFill)
	{
		const int32 Cost = FMath::CeilToInt32(Amount);
		if (!Inventory->RemoveItems({ { TEXT("Earth"), Cost } }))
		{
			Player->ClientNotify(FString::Printf(TEXT("Dafür brauchst du %d Erde."), Cost));
			return;
		}
	}
	else
	{
		const FName Ore = bRock ? GetOreAt(GetWorldState()->GetWeatherSeed(), Center) : FName();
		const FName Item = !bRock ? FName(TEXT("Earth")) : Ore.IsNone() ? Biome->Rock : Ore;
		const int32 Count = FMath::FloorToInt32(Amount);
		const UOWGDataSubsystem& Table = UOWGDataSubsystem::Get();
		const FOWGItemRow* Found = Table.Find<FOWGItemRow>(Table.Items, Item);
		if (bRock && Found && Tool->Tier < Found->Tier)
		{
			WearDown(Player, Character, EOWGEquipSlot::MainHand, FMath::RoundToInt32(OWGSettings::Get(TEXT("WeakToolWear"))));
			Player->ClientNotify(FString::Printf(TEXT("Werkzeug zu schwach. %s braucht Stufe %d, deins hat %d."), *Found->DisplayName, Found->Tier, Tool->Tier));
			return;
		}
		if (!bRock && FMath::FRand() * 100.f < OWGSettings::Get(TEXT("WormChance")))
		{
			Inventory->AddItem(TEXT("Earthworm"), 1);
		}
		if (Count > 0)
		{
			if (!Inventory->AddItem(Item, Count))
			{
				Player->ClientNotify(TEXT("Dein Inventar ist voll."));
				return;
			}
			const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
			Player->ClientNotify(FString::Printf(TEXT("+%d %s"), Count, *Data.Find<FOWGItemRow>(Data.Items, Item)->DisplayName));
			if (bRock)
			{
				AddProgress(Player, EOWGQuestType::Gather, Item, Count);
			}
		}
	}
	TrainSkill(Player, Skill);
	WearDown(Player, Character, EOWGEquipSlot::MainHand);

	for (AOWGTerrainChunk* Chunk : ApplyDig(Dig))
	{
		Chunk->Rebuild();
	}
	if (AOWGTestArena* Ground = FindGround(GetWorld()))
	{
		Ground->RebuildGround();
	}
	SaveWith(Player, [&] { return Database.AddDig(Dig); });
	SettleAfterDig(Dig);
	if (!bFill)
	{
		WatchTunnel(Dig.GetCenter());
	}
}

// ---------------------------------------------------------------- Tunnel

bool AOWGGameMode::IsSolidAt(const FVector& Location) const
{
	const AOWGTerrainChunk* Chunk = Chunks.FindRef(OWGTerrain::GetId(OWGTerrain::GetChunkAt(Location)));
	return Chunk ? Chunk->GetField().IsSolid(Location) : OWGLand::GetDepth(Location) > 0.0;
}

bool AOWGGameMode::IsTunnelSafe(const FVector& Location) const
{
	constexpr double MinPostHeight = 1.5;
	const double MaxDistance = OWGSettings::Get(TEXT("TunnelMeters")) * 100.0;
	TArray<FVector> Supports;
	for (const AOWGBuilding* Building : Buildings)
	{
		const FOWGBuildableRow* Row = Building->GetRow();
		if (Row->SizeZ >= MinPostHeight && AOWGBuilding::NeedsSupport(*Row) && Building->GetPart().bCarries
			&& FVector::Dist(Building->GetActorLocation(), Location) < MaxDistance + 300.0)
		{
			Supports.Add(Building->GetActorLocation() + FVector(0.0, 0.0, Row->SizeZ * 50.0));
		}
	}
	return OWGTerrain::IsRoofSafe(Location, MaxDistance, Supports, [this](const FVector& Point) { return IsSolidAt(Point); });
}

void AOWGGameMode::WatchTunnel(const FVector& Location)
{
	constexpr double SameSpot = 150.0;
	constexpr double HearRange = 1500.0;
	if (IsSolidAt(Location) || IsTunnelSafe(Location)
		|| WeakTunnels.ContainsByPredicate([&](const FWeakTunnel& Weak) { return FVector::Dist(Weak.Location, Location) < SameSpot; }))
	{
		return;
	}
	FWeakTunnel& Weak = WeakTunnels.AddDefaulted_GetRef();
	Weak.Location = Location;
	Weak.CollapseTime = GetWorld()->GetTimeSeconds() + OWGSettings::Get(TEXT("TunnelWarnSeconds"));
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		const APawn* Pawn = It->GetPawn();
		if (Pawn && FVector::Dist(Pawn->GetActorLocation(), Location) < HearRange)
		{
			It->ClientNotify(TEXT("Die Decke bröckelt! Stütze den Tunnel mit Pfosten ab, sonst stürzt er ein."));
		}
	}
}

void AOWGGameMode::TickTunnels()
{
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = WeakTunnels.Num() - 1; Index >= 0; --Index)
	{
		const FWeakTunnel Weak = WeakTunnels[Index];
		if (Now < Weak.CollapseTime)
		{
			continue;
		}
		WeakTunnels.RemoveAt(Index);
		if (!IsSolidAt(Weak.Location) && !IsTunnelSafe(Weak.Location))
		{
			CollapseTunnel(Weak.Location);
		}
	}
}

void AOWGGameMode::CollapseTunnel(const FVector& Location)
{
	FOWGDig Rubble;
	Rubble.X = int16(FMath::RoundToInt32(Location.X / FOWGDig::Step));
	Rubble.Y = int16(FMath::RoundToInt32(Location.Y / FOWGDig::Step));
	Rubble.Z = int16(FMath::RoundToInt32(Location.Z / FOWGDig::Step));
	Rubble.Radius = uint8(FMath::Clamp(FMath::RoundToInt32(OWGSettings::Get(TEXT("DigRadius")) * 1.6 / FOWGDig::Step), 3, 200));
	Rubble.bFill = true;
	for (const FIntVector& Position : OWGTerrain::GetTouched(Rubble))
	{
		const AOWGTerrainChunk* Chunk = Chunks.FindRef(OWGTerrain::GetId(Position));
		if (Chunk && Chunk->IsFull())
		{
			return;
		}
	}

	// Wer darunter steht, wird verletzt und kommt oben wieder heraus. Im Fels stecken zu bleiben waere kein Spiel mehr.
	TArray<AOWGCharacter*> Buried;
	for (TActorIterator<APawn> It(GetWorld()); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Rubble.GetCenter()) < Rubble.GetRadius() + 60.0)
		{
			It->TeleportTo(FVector(Location.X, Location.Y, OWGLand::GetStandHeight(Location.X, Location.Y) + 150.0), It->GetActorRotation());
			if (AOWGCharacter* Character = Cast<AOWGCharacter>(*It))
			{
				Buried.Add(Character);
			}
		}
	}
	for (AOWGTerrainChunk* Chunk : ApplyDig(Rubble))
	{
		Chunk->Rebuild();
	}
	if (AOWGTestArena* Ground = FindGround(GetWorld()))
	{
		Ground->RebuildGround();
	}
	Database.AddDig(Rubble);
	for (AOWGCharacter* Character : Buried)
	{
		if (AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>())
		{
			Player->ClientNotify(TEXT("Der Tunnel ist eingestürzt! Du hast dich mit letzter Kraft befreit."));
			DamagePlayer(Character, OWGSettings::Get(TEXT("TunnelDamage")));
		}
	}
}

FString AOWGGameMode::FindDigObstacle(const FGuid& Self, const FOWGDig& Dig) const
{
	const double Reach = Dig.GetRadius() + 80.0;
	for (TActorIterator<AOWGResourceNode> It(GetWorld()); It; ++It)
	{
		if (!It->IsDepleted() && FVector::Dist(It->GetActorLocation(), Dig.GetCenter()) < Reach)
		{
			return FString::Printf(TEXT("Hier steht noch: %s"), *It->GetRow()->DisplayName);
		}
	}
	for (const AOWGBuilding* Building : Buildings)
	{
		const FOWGBuildableRow* Row = Building->GetRow();
		if (!Building->GetShip() && FVector::Dist(Building->GetActorLocation(), Dig.GetCenter()) > Reach + FMath::Max(Row->SizeX, Row->SizeY) * 50.0)
		{
			continue;
		}
		const FGuid& Builder = Building->GetRecord().Owner;
		if (Builder.IsValid() && !AreFriends(Self, Builder) && !CanHarm(Self, Builder))
		{
			return TEXT("So nah an fremden Gebäuden darfst du nicht graben.");
		}
		if (!AOWGBuilding::NeedsSupport(*Row))
		{
			return FString::Printf(TEXT("Hier steht noch: %s"), *Row->DisplayName);
		}
	}
	return FString();
}

void AOWGGameMode::SettleAfterDig(const FOWGDig& Dig)
{
	// Wer den Boden unter einem Haus wegnimmt, nimmt ihm den Halt.
	constexpr double LargestPart = 1500.0;
	TArray<AOWGBuilding*> Changed;
	for (AOWGBuilding* Building : Buildings)
	{
		if (FVector::Dist(Building->GetActorLocation(), Dig.GetCenter()) < Dig.GetRadius() + LargestPart)
		{
			const FOWGBuildingRecord& Record = Building->GetRecord();
			const bool bGrounded = FOWGPlacement::IsOnTerrain(GetWorld(), *Building->GetRow(), Record.Location, Record.Yaw);
			if (bGrounded != Building->bGrounded)
			{
				Building->bGrounded = bGrounded;
				if (AOWGBuilding::NeedsSupport(*Building->GetRow()))
				{
					Changed.Add(Building);
				}
			}
		}
	}
	if (!Changed.IsEmpty())
	{
		SettleAfterRemoval(Changed);
	}
}
