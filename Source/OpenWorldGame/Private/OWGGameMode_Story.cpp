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
#include "OWGLog.h"
#include "OWGMaster.h"
#include "OWGPlayerController.h"
#include "OWGResourceNode.h"
#include "OWGServerConfig.h"
#include "OWGWorldGenerator.h"
#include "TimerManager.h"

// Die Geschichte: Texte, Meister, Funde, die Zurueckgelassenen, der Prunkbau, Brieftauben. Vorgabe: Docs/Geschichte.

namespace
{
	/** Alle Texte einer Art. Target None im Text passt immer. */
	TArray<FName> FindTexts(FName Kind, FName Target, int32 Stage = 0)
	{
		TArray<FName> Found;
		UOWGDataSubsystem::Get().Texts->ForeachRow<FOWGTextRow>(TEXT("FindTexts"), [&](const FName& Id, const FOWGTextRow& Row)
		{
			if (Row.Kind == Kind && (Row.Target.IsNone() || Row.Target == Target) && (Stage == 0 || Row.Stage == Stage))
			{
				Found.Add(Id);
			}
		});
		return Found;
	}

	const FOWGTextRow* GetText(FName Id)
	{
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		return Data.Find<FOWGTextRow>(Data.Texts, Id);
	}

	const FOWGTextRow* PickText(FName Kind, FName Target)
	{
		const TArray<FName> Found = FindTexts(Kind, Target);
		return Found.IsEmpty() ? nullptr : GetText(Found[FMath::RandRange(0, Found.Num() - 1)]);
	}
}

void AOWGGameMode::ShowStoryText(AOWGPlayerController* Player, FName Kind, FName Target, int32 Stage)
{
	const TArray<FName> Found = FindTexts(Kind, Target, Stage);
	if (!Found.IsEmpty())
	{
		const FOWGTextRow* Row = GetText(Found[0]);
		Player->ClientShowText(Row->Title, Row->Text, FName());
	}
}

// ---------------------------------------------------------------- Inschriften und Funde

void AOWGGameMode::ReadInscription(AOWGPlayerController* Player, FName Kind, const FString& Place)
{
	const TArray<FName> Found = FindTexts(Kind, FName());
	if (Found.IsEmpty())
	{
		return;
	}
	// Derselbe Stein sagt immer dasselbe.
	const FName Id = Found[int32(GetTypeHash(Place) % uint32(Found.Num()))];
	const FOWGTextRow* Row = GetText(Id);
	Player->ClientShowText(Row->Title, Row->Text, FName());

	// Gelesenes steht bei den bekannten Gegenstaenden. So bleibt es ohne eigene Tabelle gespeichert.
	TArray<FName>& Known = Player->ActiveCharacter->KnownItems;
	if (!Known.Contains(Id))
	{
		Known.Add(Id);
		AddExperience(Player, FMath::RoundToInt32(OWGSettings::Get(TEXT("XpDiscover"))));
		if (Kind == TEXT("Lore"))
		{
			AddProgress(Player, EOWGQuestType::Discover, TEXT("Ruin"), 1);
			AddProgress(Player, EOWGQuestType::Discover, TEXT("Lore"), 1);
		}
		SavePlayer(Player);
	}
}

// ---------------------------------------------------------------- Meister

void AOWGGameMode::SpawnMasters()
{
	constexpr int32 Attempts = 80;
	constexpr int32 Size = int32(OWGBiomeMap::TileSize) - 1500;
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FString& WorldCode = GetWorldState()->GetWorldCode();
	Data.Masters->ForeachRow<FOWGMasterRow>(TEXT("SpawnMasters"), [&](const FName& Id, const FOWGMasterRow& Row)
	{
		TArray<int32> Tiles;
		for (int32 Index = 0; Index < Row.Biomes.Num() && Tiles.IsEmpty(); ++Index)
		{
			Tiles = OWGBiomeMap::GetTilesOf(Row.Biomes[Index]);
		}
		if (Tiles.IsEmpty())
		{
			UE_LOG(LogOWG, Warning, TEXT("Kein Platz fuer Meister %s auf dieser Karte"), *Id.ToString());
			return;
		}
		// Der Platz folgt allein aus dem Weltcode: eben, trocken und ohne Haus.
		FOWGWorldRandom Random(FString::Printf(TEXT("%s/Meister.%s"), *WorldCode, *Id.ToString()));
		FVector Best(0.0, 0.0, 0.0);
		double BestNormal = -1.0;
		for (int32 Attempt = 0; Attempt < Attempts && BestNormal < 0.98; ++Attempt)
		{
			const FVector Center = OWGBiomeMap::GetTileCenter(Tiles[Random.Next(Tiles.Num())]);
			const double X = Center.X + Random.Next(Size) - Size / 2;
			const double Y = Center.Y + Random.Next(Size) - Size / 2;
			const double Height = OWGLand::GetHeight(X, Y);
			const double Normal = Height > 80.0 ? OWGLand::GetNormal(X, Y).Z : -1.0;
			if (Normal > BestNormal)
			{
				BestNormal = Normal;
				Best = FVector(X, Y, Height);
			}
		}
		const FTransform Transform(FRotator(0.0, Random.Next(360), 0.0), Best + FVector(0.0, 0.0, 90.0));
		AOWGMaster* Master = GetWorld()->SpawnActorDeferred<AOWGMaster>(AOWGMaster::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Master->InitMaster(Id);
		Master->FinishSpawning(Transform);
		UE_LOG(LogOWG, Display, TEXT("Meister %s: x=%d m, y=%d m"), *Id.ToString(), int32(Best.X / 100.0), int32(Best.Y / 100.0));
	});
}

void AOWGGameMode::TalkToMaster(AOWGPlayerController* Player, const AOWGMaster* Master)
{
	const FOWGMasterRow* Row = Master->GetRow();
	const FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	const FName Profession = Master->GetProfession();
	const FOWGSkill* Known = Record.Skills.FindByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Profession; });
	constexpr float GrandMaster = 95.f;
	if (Known)
	{
		Player->ClientShowText(Row->DisplayName, Known->Level > GrandMaster ? Row->Praise : Row->Greeting, FName());
		return;
	}
	if (CountFreeProfessions(Record) > 0)
	{
		Player->ClientShowText(Row->DisplayName, Row->Greeting, Profession); // mit Knopf zum Erlernen
		return;
	}
	Player->ClientShowText(Row->DisplayName, Record.Summary.Stage < 2 ? Row->TooLow
		: Record.Summary.Stage < 3 ? FString(TEXT("„Ein Handwerk trägst du schon. Das zweite lernst du erst, wenn dein Volk dich höher achtet.“"))
		: FString(TEXT("„Du hast bereits zwei Berufe gebunden. Ein drittes Handwerk ist dir verwehrt.“")), FName());
}

bool AOWGGameMode::IsNearMaster(const AOWGPlayerController* Player, FName Profession) const
{
	constexpr double Range = 800.0;
	const APawn* Pawn = Player->GetPawn();
	for (TActorIterator<AOWGMaster> It(GetWorld()); It; ++It)
	{
		if (Pawn && It->GetProfession() == Profession && FVector::Dist(It->GetActorLocation(), Pawn->GetActorLocation()) < Range)
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------- Die Zurueckgelassenen und die grossen Wesen

void AOWGGameMode::SpawnRemnants()
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	TArray<FName> Types;
	Data.Animals->ForeachRow<FOWGAnimalRow>(TEXT("SpawnRemnants"), [&](const FName& Id, const FOWGAnimalRow& Row)
	{
		if (Row.bHuman)
		{
			Types.Add(Id);
		}
	});
	for (TActorIterator<AOWGResourceNode> It(GetWorld()); It && !Types.IsEmpty(); ++It)
	{
		if (It->GetRow()->ReadKind != TEXT("Lore"))
		{
			continue;
		}
		FOWGWorldRandom Random(GetWorldState()->GetWorldCode() + TEXT("/Irre.") + It->GetNodeId());
		// Mal einer, mal zwei, mal liegt die Ruine still.
		for (int32 Count = Random.Next(3); Count > 0; --Count)
		{
			const FVector Place = It->GetActorLocation() + FRotator(0.0, Random.Next(360), 0.0).Vector() * (400.0 + Random.Next(600));
			if (OWGLand::GetHeight(Place.X, Place.Y) > 0.0)
			{
				SpawnAnimal(Types[Random.Next(Types.Num())], FVector(Place.X, Place.Y, OWGLand::GetHeight(Place.X, Place.Y)), 0);
			}
		}
	}
}

void AOWGGameMode::NotifyNearby(const FVector& Location, double Range, const FString& Message) const
{
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		const APawn* Pawn = It->GetPawn();
		if (Pawn && FVector::Dist(Pawn->GetActorLocation(), Location) < Range)
		{
			It->ClientNotify(Message);
		}
	}
}

void AOWGGameMode::HandleAlert(AOWGAnimal& Animal, AActor& Target)
{
	constexpr double Earshot = 3500.0;
	const FOWGAnimalRow* Row = Animal.GetRow();
	const FVector Location = Animal.GetActorLocation();
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bCries = Now >= Animal.NextCryTime; // Nicht bei jedem Atemzug dasselbe
	Animal.NextCryTime = bCries ? Now + 45.0 : Animal.NextCryTime;
	if (Row->Category == EOWGAnimalCategory::Boss)
	{
		if (const FOWGTextRow* Text = bCries ? PickText(TEXT("BossMeet"), Animal.GetType()) : nullptr)
		{
			NotifyNearby(Location, Earshot * 2.0, Text->Text);
		}
		return;
	}
	if (Row->bHuman)
	{
		if (const FOWGTextRow* Text = bCries ? PickText(TEXT("RemnantAlert"), Animal.GetType()) : nullptr)
		{
			NotifyNearby(Location, Earshot, FString::Printf(TEXT("%s: %s"), *Row->DisplayName, *Text->Text));
		}
		return;
	}
	// Feuer haelt Raubtiere meistens fern.
	if (Row->Category == EOWGAnimalCategory::Predator && FMath::FRand() * 100.f < OWGSettings::Get(TEXT("FireFearChance"))
		&& IsBuildingNear(Target.GetActorLocation(), OWGSettings::Get(TEXT("FireRadius")), [](const AOWGBuilding& Building) { return Building.IsLit(); }))
	{
		Animal.Scare(15.0);
		return;
	}
	if (Row->bPack)
	{
		for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
		{
			if (*It != &Animal && It->GetType() == Animal.GetType() && !It->IsTamed() && !It->IsYoung() && FVector::Dist(It->GetActorLocation(), Location) < Earshot * (Animal.GetFactors().bLeads ? 2.0 : 1.0))
			{
				It->Join(&Target);
			}
		}
	}
}

void AOWGGameMode::HandleStoryKill(AOWGPlayerController* Hunter, const AOWGAnimal* Animal)
{
	const FOWGAnimalRow* Row = Animal->GetRow();
	constexpr double Range = 6000.0;
	if (Row->Category == EOWGAnimalCategory::Boss)
	{
		for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
		{
			if (It->GetPawn() && FVector::Dist(It->GetPawn()->GetActorLocation(), Animal->GetActorLocation()) < Range)
			{
				ShowStoryText(*It, TEXT("BossWin"), Animal->GetType(), 0);
			}
		}
	}
	else if (Row->bHuman)
	{
		AddProgress(Hunter, EOWGQuestType::Discover, TEXT("Remnant"), 1);
		const FOWGTextRow* Text = FMath::FRand() * 100.f < OWGSettings::Get(TEXT("LucidChance")) ? PickText(TEXT("RemnantLucid"), Animal->GetType()) : nullptr;
		if (Text)
		{
			Hunter->ClientShowText(TEXT("Ein lichter Moment"), Text->Text, FName());
		}
	}
	else if (Row->bPack)
	{
		// Faellt einer, verlieren die anderen manchmal den Mut. Faellt das Alphatier, fliehen alle.
		const bool bLeader = Animal->GetFactors().bLeads;
		for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
		{
			if (*It != Animal && It->GetType() == Animal->GetType() && !It->IsTamed() && FVector::Dist(It->GetActorLocation(), Animal->GetActorLocation()) < (bLeader ? 6000.0 : 2500.0) && (bLeader || FMath::RandBool()))
			{
				It->Scare(bLeader ? 60.0 : 20.0);
			}
		}
	}
}

void AOWGGameMode::TickMutter()
{
	constexpr double Earshot = 2500.0;
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		if (!It->GetRow()->bHuman || !It->IsUnaware() || FMath::FRand() > 0.08f)
		{
			continue;
		}
		if (const FOWGTextRow* Text = PickText(TEXT("RemnantMutter"), It->GetType()))
		{
			NotifyNearby(It->GetActorLocation(), Earshot, Text->Text);
		}
	}
}

// ---------------------------------------------------------------- Prunkbau und neue Aera

void AOWGGameMode::CompleteMonument(AOWGPlayerController* Player)
{
	AOWGGameState* State = GetWorldState();
	const FName Epoch = Player->ActiveCharacter->Summary.Epoch;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet())
		{
			ShowStoryText(*It, TEXT("Monument"), Epoch, 0);
		}
	}
	if (State->Era > 0)
	{
		return;
	}
	State->Era = 1;
	Database.SaveEra(State->Era);
	SpawnResourceNodes(State->Era); // Im Oedland waechst wieder etwas.
}

// ---------------------------------------------------------------- Rezeptrollen und Brieftauben

void AOWGGameMode::WriteRecipe(AOWGPlayerController* Player, FName RecipeId, bool bBook)
{
	constexpr double Range = 600.0;
	AOWGCharacter* Character = GetActingCharacter(Player);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGRecipeRow* Recipe = Data.Find<FOWGRecipeRow>(Data.Recipes, RecipeId);
	if (!Character || !Recipe || !Player->KnowsRecipe(RecipeId, *Recipe))
	{
		return;
	}
	if (Recipe->Epoch.IsNone())
	{
		Player->ClientNotify(TEXT("Das kann ohnehin jedes Volk. Schreib lieber auf, was nur deines weiß."));
		return;
	}
	if (!IsBuildingNear(Character->GetActorLocation(), Range, [](const AOWGBuilding& Building) { return Building.GetRecord().Type == TEXT("WritingDesk"); }))
	{
		Player->ClientNotify(TEXT("Zum Schreiben brauchst du ein Schreibpult in der Nähe."));
		return;
	}
	UOWGInventoryComponent* Inventory = Character->GetInventory();
	const bool bWritten = bBook ? Inventory->Exchange({ { TEXT("Paper"), 5 }, { TEXT("Ink"), 2 }, { TEXT("Leather"), 1 } }, TEXT("RecipeBook"), 1)
		: Inventory->Exchange({ { TEXT("Paper"), 1 }, { TEXT("Ink"), 1 } }, TEXT("RecipeScroll"), 1);
	if (!bWritten)
	{
		Player->ClientNotify(bBook ? TEXT("Ein Buch braucht 5 Papier, 2 Tinte, 1 Leder und einen freien Platz.") : TEXT("Dafür brauchst du 1 Papier, 1 Tinte und einen freien Platz."));
		return;
	}
	Inventory->GetMutableStacks().Last().Note = RecipeId;
	Player->ClientNotify(FString::Printf(TEXT("Aufgeschrieben: %s"), *Data.Find<FOWGItemRow>(Data.Items, Recipe->Output)->DisplayName));
	SavePlayer(Player);
}

void AOWGGameMode::ReadScroll(AOWGPlayerController* Player, AOWGCharacter* Character, FName Item)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	TArray<FOWGItemStack>& Stacks = Character->GetInventory()->GetMutableStacks();
	FOWGCharacterRecord& Record = Player->ActiveCharacter.GetValue();
	for (int32 Index = 0; Index < Stacks.Num(); ++Index)
	{
		const FName Id = Stacks[Index].Note;
		const FOWGRecipeRow* Recipe = Stacks[Index].Item == Item ? Data.Find<FOWGRecipeRow>(Data.Recipes, Id) : nullptr;
		if (!Recipe || Player->KnowsRecipe(Id, *Recipe))
		{
			continue;
		}
		if (Recipe->Stage > Record.Summary.Stage)
		{
			Player->ClientNotify(TEXT("Die Zeichen kannst du lesen, aber noch nicht begreifen. Dafür fehlt dir der Rang."));
			return;
		}
		const bool bScroll = Item == TEXT("RecipeScroll"); // Ein Buch bleibt fuer den Naechsten.
		if (bScroll)
		{
			Stacks.RemoveAt(Index);
		}
		Record.LearnedRecipes.Add(Id);
		Player->ClientNotify(FString::Printf(TEXT("Gelernt: %s.%s"), *Data.Find<FOWGItemRow>(Data.Items, Recipe->Output)->DisplayName, bScroll ? TEXT(" Das brüchige Blatt zerfällt.") : TEXT("")));
		AddProgress(Player, EOWGQuestType::Exchange, FName(), FMath::RoundToInt32(OWGSettings::Get(TEXT("ExchangePerRecipe"))));
		SavePlayer(Player);
		return;
	}
	Player->ClientNotify(TEXT("Was hier steht, weißt du schon."));
}

bool AOWGGameMode::SendPigeon(AOWGPlayerController* Player, const FString& Text)
{
	AOWGCharacter* Character = GetActingCharacter(Player);
	FString Name;
	FString Message;
	if (!Character || !Text.StartsWith(TEXT("@")) || !Text.Mid(1).Split(TEXT(" "), &Name, &Message) || Message.IsEmpty())
	{
		Player->ClientNotify(TEXT("Brieftaube: @Name Nachricht"));
		return false;
	}
	const FGuid& Self = Player->ActiveCharacter->Summary.Id;
	bool bPigeon = false;
	for (TActorIterator<AOWGAnimal> It(GetWorld()); It; ++It)
	{
		bPigeon |= It->GetType() == TEXT("Pigeon") && It->IsTamed() && AreFriends(Self, It->OwnerCharacter);
	}
	const bool bLoft = Buildings.ContainsByPredicate([&](const AOWGBuilding* Building)
	{
		return Building->GetRecord().Type == TEXT("PigeonLoft") && AreFriends(Self, Building->GetRecord().Owner);
	});
	if (!bPigeon || !bLoft || Character->GetInventory()->CountItem(TEXT("PigeonCage")) <= 0)
	{
		Player->ClientNotify(TEXT("Dafür brauchst du eine zahme Felsentaube, einen Taubenschlag und einen Brieftauben-Käfig im Gepäck."));
		return false;
	}
	TArray<FOWGCharacterSummary> Characters;
	Database.LoadAllCharacters(Characters);
	const FOWGCharacterSummary* Receiver = Characters.FindByPredicate([&](const FOWGCharacterSummary& Entry) { return Entry.Name.Equals(Name, ESearchCase::IgnoreCase); });
	if (!Receiver)
	{
		Player->ClientNotify(FString::Printf(TEXT("Niemand auf dieser Welt heißt %s."), *Name));
		return false;
	}
	if (!Character->GetInventory()->RemoveItems({ { TEXT("Paper"), 1 }, { TEXT("Ink"), 1 } }))
	{
		Player->ClientNotify(TEXT("Dafür brauchst du 1 Papier und 1 Tinte."));
		return false;
	}
	const FGuid ReceiverId = Receiver->Id;
	const FString Letter = FString::Printf(TEXT("Brieftaube von %s: %s"), *Player->ActiveCharacter->Summary.Name, *Message);
	FTimerHandle Flight;
	GetWorldTimerManager().SetTimer(Flight, FTimerDelegate::CreateWeakLambda(this, [this, ReceiverId, Letter]
	{
		if (AOWGPlayerController* Reader = FindPlayer(ReceiverId))
		{
			Reader->ClientShowText(TEXT("Eine Taube landet"), Letter, FName());
			return;
		}
		Database.AddEvent(ReceiverId, FDateTime::UtcNow().ToUnixTimestamp(), Letter);
	}), FMath::Max(1.f, OWGSettings::Get(TEXT("PigeonSeconds"))), /*bLoop*/ false);
	Player->ClientNotify(FString::Printf(TEXT("Die Taube fliegt zu %s. Hoffe, dass kein Falke schneller ist."), *Receiver->Name));
	SavePlayer(Player);
	return true;
}
