#include "OWGGameMode.h"

#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGInventoryComponent.h"
#include "OWGPlayerController.h"
#include "OWGPlayerState.h"
#include "OWGVitalsComponent.h"

// ---------------------------------------------------------------- Fertigkeiten

float AOWGGameMode::GetSkillBonus(const AOWGPlayerController* Player, FName Skill) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGSkillRow* Row = Data.Find<FOWGSkillRow>(Data.Skills, Skill);
	if (!Row || !Player || !Player->ActiveCharacter.IsSet())
	{
		return 0.f;
	}
	const FOWGSkill* Known = Player->ActiveCharacter->Skills.FindByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Skill; });
	return Known ? Known->Level / 100.f * Row->Bonus : 0.f;
}

void AOWGGameMode::TrainSkill(AOWGPlayerController* Player, FName Skill) const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGSkillRow* Row = Data.Find<FOWGSkillRow>(Data.Skills, Skill);
	if (!Row || !Player || !Player->ActiveCharacter.IsSet())
	{
		return;
	}
	// Berufe lernt man nicht nebenbei, siehe ChooseProfession.
	TArray<FOWGSkill>& Skills = Player->ActiveCharacter->Skills;
	FOWGSkill* Known = Skills.FindByPredicate([&](const FOWGSkill& Entry) { return Entry.Skill == Skill; });
	if (!Known && Row->bProfession)
	{
		return;
	}
	if (!Known)
	{
		Known = &Skills.AddDefaulted_GetRef();
		Known->Skill = Skill;
	}
	const int32 Before = FMath::FloorToInt32(Known->Level);
	Known->Train(Row->Gain * OWGSettings::Get(TEXT("SkillGainFactor")));
	const int32 After = FMath::FloorToInt32(Known->Level);
	if (After > Before)
	{
		// Nur ganze Stufen uebertragen. Der Rest wird mit dem Charakter gespeichert.
		SyncPlayer(Player);
		Player->ClientNotify(FString::Printf(TEXT("%s: Stufe %d"), *Row->DisplayName, After));
	}
}

void AOWGGameMode::TickMovementSkills(AOWGPlayerController* Player, AOWGCharacter* Character, bool bSwimming)
{
	constexpr double MovingSpeed = 100.0;
	const bool bMoving = Character->GetVelocity().Size2D() > MovingSpeed;
	const bool bOnFoot = !Character->SailedBoat.IsSet() && !Character->RiddenAnimal.IsSet();
	UOWGVitalsComponent* Vitals = Character->GetVitals();
	const double Rise = Character->GetVelocity().Z;
	if (bOnFoot && bMoving && !bSwimming && Rise > 60.0 && Character->GetCharacterMovement()->IsMovingOnGround())
	{
		TrainSkill(Player, TEXT("Climbing"));
	}
	if (Character->SailedBoat.IsSet() && bMoving)
	{
		TrainSkill(Player, TEXT("Seafaring"));
	}
	if (bSwimming)
	{
		// Schwimmen kostet mehr Ausdauer, als nachwaechst. Wer nicht mehr kann, ertrinkt.
		if (!Vitals->SpendStamina(OWGSettings::Get(TEXT("StaminaSwimming")) * (1.f - GetSkillBonus(Player, TEXT("Swimming")))))
		{
			Vitals->ApplyDamage(OWGSettings::Get(TEXT("DrownDamage")));
		}
		if (bMoving)
		{
			TrainSkill(Player, TEXT("Swimming"));
			TrainSkill(Player, TEXT("Endurance"));
		}
	}
	else if (Character->bSprinting && bOnFoot && bMoving)
	{
		if (Vitals->SpendStamina(OWGSettings::Get(TEXT("StaminaSprinting")) * (1.f - GetSkillBonus(Player, TEXT("Running"))) * (HasEffect(Character, TEXT("Hunter")) ? OWGSettings::Get(TEXT("HunterSprint")) : 1.f)))
		{
			TrainSkill(Player, TEXT("Running"));
			TrainSkill(Player, TEXT("Endurance"));
		}
		else
		{
			Character->bSprinting = false; // ausser Atem, erst neu druecken
			UpdateMoveSpeed(Character);
		}
	}
}

// ---------------------------------------------------------------- Handel von Hand zu Hand

AOWGGameMode::FTrade* AOWGGameMode::FindTrade(const AOWGPlayerController* Player, int32& OutSide)
{
	for (FTrade& Trade : Trades)
	{
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (Trade.Players[Side].Get() == Player)
			{
				OutSide = Side;
				return &Trade;
			}
		}
	}
	return nullptr;
}

void AOWGGameMode::RequestTrade(AOWGPlayerController* Player, AOWGPlayerState* Target)
{
	const AOWGCharacter* Character = GetActingCharacter(Player);
	if (!Character)
	{
		return;
	}
	AOWGPlayerController* Partner = FindNearbyPlayer(Character, Target);
	int32 Side = 0;
	if (!Partner)
	{
		Player->ClientNotify(TEXT("Dafür müsst ihr nah beieinander stehen."));
		return;
	}
	if (FindTrade(Player, Side) || FindTrade(Partner, Side))
	{
		Player->ClientNotify(TEXT("Einer von euch handelt gerade schon."));
		return;
	}
	Player->TradeRequest = Partner;
	if (Partner->TradeRequest.Get() != Player)
	{
		Player->ClientNotify(TEXT("Anfrage geschickt."));
		Partner->ClientNotify(FString::Printf(TEXT("%s möchte handeln. Zum Annehmen im Menü (J) bei diesem Spieler auf Handeln klicken."),
			*Player->ActiveCharacter->Summary.Name));
		return;
	}
	Player->TradeRequest = nullptr;
	Partner->TradeRequest = nullptr;
	FTrade& Trade = Trades.AddDefaulted_GetRef();
	Trade.Players[0] = Player;
	Trade.Players[1] = Partner;
	ShowTrade(Trade);
}

bool AOWGGameMode::CollectOffer(const FTrade& Trade, int32 Side, TArray<FOWGItemStack>& OutRest, TArray<FOWGItemStack>& OutOffer) const
{
	const AOWGPlayerController* Player = Trade.Players[Side].Get();
	const AOWGCharacter* Character = Player ? Player->GetPawn<AOWGCharacter>() : nullptr;
	if (!Character)
	{
		return false;
	}
	OutRest = Character->GetInventory()->GetStacks();
	OutOffer.Reset();
	for (const TPair<FName, int32>& Pair : Trade.Offers[Side])
	{
		if (!UOWGInventoryComponent::Move(OutRest, OutOffer, Pair.Key, Pair.Value))
		{
			return false;
		}
	}
	return true;
}

void AOWGGameMode::ShowTrade(const FTrade& Trade) const
{
	// Beide sehen genau die Stuecke, die sie bekaemen, samt Abnutzung.
	TArray<FOWGItemStack> Rest[2];
	TArray<FOWGItemStack> Offers[2];
	for (int32 Side = 0; Side < 2; ++Side)
	{
		CollectOffer(Trade, Side, Rest[Side], Offers[Side]);
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const int32 Other = 1 - Side;
		FOWGTradeView View;
		View.Partner = Trade.Players[Other]->ActiveCharacter->Summary.Name;
		View.Own = Rest[Side];
		View.OwnOffer = Offers[Side];
		View.PartnerOffer = Offers[Other];
		View.bOwnAccepted = Trade.bAccepted[Side];
		View.bPartnerAccepted = Trade.bAccepted[Other];
		View.Revision = Trade.Revision;
		Trade.Players[Side]->ClientShowTrade(View);
	}
}

void AOWGGameMode::ChangeOffer(AOWGPlayerController* Player, FName Item, int32 Change)
{
	int32 Side = 0;
	FTrade* Trade = FindTrade(Player, Side);
	const AOWGCharacter* Character = Trade ? Player->GetPawn<AOWGCharacter>() : nullptr;
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	if (!Character || !Data.Find<FOWGItemRow>(Data.Items, Item) || !CheckTrades())
	{
		return;
	}
	const TMap<FName, int32> OldOffer = Trade->Offers[Side];
	const int32 Held = Character->GetInventory()->CountItem(Item);
	const int32 Offered = int32(FMath::Clamp(int64(Trade->Offers[Side].FindRef(Item)) + Change, int64(0), int64(Held)));
	if (Offered > 0)
	{
		Trade->Offers[Side].Add(Item, Offered);
	}
	else
	{
		Trade->Offers[Side].Remove(Item);
	}
	TArray<FOWGItemStack> Rest;
	TArray<FOWGItemStack> Offer;
	if (!CollectOffer(*Trade, Side, Rest, Offer))
	{
		Trade->Offers[Side] = OldOffer;
		return;
	}
	// Jede Aenderung hebt beide Zusagen auf, damit niemand im letzten Moment etwas herausnimmt.
	Trade->bAccepted[0] = Trade->bAccepted[1] = false;
	++Trade->Revision;
	ShowTrade(*Trade);
}

void AOWGGameMode::AcceptTrade(AOWGPlayerController* Player, int32 Revision)
{
	int32 Side = 0;
	FTrade* Trade = CheckTrades() ? FindTrade(Player, Side) : nullptr;
	if (!Trade)
	{
		return;
	}
	if (Revision != Trade->Revision)
	{
		ShowTrade(*Trade); // Das Angebot hat sich inzwischen geaendert. Zugesagt wird nur, was man gesehen hat.
		return;
	}
	Trade->bAccepted[Side] = true;
	if (!Trade->bAccepted[1 - Side])
	{
		ShowTrade(*Trade);
		return;
	}

	// Erst auf Kopien tauschen, dann beide Inventare auf einmal ersetzen.
	TArray<FOWGItemStack> Rest[2];
	TArray<FOWGItemStack> Offers[2];
	bool bPossible = true;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		bPossible = bPossible && CollectOffer(*Trade, Index, Rest[Index], Offers[Index]);
	}
	for (int32 Index = 0; Index < 2 && bPossible; ++Index)
	{
		for (const TPair<FName, int32>& Pair : Trade->Offers[Index])
		{
			bPossible = bPossible && UOWGInventoryComponent::Move(Offers[Index], Rest[1 - Index], Pair.Key, Pair.Value);
		}
	}
	AOWGPlayerController* const Partners[2] = { Trade->Players[0].Get(), Trade->Players[1].Get() };
	if (!bPossible)
	{
		Trade->bAccepted[0] = Trade->bAccepted[1] = false;
		++Trade->Revision;
		for (AOWGPlayerController* Partner : Partners)
		{
			Partner->ClientNotify(TEXT("Der Tausch geht nicht. Einer von euch hat keinen Platz oder die Ware nicht mehr."));
		}
		ShowTrade(*Trade);
		return;
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Partners[Index]->GetPawn<AOWGCharacter>()->GetInventory()->GetMutableStacks() = Rest[Index];
	}
	// Beide gemeinsam speichern, sonst koennte ein Absturz die Ware verdoppeln.
	UpdateRecord(Partners[1]);
	SaveWith(Partners[0], [&] { return Database.SaveCharacter(Partners[1]->ActiveCharacter.GetValue()); });
	const bool bGoods = !Trade->Offers[0].IsEmpty() && !Trade->Offers[1].IsEmpty();
	const bool bForeign = Partners[0]->ActiveCharacter->Summary.Epoch != Partners[1]->ActiveCharacter->Summary.Epoch;
	for (int32 Index = 0; Index < 2 && bGoods; ++Index)
	{
		TrainSkill(Partners[Index], TEXT("Trading"));
		if (bForeign)
		{
			AddExperience(Partners[Index], FMath::RoundToInt32(OWGSettings::Get(TEXT("XpForeignTrade")) * (1.f + GetSkillBonus(Partners[Index], TEXT("Trading")))));
		}
	}
	EndTrade(Partners[0], TEXT("Handel abgeschlossen."));
}

void AOWGGameMode::EndTrade(const AOWGPlayerController* Player, const FString& Message)
{
	for (int32 Index = Trades.Num() - 1; Index >= 0; --Index)
	{
		const FTrade Trade = Trades[Index];
		if (Trade.Players[0].Get() != Player && Trade.Players[1].Get() != Player)
		{
			continue;
		}
		Trades.RemoveAt(Index);
		for (const TWeakObjectPtr<AOWGPlayerController>& Partner : Trade.Players)
		{
			if (Partner.IsValid())
			{
				Partner->ClientCloseTrade();
				Partner->ClientNotify(Message);
			}
		}
	}
}

bool AOWGGameMode::CheckTrades()
{
	constexpr double Range = 800.0;
	bool bAllValid = true;
	for (int32 Index = Trades.Num() - 1; Index >= 0; --Index)
	{
		const AOWGPlayerController* First = Trades[Index].Players[0].Get();
		const AOWGPlayerController* Second = Trades[Index].Players[1].Get();
		const APawn* FirstPawn = First && First->ActiveCharacter.IsSet() ? First->GetPawn() : nullptr;
		const APawn* SecondPawn = Second && Second->ActiveCharacter.IsSet() ? Second->GetPawn() : nullptr;
		if (!FirstPawn || !SecondPawn || FVector::Dist(FirstPawn->GetActorLocation(), SecondPawn->GetActorLocation()) > Range)
		{
			EndTrade(First ? First : Second, TEXT("Handel abgebrochen, ihr steht zu weit auseinander."));
			bAllValid = false;
		}
	}
	return bAllValid;
}
