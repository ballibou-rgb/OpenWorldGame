#include "OWGGameMode.h"

#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/DateTime.h"
#include "OWGAnimal.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"

namespace
{
	bool IsLoot(const FOWGBuildingRecord& Record)
	{
		return Record.Type == TEXT("LootSack") || Record.Type == TEXT("Grave");
	}

	bool IsCreatureAlive(const AActor* Actor)
	{
		return IsValid(Actor) && !Actor->IsActorBeingDestroyed();
	}
}

// ---------------------------------------------------------------- Bauteile

void AOWGGameMode::UpdateBuilding(AOWGBuilding* Building, const FOWGBuildingRecord& Record)
{
	Building->SetRecord(Record);
	Database.SaveBuilding(Record);
}

bool AOWGGameMode::CanAccess(const FGuid& CharacterId, const AOWGBuilding* Building) const
{
	const FGuid& BuilderId = Building->GetRecord().Owner;
	return !BuilderId.IsValid() || AreFriends(CharacterId, BuilderId);
}

void AOWGGameMode::ToggleDoor(AOWGPlayerController* Player, AOWGBuilding* Door)
{
	FOWGBuildingRecord Record = Door->GetRecord();
	Record.bOpen = !Record.bOpen;
	UpdateBuilding(Door, Record);
	Player->ClientNotify(Record.bOpen ? TEXT("Geöffnet.") : TEXT("Geschlossen. Nur du, deine Gruppe und Verbündete können öffnen."));
}

void AOWGGameMode::AttackBuilding(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Building)
{
	// Gegen Mauern richtet eine Handwaffe fast nichts aus, dafuer gibt es Belagerungsgeraet.
	const int32 Weapon = Character->GetInventory()->GetAttackDamage();
	HurtBuilding(Player, Building, FMath::Max(1, FMath::RoundToInt32(Weapon * Building->GetRow()->Toughness)));
}

void AOWGGameMode::HurtBuilding(AOWGPlayerController* Attacker, AOWGBuilding* Building, int32 Damage)
{
	const FOWGBuildableRow* Row = Building->GetRow();
	FOWGBuildingRecord Record = Building->GetRecord();
	const bool bFirstHit = Record.Health == Row->Health;
	Record.Health -= Damage;

	const FGuid Defender = GetPartyOf(Record.Owner);
	const FString AttackerName = GetPartyName(GetPartyOf(Attacker->ActiveCharacter->Summary.Id));
	if (Record.Health > 0)
	{
		UpdateBuilding(Building, Record);
		Attacker->ClientNotify(FString::Printf(TEXT("%s: %d / %d"), *Row->DisplayName, Record.Health, Row->Health));
		if (bFirstHit)
		{
			NotifyParty(Defender, FString::Printf(TEXT("%s greift an: %s"), *AttackerName, *Row->DisplayName), /*bRemember*/ true);
		}
		return;
	}

	Attacker->ClientNotify(FString::Printf(TEXT("%s zerstört."), *Row->DisplayName));
	NotifyParty(Defender, FString::Printf(TEXT("%s hat zerstört: %s%s"), *AttackerName, *Row->DisplayName,
		Record.Contents.IsEmpty() ? TEXT("") : TEXT(" (Inhalt geplündert)")), /*bRemember*/ true);
	RemoveBuilding(Building); // zuerst, damit die Beute auf den Boden faellt und nicht auf die Truhe
	// Beute und Abriss gemeinsam speichern, sonst koennte ein Absturz den Inhalt verdoppeln.
	Database.Transaction([&]
	{
		SpawnLoot(Record.Location + FVector(0.0, 0.0, 50.0), Record.Contents, TEXT("LootSack"), OWGSettings::Get(TEXT("LootLifetimeMinutes")));
		return Database.DeleteBuilding(Record.Id);
	});
}

// ---------------------------------------------------------------- Beute

FGuid AOWGGameMode::SpawnLoot(const FVector& Location, const TArray<FOWGItemStack>& Contents, FName Type, float Minutes)
{
	if (Contents.IsEmpty())
	{
		return FGuid();
	}

	// Auf den Boden legen, auch wenn das Opfer gesprungen ist oder im Obergeschoss stand
	FVector Ground = Location;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Location, Location - FVector(0.0, 0.0, 5000.0), FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Ground = Hit.ImpactPoint;
	}

	FOWGBuildingRecord Record;
	Record.Id = FGuid::NewGuid();
	Record.Type = Type;
	Record.Location = Ground;
	Record.Health = 1;
	Record.FuelUntil = FDateTime::UtcNow().ToUnixTimestamp() + int64(Minutes * 60.f); // leuchtet, solange sie liegt
	Record.Contents = Contents;
	SpawnBuilding(Record);
	Database.SaveBuilding(Record);
	return Record.Id;
}

void AOWGGameMode::ForgetGrave(const FGuid& GraveId)
{
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet() && It->ActiveCharacter->Grave == GraveId)
		{
			It->ActiveCharacter->Grave = FGuid();
			SyncPlayer(*It);
		}
	}
}

void AOWGGameMode::TickLoot()
{
	for (int32 Index = Buildings.Num() - 1; Index >= 0; --Index)
	{
		AOWGBuilding* Building = Buildings[Index];
		const FOWGBuildingRecord& Record = Building->GetRecord();
		if (IsLoot(Record) && (Record.Contents.IsEmpty() || !Building->IsLit()))
		{
			ForgetGrave(Record.Id);
			Database.DeleteBuilding(Record.Id);
			RemoveBuilding(Building);
		}
	}
}

// ---------------------------------------------------------------- Fallen

bool AOWGGameMode::CanSeeTrap(const AOWGBuilding& Trap, const AActor* Viewer) const
{
	constexpr double SneakingRange = 500.0;

	const AOWGPlayerController* Player = Cast<AOWGPlayerController>(Viewer);
	const AOWGCharacter* Character = Player ? Player->GetPawn<AOWGCharacter>() : nullptr;
	if (!Character || !Player->ActiveCharacter.IsSet())
	{
		return false;
	}
	// Eigene Fallen und die von Verbuendeten kennt man, ausgeloeste sieht jeder.
	return !Trap.GetRecord().bArmed || AreFriends(Player->ActiveCharacter->Summary.Id, Trap.GetRecord().Owner)
		|| (Character->GetCharacterMovement()->IsCrouching() && FVector::Dist(Character->GetActorLocation(), Trap.GetActorLocation()) < SneakingRange);
}

void AOWGGameMode::InteractWithTrap(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Trap)
{
	const FOWGBuildableRow* Row = Trap->GetRow();
	FOWGBuildingRecord Record = Trap->GetRecord();
	const bool bFriend = AreFriends(Player->ActiveCharacter->Summary.Id, Record.Owner);

	if (Record.bArmed)
	{
		// Auch eigene Fallen lassen sich so entschaerfen, etwa um gefahrlos daran zu arbeiten.
		Record.bArmed = false;
		UpdateBuilding(Trap, Record);
		Player->ClientNotify(FString::Printf(TEXT("%s entschärft."), *Row->DisplayName));
		return;
	}
	if (!bFriend)
	{
		Player->ClientNotify(FString::Printf(TEXT("%s ist nicht gespannt."), *Row->DisplayName));
		return;
	}
	if (!Character->GetInventory()->RemoveItems(Row->RearmCost))
	{
		Player->ClientNotify(TEXT("Dir fehlt das Material zum Spannen."));
		return;
	}
	Record.bArmed = true;
	Trap->SetRecord(Record);
	SaveWith(Player, [&] { return Database.SaveBuilding(Record); });
	Player->ClientNotify(FString::Printf(TEXT("%s gespannt."), *Row->DisplayName));
}

void AOWGGameMode::TickTraps()
{
	constexpr double Reach = 40.0;       // halbe Breite einer Figur
	constexpr double MaxHeight = 200.0;

	const double Now = GetWorld()->GetTimeSeconds();
	TArray<AOWGBuilding*> Traps;
	for (AOWGBuilding* Building : Buildings)
	{
		const FOWGBuildableRow* Row = Building->GetRow();
		if (Row->Function == EOWGBuildFunction::Trap && Building->GetRecord().bArmed
			&& ReadyAt.FindRef(Building->GetRecord().Id) <= Now)
		{
			Traps.Add(Building);
		}
	}
	if (Traps.IsEmpty())
	{
		return;
	}

	TArray<AActor*> Creatures;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (AOWGCharacter* Character = It->GetPawn<AOWGCharacter>())
		{
			Creatures.Add(Character);
		}
	}
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (!It->IsTamed())
		{
			Creatures.Add(*It);
		}
	}

	for (AOWGBuilding* Trap : Traps)
	{
		for (AActor* Creature : Creatures)
		{
			// Eine Falle kann ein Tier getoetet haben, das noch in der Liste steht.
			if (!IsCreatureAlive(Creature))
			{
				continue;
			}
			const FVector Location = Creature->GetActorLocation();
			if (FMath::Abs(Location.Z - Trap->GetActorLocation().Z) > MaxHeight || !Trap->IsInFootprint(Location, Reach))
			{
				continue;
			}
			const AOWGCharacter* Character = Cast<AOWGCharacter>(Creature);
			const AOWGPlayerController* Player = Character ? Character->GetController<AOWGPlayerController>() : nullptr;
			if (Character && (!Player || !Player->ActiveCharacter.IsSet()
				|| !CanHarm(Trap->GetRecord().Owner, Player->ActiveCharacter->Summary.Id)))
			{
				continue;
			}
			TriggerTrap(Trap, Creature);
			break;
		}
	}
}

void AOWGGameMode::TriggerTrap(AOWGBuilding* Trap, AActor* Victim)
{
	const FOWGBuildableRow* Row = Trap->GetRow();
	const double Now = GetWorld()->GetTimeSeconds();
	FOWGBuildingRecord Record = Trap->GetRecord();
	const FGuid Defender = GetPartyOf(Record.Owner);

	if (Row->bReusable)
	{
		ReadyAt.Add(Record.Id, Now + Row->CooldownSeconds);
	}
	else
	{
		Record.bArmed = false;
		UpdateBuilding(Trap, Record);
	}

	if (AOWGCharacter* Character = Cast<AOWGCharacter>(Victim))
	{
		AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
		Player->ClientNotify(FString::Printf(TEXT("%s!"), *Row->DisplayName));
		if (!Row->bReusable)
		{
			NotifyParty(Defender, FString::Printf(TEXT("%s ausgelöst von %s!"), *Row->DisplayName, *Player->ActiveCharacter->Summary.Name),
				/*bRemember*/ true);
		}
		if (Row->HoldSeconds > 0.f)
		{
			Character->HeldUntil = Now + Row->HoldSeconds;
			UpdateMoveSpeed(Character);
		}
		if (Row->Damage > 0)
		{
			DamagePlayer(Character, float(Row->Damage));
		}
	}
	else if (AOWGAnimal* Animal = Cast<AOWGAnimal>(Victim))
	{
		if (Row->bAlarm)
		{
			NotifyParty(Defender, FString::Printf(TEXT("%s ausgelöst von: %s"), *Row->DisplayName, *Animal->GetRow()->DisplayName));
		}
		if (Row->Damage > 0 && Animal->ApplyHit(Row->Damage))
		{
			KillAnimal(nullptr, Animal);
		}
	}
}

void AOWGGameMode::TickWatchdogs()
{
	constexpr double Range = 2500.0;
	constexpr double Pause = 60.0;

	const double Now = GetWorld()->GetTimeSeconds();
	for (TActorIterator<AOWGAnimal> Dog(GetWorld()); Dog; ++Dog)
	{
		if (!Dog->IsTamed() || Dog->GetType() != TEXT("Dog") || ReadyAt.FindRef(Dog->TamedId) > Now)
		{
			continue;
		}
		for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
		{
			const AOWGCharacter* Character = It->GetPawn<AOWGCharacter>();
			if (Character && It->ActiveCharacter.IsSet() && FVector::Dist(Character->GetActorLocation(), Dog->GetActorLocation()) < Range
				&& CanHarm(It->ActiveCharacter->Summary.Id, Dog->OwnerCharacter))
			{
				ReadyAt.Add(Dog->TamedId, Now + Pause);
				NotifyParty(GetPartyOf(Dog->OwnerCharacter), TEXT("Dein Wachhund schlägt an!"));
				break;
			}
		}
	}
}

// ---------------------------------------------------------------- Belagerung

AActor* AOWGGameMode::FindSiegeTarget(const AOWGCharacter* Character, const AOWGBuilding* Engine) const
{
	constexpr double MinAim = 0.85; // rund 30 Grad um die Blickrichtung

	const FOWGBuildableRow* Row = Engine->GetRow();
	const FGuid& Shooter = Character->GetController<AOWGPlayerController>()->ActiveCharacter->Summary.Id;
	const FVector Origin = Engine->GetActorLocation();
	AActor* Best = nullptr;
	double BestDistance = Row->Range * 100.0;
	auto Consider = [&](AActor* Actor, double Size)
	{
		const FVector Offset = Actor->GetActorLocation() - Origin;
		const double Distance = FMath::Max(0.0, Offset.Size2D() - Size);
		if (Distance < BestDistance && FVector::DotProduct(Offset.GetSafeNormal2D(), Character->GetActorForwardVector()) > MinAim)
		{
			Best = Actor;
			BestDistance = Distance;
		}
	};

	if (Row->Function == EOWGBuildFunction::Siege)
	{
		for (AOWGBuilding* Building : Buildings)
		{
			if (CanHarm(Shooter, Building->GetRecord().Owner))
			{
				Consider(Building, Building->GetRow()->SizeX * 50.0);
			}
		}
		return Best;
	}

	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		AOWGCharacter* Enemy = It->GetPawn<AOWGCharacter>();
		if (Enemy && It->ActiveCharacter.IsSet() && CanHarm(Shooter, It->ActiveCharacter->Summary.Id))
		{
			Consider(Enemy, 0.0);
		}
	}
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (!It->IsTamed() && It->GetRow()->Damage > 0)
		{
			Consider(*It, 0.0);
		}
	}
	return Best;
}

void AOWGGameMode::FireSiege(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGBuilding* Engine)
{
	const FOWGBuildableRow* Row = Engine->GetRow();
	const FGuid& EngineId = Engine->GetRecord().Id;
	const double Now = GetWorld()->GetTimeSeconds();
	if (ReadyAt.FindRef(EngineId) > Now)
	{
		Player->ClientNotify(TEXT("Wird noch geladen."));
		return;
	}
	AActor* Target = FindSiegeTarget(Character, Engine);
	if (!Target)
	{
		Player->ClientNotify(TEXT("Kein feindliches Ziel in Blickrichtung und Reichweite."));
		return;
	}

	if (Row->Function == EOWGBuildFunction::Ballista)
	{
		// Geschosse fliegen nicht durch Mauern.
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(Engine);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Engine->GetActorLocation() + FVector(0.0, 0.0, Row->SizeZ * 100.0),
			Target->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
		{
			Player->ClientNotify(TEXT("Die Schussbahn ist versperrt."));
			return;
		}
	}
	if (!Row->Ammo.IsNone() && !Character->GetInventory()->RemoveItems({ { Row->Ammo, 1 } }))
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		Player->ClientNotify(FString::Printf(TEXT("Dir fehlt Munition: %s"), *Data.Find<FOWGItemRow>(Data.Items, Row->Ammo)->DisplayName));
		return;
	}
	ReadyAt.Add(EngineId, Now + Row->CooldownSeconds);

	if (AOWGBuilding* Building = Cast<AOWGBuilding>(Target))
	{
		HurtBuilding(Player, Building, Row->Damage);
	}
	else if (AOWGCharacter* Enemy = Cast<AOWGCharacter>(Target))
	{
		Player->ClientNotify(TEXT("Treffer!"));
		DamagePlayer(Enemy, float(Row->Damage));
	}
	else if (AOWGAnimal* Animal = Cast<AOWGAnimal>(Target))
	{
		Player->ClientNotify(TEXT("Treffer!"));
		if (Animal->ApplyHit(Row->Damage))
		{
			KillAnimal(Player, Animal);
		}
	}
	SavePlayer(Player);
}
