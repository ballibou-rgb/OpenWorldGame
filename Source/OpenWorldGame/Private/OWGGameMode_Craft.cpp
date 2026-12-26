#include "OWGGameMode.h"

#include "Engine/World.h"
#include "OWGAnimal.h"
#include "OWGBiomeMap.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGServerConfig.h"
#include "OWGVitalsComponent.h"

// Vorgabe: Docs/Spielsystem. Dort steht, was wozu gedacht ist.

namespace
{
	const FOWGItemRow* FindItemRow(FName Item)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		return Data.Find<FOWGItemRow>(Data.Items, Item);
	}

	const FOWGSkillRow* FindProfession(FName Id)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGSkillRow* Row = Data.Find<FOWGSkillRow>(Data.Skills, Id);
		return Row && Row->bProfession ? Row : nullptr;
	}

	bool HasSkill(const FOWGCharacterRecord& Record, FName Id)
	{
		return Record.Skills.ContainsByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Id; });
	}

	const TCHAR* GetToolName(EOWGToolType Tool)
	{
		switch (Tool)
		{
		case EOWGToolType::Axe: return TEXT("eine Axt");
		case EOWGToolType::Pickaxe: return TEXT("eine Spitzhacke");
		case EOWGToolType::Hoe: return TEXT("eine Hacke");
		case EOWGToolType::Shovel: return TEXT("eine Schaufel");
		case EOWGToolType::Knife: return TEXT("ein Messer");
		case EOWGToolType::Sickle: return TEXT("eine Sichel");
		case EOWGToolType::Saw: return TEXT("eine Säge");
		case EOWGToolType::Hammer: return TEXT("einen Bauhammer");
		case EOWGToolType::SmithHammer: return TEXT("einen Schmiedehammer");
		case EOWGToolType::Chisel: return TEXT("einen Meißel");
		case EOWGToolType::Rod: return TEXT("eine Angel");
		case EOWGToolType::Net: return TEXT("ein Netz");
		case EOWGToolType::Harpoon: return TEXT("eine Harpune");
		default: return TEXT("nichts");
		}
	}

	/** Zieht einen Eintrag, je groesser die Zahl, desto oefter. None bei leerer Liste */
	FName PickWeighted(const TMap<FName, int32>& Weights)
	{
		int32 Total = 0;
		for (const TPair<FName, int32>& Pair : Weights)
		{
			Total += Pair.Value;
		}
		int32 Left = Total > 0 ? FMath::RandRange(1, Total) : 0;
		for (const TPair<FName, int32>& Pair : Weights)
		{
			Left -= Pair.Value;
			if (Left <= 0 && Total > 0)
			{
				return Pair.Key;
			}
		}
		return FName();
	}
}

// ---------------------------------------------------------------- Berufe und Erfahrung

int32 AOWGGameMode::CountFreeProfessions(const FOWGCharacterRecord& Record)
{
	constexpr int32 UsualLimit = 2;
	const int32 Limit = GetDefault<UOWGServerConfig>()->MaxProfessions;
	int32 Taken = 0;
	for (const FOWGSkill& Skill : Record.Skills)
	{
		Taken += FindProfession(Skill.Skill) ? 1 : 0;
	}
	// Der erste Beruf ab Stufe 2, der zweite ab Stufe 3. Server mit mehr Berufen verzichten auf diese Sperre.
	const int32 Allowed = Limit > UsualLimit ? Limit : FMath::Min(Limit, Record.Summary.Stage - 1);
	return FMath::Max(0, Allowed - Taken);
}

bool AOWGGameMode::IsFreeChoice()
{
	return GetDefault<UOWGServerConfig>()->MaxProfessions > 2;
}

void AOWGGameMode::ChooseProfession(AOWGPlayerController* Player, FName Profession)
{
	const FOWGSkillRow* Row = FindProfession(Profession);
	if (!Row || !Player->ActiveCharacter.IsSet() || HasSkill(Player->ActiveCharacter.GetValue(), Profession))
	{
		return;
	}
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	// Auf Servern mit vielen Berufen, etwa zum Testen allein, muss man die Meister nicht suchen.
	if (!IsFreeChoice() && !IsNearMaster(Player, Profession))
	{
		Player->ClientNotify(TEXT("Einen Beruf lernt man nur bei seinem Meister. Such seine Rauchfahne."));
		return;
	}
	if (CountFreeProfessions(Record) <= 0)
	{
		Player->ClientNotify(Record.Summary.Stage < 2 ? TEXT("Einen Beruf lernst du erst ab der zweiten Stufe.")
			: Record.Summary.Stage < 3 ? TEXT("Einen weiteren Beruf lernst du frühestens ab der dritten Stufe.") : TEXT("Mehr Berufe kannst du nicht lernen."));
		return;
	}
	FOWGSkill& Skill = Record.Skills.AddDefaulted_GetRef();
	Skill.Skill = Profession;
	Skill.Level = 1.f;
	SyncPlayer(Player);
	SavePlayer(Player);
	Player->ClientNotify(FString::Printf(TEXT("Du bist jetzt %s, vorerst als Lehrling."), *Row->DisplayName));
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	if (const FOWGMasterRow* Master = Data.Find<FOWGMasterRow>(Data.Masters, Profession))
	{
		Player->ClientShowText(Master->DisplayName, Master->Teach, FName());
	}
	AddProgress(Player, EOWGQuestType::Learn, FName(), 1);
}

void AOWGGameMode::AddExperience(AOWGPlayerController* Player, int32 Amount)
{
	if (Amount > 0 && Player && Player->ActiveCharacter.IsSet())
	{
		Player->ActiveCharacter->Experience += Amount;
		Player->SyncProgress();
	}
}

void AOWGGameMode::TryAdvance(AOWGPlayerController* Player)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	const FOWGEpochRow* Epoch = Data.Find<FOWGEpochRow>(Data.Epochs, Record.Summary.Epoch);
	if (!Epoch || Record.Summary.Stage >= Epoch->Stages.Num())
	{
		return;
	}
	// Auf einem Server mit nur einer Epoche gibt es niemanden zum Austauschen, dort gilt diese Bedingung als erfuellt.
	const bool bNoForeigners = GetDefault<UOWGServerConfig>()->EpochMode == EOWGEpochMode::Fixed;
	bool bHasQuests = false;
	bool bPassed = true;
	Data.Quests->ForeachRow<FOWGQuestRow>(TEXT("TryAdvance"), [&](const FName& Id, const FOWGQuestRow& Quest)
	{
		if (Quest.Epoch != Record.Summary.Epoch || Quest.Stage != Record.Summary.Stage)
		{
			return;
		}
		bHasQuests = true;
		const FOWGQuestProgress* Entry = Record.Quests.FindByPredicate([&](const FOWGQuestProgress& Candidate) { return Candidate.Quest == Id; });
		// Wer schon alle Berufe hat, die Stufe und Server erlauben, muss keinen weiteren lernen.
		bPassed &= (Quest.Type == EOWGQuestType::Exchange && bNoForeigners) || (Quest.Type == EOWGQuestType::Learn && CountFreeProfessions(Record) <= 0) || (Entry && Entry->Count >= Quest.Count);
	});
	const int32 Index = Record.Summary.Stage - 1;
	const int32 Needed = Epoch->StageExperience.IsValidIndex(Index) ? Epoch->StageExperience[Index] : 0;
	if (!bHasQuests || !bPassed || Record.Experience < Needed)
	{
		return;
	}
	++Record.Summary.Stage;
	Player->SyncProgress();
	Player->ClientNotify(FString::Printf(TEXT("Aufstieg! Du bist jetzt %s."), *Epoch->Stages[Record.Summary.Stage - 1]));
	ShowStoryText(Player, TEXT("StageUp"), Record.Summary.Epoch, Record.Summary.Stage);
}

// ---------------------------------------------------------------- Handwerk

FString AOWGGameMode::FindRecipeProblem(const AOWGPlayerController* Player, const AOWGCharacter* Character, const FOWGRecipeRow& Recipe) const
{
	if (Recipe.MinEra > GetWorldState()->Era)
	{
		return TEXT("Das gelingt erst in einem neuen Zeitalter. Noch steht kein Prunkbau auf dieser Welt.");
	}
	if (const FOWGSkillRow* Profession = FindProfession(Recipe.Profession))
	{
		const FOWGSkill* Known = Player->ActiveCharacter->Skills.FindByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Recipe.Profession; });
		if (!Known)
		{
			return FString::Printf(TEXT("Das kann nur: %s."), *Profession->DisplayName);
		}
		if (Known->Level < float(Recipe.ProfessionLevel))
		{
			return FString::Printf(TEXT("Zu wenig Erfahrung: %s Stufe %d nötig."), *Profession->DisplayName, Recipe.ProfessionLevel);
		}
	}
	const UOWGInventoryComponent* Inventory = Character->GetInventory();
	if (Recipe.Tool != EOWGToolType::None && Inventory->GetToolTier(Recipe.Tool) <= 0)
	{
		return FString::Printf(TEXT("Dafür brauchst du %s."), GetToolName(Recipe.Tool));
	}
	if (Recipe.Fuel > 0 && Inventory->CountFuel(Recipe.Heat) < Recipe.Fuel)
	{
		static const TCHAR* const Fuels[] = { TEXT("Brennstoff"), TEXT("Holz"), TEXT("Hartholz, Torf oder Holzkohle"), TEXT("Holzkohle oder Steinkohle"), TEXT("Steinkohle") };
		return FString::Printf(TEXT("Zu wenig Hitze: %d x %s nötig."), Recipe.Fuel, Fuels[FMath::Clamp(Recipe.Heat, 0, 4)]);
	}
	return FString();
}

void AOWGGameMode::FinishCraft(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGRecipeRow& Recipe, int32 Runs)
{
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	if (Recipe.Tool != EOWGToolType::None && Inventory->WearTool(Recipe.Tool, Runs))
	{
		Player->ClientNotify(FString::Printf(TEXT("Du brauchst bald %s, dein Werkzeug ist kaputt."), GetToolName(Recipe.Tool)));
	}
	if (HasSkill(Player->ActiveCharacter.GetValue(), Recipe.Profession))
	{
		for (int32 Run = 0; Run < Runs; ++Run)
		{
			TrainSkill(Player, Recipe.Profession);
		}
	}
}

// ---------------------------------------------------------------- Zerlegen und sammeln

void AOWGGameMode::Butcher(AOWGPlayerController* Hunter, const AOWGAnimal* Animal, const TArray<FName>& Products, int32 Count)
{
	UOWGInventoryComponent* Inventory = Hunter->GetPawn<AOWGCharacter>()->GetInventory();
	const int32 Needed = Animal->GetRow()->KnifeTier;
	const int32 Tier = Inventory->GetToolTier(EOWGToolType::Knife);
	// Je Stufe ueber dem Noetigen etwas mehr. Ganz ohne Messer reisst man nur die Haelfte ab.
	float Share = Needed <= 0 ? 1.f : Tier <= 0 ? 0.5f : 1.f + OWGSettings::Get(TEXT("KnifeBonus")) * FMath::Max(0, Tier - Needed);
	Share *= 1.f + GetSkillBonus(Hunter, TEXT("Hunting"));
	const int32 Yield = FMath::Max(1, FMath::RoundToInt32(Count * Share));

	FString Ruined;
	bool bFull = false;
	for (const FName Product : Products)
	{
		const FOWGItemRow* Row = FindItemRow(Product);
		if (Row->bFine && Tier < Needed)
		{
			Ruined += (Ruined.IsEmpty() ? TEXT("") : TEXT(", ")) + Row->DisplayName;
			continue;
		}
		// Eine Trophaee gibt es nur einmal.
		bFull |= !Inventory->AddItem(Product, Row->MaxStack == 1 ? 1 : Yield);
	}
	if (!Ruined.IsEmpty())
	{
		Hunter->ClientNotify(FString::Printf(TEXT("Dein Messer war zu schlecht. Zerstört: %s"), *Ruined));
	}
	if (bFull)
	{
		Hunter->ClientNotify(TEXT("Dein Inventar ist voll, ein Teil der Beute bleibt liegen."));
	}
	if (Needed > 0 && Tier > 0)
	{
		Inventory->WearTool(EOWGToolType::Knife, 1);
	}
	TrainSkill(Hunter, TEXT("Hunting"));
}

void AOWGGameMode::AddExtraDrops(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGResourceNodeRow& Row, float Share)
{
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	for (const TPair<FName, int32>& Pair : Row.ExtraDrops)
	{
		Inventory->AddItem(Pair.Key, ScaleYield(float(Pair.Value) * Share)); // Was nicht passt, bleibt liegen.
	}
	AddLuckyFind(Player, Row.RandomDrops);
}

void AOWGGameMode::AddLuckyFind(AOWGPlayerController* Player, const TMap<FName, int32>& Weights)
{
	const FName Lucky = PickWeighted(Weights);
	if (!Lucky.IsNone() && Player->GetPawn<AOWGCharacter>()->GetInventory()->AddItem(Lucky, 1))
	{
		Player->ClientNotify(FString::Printf(TEXT("Gefunden: %s"), *FindItemRow(Lucky)->DisplayName));
	}
}

void AOWGGameMode::Fish(AOWGPlayerController* Player, AOWGCharacter* Character, EOWGToolType Tool)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < Character->NextFishTime)
	{
		return;
	}
	Character->NextFishTime = Now + OWGSettings::Get(TEXT("FishSeconds"));

	const FVector Ahead = Character->GetActorLocation() + Character->GetActorForwardVector() * 300.0;
	const FName Biome = OWGBiomeMap::GetBiomeAt(Ahead);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	TMap<FName, int32> Weights;
	Data.Animals->ForeachRow<FOWGAnimalRow>(TEXT("Fish"), [&](const FName& Id, const FOWGAnimalRow& Row)
	{
		if (Row.Category == EOWGAnimalCategory::Catch && Row.CatchTool == Tool && Row.Biomes.Contains(Biome) && (!AOWGAnimal::IsAbroad || AOWGAnimal::IsAbroad(Row)))
		{
			Weights.Add(Id, FMath::Max(1, FMath::RoundToInt32(Row.PerBiome * (GetWorldState()->GetSeason() == EOWGSeason::Autumn ? Row.AutumnFactor : 1.f))));
		}
	});
	const FName Caught = PickWeighted(Weights);
	if (Caught.IsNone())
	{
		Player->ClientNotify(TEXT("Hier gibt es damit nichts zu fangen."));
		return;
	}

	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const bool bBait = Tool == EOWGToolType::Rod && Inventory->RemoveItems({ { TEXT("Bait"), 1 } });
	const float Chance = (OWGSettings::Get(TEXT("FishChance")) + (bBait ? OWGSettings::Get(TEXT("BaitBonus")) : 0.f)) * (1.f + GetSkillBonus(Player, TEXT("Fishing")));
	TrainSkill(Player, TEXT("Fishing"));
	WearDown(Player, Character, EOWGEquipSlot::MainHand);
	if (FMath::FRand() * 100.f >= Chance)
	{
		Player->ClientNotify(bBait ? TEXT("Der Köder ist weg, der Fisch auch.") : TEXT("Nichts angebissen. Mit Köder klappt es besser."));
		return;
	}
	const FOWGAnimalRow* Row = Data.Find<FOWGAnimalRow>(Data.Animals, Caught);
	const int32 Count = ScaleYield(FMath::Max(1.f, Row->Size * OWGSettings::Get(TEXT("AnimalLootPerMeter"))));
	bool bAny = false;
	for (const FName Product : Row->Products)
	{
		bAny |= Inventory->AddItem(Product, Count);
	}
	Player->ClientNotify(bAny ? FString::Printf(TEXT("Gefangen: %s"), *Row->DisplayName) : FString(TEXT("Dein Inventar ist voll.")));
	AddProgress(Player, EOWGQuestType::Hunt, Caught, 1);
	SavePlayer(Player);
}

// ---------------------------------------------------------------- Traenke und Gift

bool AOWGGameMode::HasEffect(const AOWGCharacter* Character, FName Effect) const
{
	const double* Until = Character->Effects.Find(Effect);
	return Until && GetWorld()->GetTimeSeconds() < *Until;
}

bool AOWGGameMode::ApplyRemedy(AOWGPlayerController* Player, AOWGCharacter* Character, const FOWGItemRow& Row)
{
	bool bUsed = false;
	if (Row.Heal > 0)
	{
		FOWGVitals Vitals = Character->GetVitals()->GetVitals();
		Vitals.Health = FMath::Min(100.f, Vitals.Health + float(Row.Heal));
		Character->GetVitals()->SetVitals(Vitals);
		bUsed = true;
	}
	if (Row.bCuresPoison)
	{
		if (Character->Poison > 0.f)
		{
			Player->ClientNotify(TEXT("Das Gift lässt nach."));
		}
		Character->Poison = 0.f;
		bUsed = true;
	}
	if (!Row.Effect.IsNone())
	{
		GiveEffect(Player, Character, Row.Effect, double(Row.EffectMinutes) * 60.0);
		bUsed = true;
	}
	if (Row.bStopsBleeding)
	{
		Character->BleedUntil = 0.0;
		Character->Effects.Remove(TEXT("Bleeding"));
		bUsed = true;
	}
	if (Row.bCuresSickness)
	{
		Character->Effects.Remove(TEXT("Sick"));
		bUsed = true;
	}
	return bUsed;
}

void AOWGGameMode::ReadFragments(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	const int32 Needed = FMath::Max(1, FMath::RoundToInt32(OWGSettings::Get(TEXT("FragmentsPerRecipe"))));
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	TArray<FName> Unknown;
	Data.Recipes->ForeachRow<FOWGRecipeRow>(TEXT("ReadFragments"), [&](const FName& Id, const FOWGRecipeRow& Row)
	{
		if (!Row.Epoch.IsNone() && Row.Epoch != Record.Summary.Epoch && Row.Stage <= Record.Summary.Stage && !Record.LearnedRecipes.Contains(Id))
		{
			Unknown.Add(Id);
		}
	});
	if (Unknown.IsEmpty())
	{
		Player->ClientNotify(TEXT("Daraus kannst du auf deiner Stufe nichts Neues lernen."));
		return;
	}
	if (!Character->GetInventory()->RemoveItems({ { TEXT("RecipeFragment"), Needed } }))
	{
		Player->ClientNotify(FString::Printf(TEXT("Erst %d Fragmente ergeben ein lesbares Rezept."), Needed));
		return;
	}
	const FName Learned = Unknown[FMath::RandRange(0, Unknown.Num() - 1)];
	Record.LearnedRecipes.Add(Learned);
	Player->ClientNotify(FString::Printf(TEXT("Aus den Fragmenten gelernt: %s"), *FindItemRow(Data.Find<FOWGRecipeRow>(Data.Recipes, Learned)->Output)->DisplayName));
	AddProgress(Player, EOWGQuestType::Exchange, FName(), FMath::RoundToInt32(OWGSettings::Get(TEXT("ExchangePerRecipe"))));
	SavePlayer(Player);
}

void AOWGGameMode::PoisonPlayer(AOWGCharacter* Character, float Amount)
{
	AOWGPlayerController* Player = Character->GetController<AOWGPlayerController>();
	if (Amount <= 0.f || !Player)
	{
		return;
	}
	if (Character->Poison <= 0.f)
	{
		Player->ClientNotify(TEXT("Du bist vergiftet! Gegengift hilft, Blutegel auch."));
	}
	Character->Poison = FMath::Min(Character->Poison + Amount, OWGSettings::Get(TEXT("PoisonMax")));
}

void AOWGGameMode::TickEffects(AOWGPlayerController* Player, AOWGCharacter* Character)
{
	if (Character->Poison > 0.f)
	{
		const float Damage = FMath::Min(Character->Poison, OWGSettings::Get(TEXT("PoisonPerSecond")));
		Character->Poison -= Damage;
		Character->GetVitals()->ApplyDamage(Damage); // Ruestung hilft nicht dagegen.
	}
	const double Now = GetWorld()->GetTimeSeconds();
	for (auto It = Character->Effects.CreateIterator(); It; ++It)
	{
		if (Now >= It.Value())
		{
			static const TSet<FName> Potions = { TEXT("Warm"), TEXT("Cool"), TEXT("SmokeProof"), TEXT("FireProof"), TEXT("Rage"), TEXT("Vigor"), TEXT("Royal") };
			if (Potions.Contains(It.Key()))
			{
				Player->ClientNotify(TEXT("Die Wirkung ist vorbei."));
			}
			It.RemoveCurrent();
		}
	}
}
