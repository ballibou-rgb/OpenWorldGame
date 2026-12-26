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
#include "OWGProjectile.h"
#include "OWGResourceNode.h"
#include "OWGVitalsComponent.h"

namespace
{
	int32 GetWearPerHit()
	{
		return FMath::Max(0, FMath::RoundToInt32(OWGSettings::Get(TEXT("WearPerHit"))));
	}

	float GetResistance(const FOWGAnimalRow& Row, EOWGDamageType Type)
	{
		return Type == EOWGDamageType::Slash ? Row.ResistSlash : Type == EOWGDamageType::Pierce ? Row.ResistPierce : Row.ResistBlunt;
	}

	/** Steht Actor so, dass er in Richtung Target schaut? */
	bool IsFacing(const AActor& Actor, const AActor& Target)
	{
		return FVector::DotProduct((Target.GetActorLocation() - Actor.GetActorLocation()).GetSafeNormal2D(), Actor.GetActorForwardVector()) > 0.2;
	}
}

// ---------------------------------------------------------------- Angreifen

void AOWGGameMode::Attack(AOWGCharacter* Character, bool bHeavy)
{
	constexpr double LightPause = 0.6;

	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !Player->ActiveCharacter.IsSet() || Now < Character->NextAttackTime || Now < Character->StaggerUntil || Character->bBlocking)
	{
		return;
	}
	const float Cost = bHeavy ? OWGSettings::Get(TEXT("HeavyStamina")) : OWGSettings::Get(TEXT("StaminaPerAction"));
	if (!Character->GetVitals()->SpendStamina(Cost))
	{
		Player->ClientNotify(TEXT("Du bist erschöpft."));
		return;
	}
	Character->NextAttackTime = Now + (bHeavy ? OWGSettings::Get(TEXT("HeavyPause")) : LightPause);

	AActor* Target = FindTarget(Character, /*bAttack*/ true);
	if (AOWGResourceNode* Node = Cast<AOWGResourceNode>(Target))
	{
		HarvestNode(Player, Character, Node);
		return;
	}

	// Was der Spieler selbst gewaehlt hat und jede Waffe bleibt in der Hand. Sonst greift er von allein zur besten Waffe.
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const FOWGItemRow* Hand = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	if (Target && (!Hand || (!Character->bChoseHand && Hand->Category != EOWGItemCategory::Weapon)))
	{
		Inventory->TakeInHand([](const FOWGItemRow& Row) { return Row.ProjectileSpeed > 0.f ? 0 : Row.Damage + (Row.Category == EOWGItemCategory::Weapon ? 1000 : 0); });
		Hand = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	}

	FOWGHit Hit;
	const FName Skill = Hand ? Hand->Skill : FName(TEXT("Fists"));
	Hit.Damage = Inventory->GetAttackDamage() * (bHeavy ? OWGSettings::Get(TEXT("HeavyFactor")) : 1.f) * (1.f + GetSkillBonus(Player, Skill)) * (HasEffect(Character, TEXT("Rage")) ? 1.f + OWGSettings::Get(TEXT("PotionRage")) : 1.f)
		* (HasEffect(Character, TEXT("Morale")) ? OWGSettings::Get(TEXT("MoraleDamage")) : 1.f)
		* (Inventory->IsBlunt(EOWGEquipSlot::MainHand) ? OWGSettings::Get(TEXT("BluntFactor")) : 1.f);
	Hit.Type = Hand ? Hand->DamageType : EOWGDamageType::Blunt;
	Hit.Knockback = (Hand ? Hand->Knockback : 100.f) * (bHeavy ? 1.5f : 1.f);
	Hit.Source = Character;
	if (AOWGAnimal* Animal = Cast<AOWGAnimal>(Target))
	{
		HitAnimal(Animal, Hit);
	}
	else if (AOWGCharacter* Victim = Cast<AOWGCharacter>(Target))
	{
		HitPlayer(Victim, Hit);
	}
	else if (AOWGBuilding* Building = Cast<AOWGBuilding>(Target))
	{
		AttackBuilding(Player, Character, Building);
	}
	else
	{
		return; // Luftschlag nutzt nichts ab
	}
	if (!Cast<AOWGBuilding>(Target))
	{
		TrainSkill(Player, Skill); // An Waenden uebt man nichts.
	}
	WearDown(Player, Character, EOWGEquipSlot::MainHand);
	CallPets(Player->ActiveCharacter->Summary.Id, Target);
}

void AOWGGameMode::Shoot(AOWGCharacter* Character, const FVector& Direction)
{
	constexpr double MinDraw = 0.25;

	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const FOWGItemRow* Weapon = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	const double Now = GetWorld()->GetTimeSeconds();
	const double Drawn = Character->DrawStart > 0.0 ? Now - Character->DrawStart : 0.0;
	Character->DrawStart = 0.0;
	if (!Player || !Player->ActiveCharacter.IsSet() || !Weapon || Weapon->ProjectileSpeed <= 0.f || Now < Character->NextAttackTime
		|| Now < Character->StaggerUntil || Direction.ContainsNaN() || Direction.IsNearlyZero())
	{
		return;
	}
	const float Draw = float(FMath::Clamp(Drawn / FMath::Max(0.1f, Weapon->DrawSeconds), 0.0, 1.0));
	if (Draw < MinDraw || !Character->GetVitals()->SpendStamina(OWGSettings::Get(TEXT("StaminaPerAction"))))
	{
		return;
	}

	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Shot = Weapon; // was fliegt
	int32 AmmoDamage = 0;
	FName Thrown;
	if (Weapon->Ammo.IsNone())
	{
		Thrown = Inventory->TakeMainHand().Item;
		Inventory->Equip(Thrown); // der naechste Wurfspeer, falls noch einer da ist
	}
	else
	{
		const FName Ammo = Inventory->TakeAmmo(Weapon->Ammo);
		if (Ammo.IsNone())
		{
			Player->ClientNotify(FString::Printf(TEXT("Dir fehlt Munition: %s"), *Data.Find<FOWGItemRow>(Data.Items, Weapon->Ammo)->DisplayName));
			return;
		}
		Shot = Data.Find<FOWGItemRow>(Data.Items, Ammo);
		AmmoDamage = Shot->Damage;
		WearDown(Player, Character, EOWGEquipSlot::MainHand);
	}
	Character->NextAttackTime = Now + 0.3;

	const FVector Aim = Direction.GetSafeNormal();
	const FTransform Start(Aim.Rotation(), Character->GetActorLocation() + FVector(0.0, 0.0, 55.0) + Aim * 60.0);
	AOWGProjectile* Projectile = GetWorld()->SpawnActorDeferred<AOWGProjectile>(
		AOWGProjectile::StaticClass(), Start, nullptr, Character, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Projectile->Damage = (Weapon->Damage + AmmoDamage) * Draw * (1.f + GetSkillBonus(Player, Weapon->Skill));
	Projectile->Skill = Weapon->Skill;
	Projectile->DamageType = Weapon->DamageType;
	Projectile->Knockback = Weapon->Knockback;
	Projectile->Venom = Shot->Venom;
	Projectile->bIncendiary = Shot->bIncendiary;
	Projectile->bBarbed = Shot->bBarbed;
	Projectile->bSmoke = Shot->bSmoke;
	Projectile->Thrown = Shot->bIncendiary || Shot->bSmoke ? FName() : Thrown; // Eine Bombe hebt niemand mehr auf.
	Projectile->InitProjectile(Character, Aim * (Weapon->ProjectileSpeed * (0.4f + 0.6f * Draw)));
	Projectile->FinishSpawning(Start);
}

void AOWGGameMode::HandleImpact(AOWGProjectile& Projectile, const FHitResult& Impact)
{
	AOWGCharacter* Shooter = Cast<AOWGCharacter>(Projectile.Shooter.Get());
	FOWGHit Hit;
	Hit.Damage = Projectile.Damage;
	Hit.Type = Projectile.DamageType;
	Hit.Knockback = Projectile.Knockback;
	Hit.Venom = Projectile.Venom;
	Hit.bBleed = Projectile.bBarbed;
	if (Projectile.bSmoke)
	{
		BurstSmoke(Impact.ImpactPoint);
	}
	Hit.Source = Shooter;

	AActor* Target = Impact.GetActor();
	const AOWGPlayerController* Player = Shooter ? Shooter->GetController<AOWGPlayerController>() : nullptr;
	if (Player && Player->ActiveCharacter.IsSet())
	{
		const FGuid& Self = Player->ActiveCharacter->Summary.Id;
		AOWGAnimal* Animal = Cast<AOWGAnimal>(Target);
		AOWGCharacter* Victim = Cast<AOWGCharacter>(Target);
		const AOWGPlayerController* Other = Victim ? Victim->GetController<AOWGPlayerController>() : nullptr;
		if (Animal && (!Animal->IsTamed() || CanHarm(Self, Animal->OwnerCharacter)))
		{
			TrainSkill(Shooter->GetController<AOWGPlayerController>(), Projectile.Skill);
			HitAnimal(Animal, Hit);
			CallPets(Self, Target);
		}
		else if (Other && Other->ActiveCharacter.IsSet() && CanHarm(Self, Other->ActiveCharacter->Summary.Id))
		{
			TrainSkill(Shooter->GetController<AOWGPlayerController>(), Projectile.Skill);
			HitPlayer(Victim, Hit);
			CallPets(Self, Target);
		}
	}
	AOWGBuilding* Building = Cast<AOWGBuilding>(Target);
	if (Projectile.bIncendiary && Building && Player && Player->ActiveCharacter.IsSet()
		&& (CanHarm(Player->ActiveCharacter->Summary.Id, Building->GetRecord().Owner) || Building->GetRecord().Owner == Player->ActiveCharacter->Summary.Id))
	{
		SetOnFire(Building, TEXT("Brandgeschoss"));
	}
	if (!Projectile.Thrown.IsNone())
	{
		FOWGItemStack Stack;
		Stack.Item = Projectile.Thrown;
		Stack.Count = 1;
		SpawnLoot(Impact.ImpactPoint + Impact.ImpactNormal * 30.0, { Stack }, TEXT("LootSack"), OWGSettings::Get(TEXT("LootLifetimeMinutes")));
	}
}

// ---------------------------------------------------------------- Treffer

void AOWGGameMode::HitAnimal(AOWGAnimal* Animal, const FOWGHit& Hit)
{
	const FOWGAnimalRow* Row = Animal->GetRow();
	const AOWGCharacter* Hunter = Cast<AOWGCharacter>(Hit.Source);
	AOWGPlayerController* Player = Hunter ? Hunter->GetController<AOWGPlayerController>() : nullptr;

	float Damage = Hit.Damage * GetResistance(*Row, Hit.Type) + Hit.Venom;
	Damage *= Hit.bBleed ? OWGSettings::Get(TEXT("BarbedFactor")) : 1.f; // Blutet weiter, abgerechnet wird sofort.
	const TCHAR* Note = TEXT("");
	if (Animal->IsStunned())
	{
		Damage *= OWGSettings::Get(TEXT("StunFactor"));
		Note = TEXT(" (taumelt)");
	}
	else if (Hit.Source && Animal->IsUnaware() && !IsFacing(*Animal, *Hit.Source))
	{
		Damage *= OWGSettings::Get(TEXT("BackstabFactor"));
		Note = TEXT(" (überrascht!)");
	}

	if (Hit.Source && Hit.Knockback > 0.f)
	{
		// Schwere Tiere lassen sich kaum schubsen.
		const FVector Away = (Animal->GetActorLocation() - Hit.Source->GetActorLocation()).GetSafeNormal2D();
		Animal->LaunchCharacter(Away * (Hit.Knockback / FMath::Max(0.5f, Animal->GetCurrentSize())), true, false);
	}
	if (Animal->ApplyHit(FMath::Max(1, FMath::RoundToInt32(Damage)), Hit.Source))
	{
		const AOWGAnimal* Pet = Cast<AOWGAnimal>(Hit.Source);
		AOWGPlayerController* Rewarded = Pet ? FindPlayer(Pet->OwnerCharacter) : Player;
		if (Animal->IsTamed())
		{
			NotifyParty(GetPartyOf(Animal->OwnerCharacter), FString::Printf(TEXT("%s ist gefallen. Anders als du kehrt ein Tier dieser Welt niemals zurück."), *Animal->GetDisplayName()), /*bRemember*/ true);
		}
		KillAnimal(Rewarded && Rewarded->GetPawn() ? Rewarded : nullptr, Animal);
		return;
	}
	// Wer knapp ueberlebt, traegt manchmal eine Narbe davon.
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGAnimalTraitRow* Scar = Data.Find<FOWGAnimalTraitRow>(Data.AnimalTraits, TEXT("Scarred"));
	FOWGAnimalTraits Traits = Animal->GetTraits();
	if (Animal->IsTamed() && Traits.Mark.IsNone() && Scar && Row->Size >= Scar->MinSize && Animal->GetHealth() < Animal->GetMaxHealth() * 0.2f && FMath::FRand() * 100.f < OWGSettings::Get(TEXT("ScarChance")))
	{
		Traits.Mark = TEXT("Scarred");
		Animal->SetTraits(Traits);
		Database.SaveAnimal(MakeRecord(Animal));
		NotifyParty(GetPartyOf(Animal->OwnerCharacter), FString::Printf(TEXT("%s hat eine Narbe fürs Leben davongetragen."), *Animal->GetRow()->DisplayName), /*bRemember*/ true);
	}
	if (Player)
	{
		Player->ClientNotify(FString::Printf(TEXT("%s: %d / %d%s"), *Animal->GetDisplayName(), Animal->GetHealth(), Animal->GetMaxHealth(), Note));
	}
}

void AOWGGameMode::HitPlayer(AOWGCharacter* Victim, const FOWGHit& Hit)
{
	AOWGPlayerController* Player = Victim->GetController<AOWGPlayerController>();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Player || !Player->ActiveCharacter.IsSet() || Now < Victim->DodgeUntil)
	{
		return; // ausgewichen
	}
	CallPets(Player->ActiveCharacter->Summary.Id, Hit.Source);

	UOWGInventoryComponent* Inventory = Victim->GetInventory();
	float Damage = Hit.Damage;
	if (Victim->bBlocking && Hit.Source && IsFacing(*Victim, *Hit.Source) && Victim->GetVitals()->SpendStamina(OWGSettings::Get(TEXT("BlockStamina"))))
	{
		const EOWGEquipSlot Slot = Inventory->GetWorn(EOWGEquipSlot::OffHand) ? EOWGEquipSlot::OffHand : EOWGEquipSlot::MainHand;
		const FOWGItemRow* Guard = Inventory->GetWorn(Slot);
		const bool bParry = Now - Victim->BlockStart < OWGSettings::Get(TEXT("ParryWindow"));
		const float Power = (Guard ? Guard->Block : 2) * (bParry ? OWGSettings::Get(TEXT("ParryFactor")) : 1.f) * (1.f + GetSkillBonus(Player, TEXT("Blocking")));
		TrainSkill(Player, TEXT("Blocking"));
		WearDown(Player, Victim, Slot);
		if (Damage <= Power)
		{
			if (bParry)
			{
				// Wer in die Parade laeuft, taumelt.
				const double StunSeconds = OWGSettings::Get(TEXT("StunSeconds"));
				if (AOWGAnimal* Animal = Cast<AOWGAnimal>(Hit.Source))
				{
					Animal->Stun(StunSeconds);
				}
				else if (AOWGCharacter* Attacker = Cast<AOWGCharacter>(Hit.Source))
				{
					Attacker->StaggerUntil = Now + StunSeconds;
					UpdateMoveSpeed(Attacker);
				}
				Player->ClientNotify(TEXT("Pariert!"));
			}
			return;
		}
		// Durchgebrochen: Der Rest geht durch, und die Deckung ist offen.
		Damage -= Power;
		Victim->bBlocking = false;
		Victim->StaggerUntil = Now + 0.8;
		UpdateMoveSpeed(Victim);
	}

	if (Now < Victim->StaggerUntil)
	{
		Damage *= OWGSettings::Get(TEXT("StunFactor"));
	}
	for (const EOWGEquipSlot Slot : { EOWGEquipSlot::Head, EOWGEquipSlot::Body, EOWGEquipSlot::Legs, EOWGEquipSlot::Feet, EOWGEquipSlot::Cloak })
	{
		WearDown(Player, Victim, Slot);
	}
	if (Hit.Source && Hit.Knockback > 0.f)
	{
		Victim->LaunchCharacter((Victim->GetActorLocation() - Hit.Source->GetActorLocation()).GetSafeNormal2D() * Hit.Knockback, true, false);
	}
	PoisonPlayer(Victim, Hit.Venom);
	if (Hit.bBleed)
	{
		Victim->BleedUntil = Now + OWGSettings::Get(TEXT("BleedSeconds"));
	}
	TrainSkill(Player, TEXT("ArmorWearing"));
	DamagePlayer(Victim, Damage * (1.f - GetSkillBonus(Player, TEXT("ArmorWearing"))));
}

void AOWGGameMode::HandleStrike(AOWGAnimal& Animal, AActor& Target)
{
	FOWGHit Hit;
	Hit.Damage = float(Animal.GetStrikeDamage());
	Hit.Type = Animal.GetRow()->Category == EOWGAnimalCategory::Predator ? EOWGDamageType::Slash : EOWGDamageType::Blunt;
	Hit.Knockback = Animal.GetCurrentSize() * 150.f;
	Hit.Source = &Animal;
	Hit.Venom = Animal.IsYoung() ? 0.f : Animal.GetRow()->Venom;
	Hit.bBleed = Animal.GetRow()->Category == EOWGAnimalCategory::Predator && !Animal.IsTamed() && Hit.Damage > 5.f && FMath::FRand() * 100.f < OWGSettings::Get(TEXT("BleedChance"));
	if (AOWGCharacter* Victim = Cast<AOWGCharacter>(&Target))
	{
		AOWGPlayerController* Bitten = Victim->GetController<AOWGPlayerController>();
		if (Animal.GetType() == TEXT("Rat") && Bitten && !HasEffect(Victim, TEXT("Clean")) && FMath::FRand() * 100.f < OWGSettings::Get(TEXT("RatSickChance")))
		{
			GiveEffect(Bitten, Victim, TEXT("Sick"), OWGSettings::Get(TEXT("SickMinutes")) * 60.0);
		}
		HitPlayer(Victim, Hit);
	}
	else if (AOWGAnimal* Other = Cast<AOWGAnimal>(&Target))
	{
		HitAnimal(Other, Hit);
	}
}

void AOWGGameMode::WearDown(AOWGPlayerController* Player, AOWGCharacter* Character, EOWGEquipSlot Slot, int32 Factor)
{
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const bool bSharpBefore = !Inventory->IsBlunt(Slot);
	const bool bBroken = Inventory->WearDown(Slot, GetWearPerHit() * Factor);
	if (!bBroken && bSharpBefore && Inventory->IsBlunt(Slot))
	{
		Player->ClientNotify(TEXT("Deine Ausrüstung ist stumpf und abgenutzt. Zeit zum Reparieren."));
	}
	if (bBroken)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FName Item = Inventory->GetEquipment()[int32(Slot)].Item;
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
		// Holz und Knochen zerbrechen ganz, alles andere laesst sich reparieren.
		if (Slot == EOWGEquipSlot::MainHand && Row->ToolType != EOWGToolType::None && Row->Tier <= 1)
		{
			Inventory->TakeMainHand();
			Player->ClientNotify(FString::Printf(TEXT("%s ist zerbrochen."), *Row->DisplayName));
			return;
		}
		Player->ClientNotify(FString::Printf(TEXT("%s ist kaputt. Reparieren kannst du an der Werkbank, Metall am Amboss."), *Row->DisplayName));
	}
}

// ---------------------------------------------------------------- Verteidigen

void AOWGGameMode::SetBlocking(AOWGCharacter* Character, bool bBlocking)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (bBlocking && (Now < Character->StaggerUntil || Character->bBlocking))
	{
		return;
	}
	Character->bBlocking = bBlocking;
	// Eine kurze Pause zwischen zwei Paraden, damit sich schnelles Tippen nicht lohnt
	Character->BlockStart = bBlocking && Now - Character->BlockStart < 0.6 ? 0.0 : Now;
	UpdateMoveSpeed(Character);
}

void AOWGGameMode::Dodge(AOWGCharacter* Character, const FVector& Direction)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double Seconds = OWGSettings::Get(TEXT("DodgeSeconds"));
	if (Direction.ContainsNaN() || !Character->GetCharacterMovement()->IsMovingOnGround() || Now < Character->DodgeUntil + 0.3 || Now < Character->StaggerUntil || Now < Character->HeldUntil
		|| !Character->GetVitals()->SpendStamina(OWGSettings::Get(TEXT("DodgeStamina"))))
	{
		return;
	}
	Character->DodgeUntil = Now + Seconds;
	Character->Roll(Direction);
}

void AOWGGameMode::Repair(AOWGPlayerController* Player)
{
	constexpr double StationRange = 600.0;
	AOWGCharacter* Character = GetActingCharacter(Player);
	if (!Character)
	{
		return;
	}
	if (!IsBuildingNear(Character->GetActorLocation(), StationRange, [](const AOWGBuilding& Building) { return Building.GetRecord().Type == TEXT("Workbench") || Building.GetRecord().Type == TEXT("Anvil"); }))
	{
		Player->ClientNotify(TEXT("Zum Reparieren brauchst du eine Werkbank oder einen Amboss in der Nähe."));
		return;
	}
	const bool bAnvil = IsBuildingNear(Character->GetActorLocation(), StationRange, [](const AOWGBuilding& Building) { return Building.GetRecord().Type == TEXT("Anvil"); });
	int32 Repaired = 0;
	const TArray<FName> Missing = Character->GetInventory()->RepairAll(bAnvil, Repaired);
	FString Text;
	for (const FName Item : Missing)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
		Text += (Text.IsEmpty() ? TEXT(" Dafür fehlt noch: ") : TEXT(", ")) + (Row ? Row->DisplayName : FString(TEXT("ein Amboss in der Nähe")));
	}
	SavePlayer(Player);
	Player->ClientNotify(Repaired == 0 && Text.IsEmpty() ? FString(TEXT("Hier gibt es nichts zu reparieren.")) : FString::Printf(TEXT("%d Teile repariert.%s"), Repaired, *Text));
}

// ---------------------------------------------------------------- Begleiter

AOWGPlayerController* AOWGGameMode::FindPlayer(const FGuid& CharacterId) const
{
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet() && It->ActiveCharacter->Summary.Id == CharacterId)
		{
			return *It;
		}
	}
	return nullptr;
}

FOWGTamedAnimalRecord AOWGGameMode::MakeRecord(const AOWGAnimal* Animal) const
{
	FOWGTamedAnimalRecord Record;
	Record.Id = Animal->TamedId;
	Record.Type = Animal->GetType();
	Record.Owner = Animal->OwnerCharacter;
	Record.Location = Animal->Home;
	Record.ProductReadyAt = Animal->ProductReadyAt;
	Record.BornAt = Animal->GetBornAt();
	Record.bFollowing = Animal->bFollowing;
	Record.FedUntil = Animal->FedUntil;
	Record.Traits = Animal->GetTraits();
	return Record;
}

void AOWGGameMode::FeedWildAnimal(AOWGPlayerController* Player, AOWGCharacter* Character, AOWGAnimal* Animal, FName Item)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGAnimalRow* Row = Animal->GetRow();
	const FOWGItemRow* Food = Data.Find<FOWGItemRow>(Data.Items, Item);
	const FString Name = Animal->GetDisplayName();
	if (Row->bHuman)
	{
		Player->ClientNotify(TEXT("Er sieht durch dich hindurch. Mit ihm lässt sich nicht reden."));
		return;
	}
	if (!Row->bTameable)
	{
		Player->ClientNotify(FString::Printf(TEXT("%s lässt sich nicht zähmen."), *Name));
		return;
	}
	if (!Food || Food->Food <= 0)
	{
		Player->ClientNotify(FString::Printf(TEXT("Wähle Futter, um %s anzulocken."), *Name));
		return;
	}
	const bool bMeat = Food->Category == EOWGItemCategory::AnimalProduct;
	if ((Row->Diet == EOWGDiet::Plants && bMeat) || (Row->Diet == EOWGDiet::Meat && !bMeat))
	{
		Player->ClientNotify(FString::Printf(TEXT("%s mag das nicht. %s"), *Name, Row->Diet == EOWGDiet::Meat ? TEXT("Versuch Fleisch.") : TEXT("Versuch Pflanzen.")));
		return;
	}
	if (!Animal->IsUnaware() && !Animal->IsHeld())
	{
		Player->ClientNotify(FString::Printf(TEXT("%s ist zu aufgeregt. Schleich dich an oder fang es mit einer Falle."), *Name));
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < Animal->NextFeedTime)
	{
		Player->ClientNotify(FString::Printf(TEXT("%s frisst noch."), *Name));
		return;
	}

	Character->GetInventory()->RemoveItems({ { Item, 1 } });
	Animal->NextFeedTime = Now + OWGSettings::Get(TEXT("FeedPause"));
	Animal->GainTrust(100.f / FMath::Max(1, Row->TameEffort) / Animal->GetFactors().Taming * (Animal->IsYoung() ? OWGSettings::Get(TEXT("YoungTrustFactor")) : 1.f) * (1.f + GetSkillBonus(Player, TEXT("Taming")) + GetSkillBonus(Player, TEXT("Breeder")) + (Item == TEXT("AnimalFeed") ? 1.f : 0.f)));
	TrainSkill(Player, TEXT("Taming"));
	TrainSkill(Player, TEXT("Breeder"));
	if (Animal->Trust < 99.5f)
	{
		Player->ClientNotify(FString::Printf(TEXT("%s fasst Vertrauen: %d %%"), *Name, FMath::RoundToInt32(Animal->Trust)));
		return;
	}

	ScheduleAnimalRespawn(Animal);
	Animal->TamedId = FGuid::NewGuid();
	Animal->OwnerCharacter = Player->ActiveCharacter->Summary.Id;
	Animal->Home = Animal->GetActorLocation();
	Animal->ProductReadyAt = 0;
	Animal->FedUntil = FDateTime::UtcNow().ToUnixTimestamp() + int64(OWGSettings::Get(TEXT("FedHours")) * 3600.f);
	Player->ClientNotify(FString::Printf(TEXT("%s ist jetzt zahm.%s"), *Name, Row->bCompanion ? TEXT(" Mit G folgt es dir.") : TEXT("")));
	AddProgress(Player, EOWGQuestType::Tame, Animal->GetType(), 1);
	SaveWith(Player, [&] { return Database.SaveAnimal(MakeRecord(Animal)); });
}

void AOWGGameMode::CommandPets(AOWGCharacter* Character)
{
	constexpr double Range = 1200.0;

	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	if (!GetActingCharacter(Player))
	{
		return;
	}
	// Das naechste eigene Tier, das folgen kann. Es wechselt zwischen Folgen und Warten.
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	AOWGAnimal* Nearest = nullptr;
	double NearestDistance = Range;
	int32 Following = 0;
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (!It->IsTamed() || It->OwnerCharacter != Self || !It->GetRow()->bCompanion)
		{
			continue;
		}
		Following += It->bFollowing ? 1 : 0;
		const double Distance = FVector::Dist(It->GetActorLocation(), Character->GetActorLocation());
		if (Distance < NearestDistance)
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}
	if (!Nearest)
	{
		Player->ClientNotify(TEXT("Kein eigenes Tier in der Nähe, das dir folgen kann."));
		return;
	}
	if (!Nearest->bFollowing && Following >= FMath::RoundToInt32(OWGSettings::Get(TEXT("PetLimit"))))
	{
		Player->ClientNotify(TEXT("Dir folgen schon genug Tiere."));
		return;
	}
	Nearest->bFollowing = !Nearest->bFollowing;
	Nearest->Home = Nearest->GetActorLocation();
	Database.SaveAnimal(MakeRecord(Nearest));
	Player->ClientNotify(FString::Printf(TEXT("%s %s"), *Nearest->GetDisplayName(), Nearest->bFollowing ? TEXT("folgt dir.") : TEXT("wartet hier.")));
}

void AOWGGameMode::CallPets(const FGuid& OwnerId, AActor* Target)
{
	if (!Target)
	{
		return;
	}
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		// Nie auf Freunde hetzen
		const AOWGAnimal* Animal = Cast<AOWGAnimal>(Target);
		if (It->IsTamed() && It->OwnerCharacter == OwnerId && !(Animal && Animal->IsTamed() && AreFriends(OwnerId, Animal->OwnerCharacter))
			&& !Cast<AOWGBuilding>(Target))
		{
			It->Assist(Target);
		}
	}
}
