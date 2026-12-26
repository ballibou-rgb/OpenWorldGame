// Rollen, Strafen und das Trennen von Spielern. Plan: Docs/KEYS.md
#include "OWGGameMode.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "OWGDataSubsystem.h"
#include "OWGLog.h"
#include "OWGPlayerController.h"
#include "OWGPlayerState.h"
#include "OWGServerConfig.h"
#include "OWGStaff.h"

namespace
{
	constexpr int32 MaxReasonLength = 200;
	constexpr int32 MinReasonLength = 3;
	/** Laenger gilt als Tippfehler. */
	constexpr int32 MaxPenaltyMinutes = 10 * 365 * 24 * 60;
	constexpr int32 MaxListedPlayers = 200;
	constexpr int32 LogLines = 40;

	int64 GetUnixNow()
	{
		return FDateTime::UtcNow().ToUnixTimestamp();
	}

	int32 GetModMaxMinutes()
	{
		return FMath::RoundToInt32(OWGSettings::Get(TEXT("ModMaxTimeoutHours")) * 60.f);
	}

	/** "bis 02.01.2027 18:30" oder "dauerhaft" */
	FString DescribeEnd(int64 EndsAt)
	{
		return EndsAt > 0 ? TEXT("bis ") + OWGStaff::FormatTime(EndsAt) : FString(TEXT("dauerhaft"));
	}

	/** Eine Kontonummer je Zeile. Laesst sich die Datei gerade nicht lesen, gilt weiter der alte Stand. */
	void ReadAccounts(const FString& Path, TSet<FString>& Out)
	{
		FString Text;
		if (IFileManager::Get().FileExists(*Path) && !FFileHelper::LoadFileToString(Text, *Path))
		{
			return;
		}
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		Out.Reset();
		for (const FString& Line : Lines)
		{
			const FString Account = OWGStaff::ParseAccount(Line);
			if (!Account.IsEmpty())
			{
				Out.Add(Account);
			}
		}
	}
}

void AOWGGameMode::ReadStaffFiles()
{
	const UOWGServerConfig* ServerConfig = GetDefault<UOWGServerConfig>();
	ReadAccounts(ServerConfig->GetOperatorsPath(), Operators);
	ReadAccounts(ServerConfig->GetOwnersPath(), Owners);
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (!It->Account.IsEmpty())
		{
			It->StaffRole = GetStaffRole(It->Account);
		}
	}
}

EOWGStaffRole AOWGGameMode::GetStaffRole(const FString& Account) const
{
	const EOWGStaffRole Central = EOWGStaffRole(CentralRoles.FindRef(Account));
	if (Central != EOWGStaffRole::None)
	{
		return Central;
	}
	const FString Digits = Account.Left(OWGStaff::AccountDigits);
	if (Operators.Contains(Digits))
	{
		return EOWGStaffRole::Operator;
	}
	if (Owners.Contains(Digits))
	{
		return EOWGStaffRole::Owner;
	}
	const int32* Role = StaffRoles.Find(Account);
	return Role ? EOWGStaffRole(FMath::Clamp(*Role, 0, int32(EOWGStaffRole::Admin))) : EOWGStaffRole::None;
}

bool AOWGGameMode::AdmitPlayer(AOWGPlayerController* Player, const FString& Account)
{
	const EOWGStaffRole Role = GetStaffRole(Account);
	FOWGPenaltyRecord Penalty;
	// Der Betreiber kommt immer herein.
	if (Role != EOWGStaffRole::Operator && Database.FindPenalty(Account, EOWGPenalty::Ban, GetUnixNow(), Penalty))
	{
		Disconnect(Player, FString::Printf(TEXT("Du bist auf diesem Server gesperrt: %s. Grund: %s"), *DescribeEnd(Penalty.EndsAt), *Penalty.Reason));
		return false;
	}

	// Meldet sich jemand ein zweites Mal an, gilt die neue Verbindung. So sperrt auch ein Absturz niemanden aus.
	TArray<AOWGPlayerController*> Replaced;
	int32 Guests = 0;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->Account == Account)
		{
			Replaced.Add(*It);
		}
		else if (!It->Account.IsEmpty() && It->StaffRole == EOWGStaffRole::None)
		{
			++Guests;
		}
	}
	// Mitarbeiter belegen keinen Platz und kommen auch bei vollem Server herein.
	if (Role == EOWGStaffRole::None && Guests >= GetDefault<UOWGServerConfig>()->MaxPlayers)
	{
		Disconnect(Player, TEXT("Der Server ist voll."));
		return false;
	}
	for (AOWGPlayerController* Old : Replaced)
	{
		Disconnect(Old, TEXT("Dein Konto hat sich an anderer Stelle angemeldet."));
	}

	Player->Account = Account;
	Player->AccountNumber = OWGStaff::FormatAccount(Account);
	Player->StaffRole = Role;
	Player->MutedUntil = 0;
	if (Database.FindPenalty(Account, EOWGPenalty::Mute, GetUnixNow(), Penalty))
	{
		Player->MutedUntil = Penalty.EndsAt > 0 ? Penalty.EndsAt : MAX_int64;
	}
	return true;
}

void AOWGGameMode::Disconnect(AOWGPlayerController* Player, const FString& Reason)
{
	// So lange hat die Meldung Zeit, beim Client anzukommen. Er trennt normalerweise schon vorher selbst.
	constexpr float GraceSeconds = 2.f;
	Player->ClientDisconnect(Reason);
	if (Player->ActiveCharacter.IsSet())
	{
		EndTrade(Player, TEXT("Der andere Spieler ist weg."));
		// Speichert und entfernt die Figur sofort. Eine neue Verbindung laedt danach den aktuellen Stand.
		Player->PawnLeavingGame();
		Player->ActiveCharacter.Reset();
		if (AOWGPlayerState* State = Player->GetPlayerState<AOWGPlayerState>())
		{
			State->CharacterName.Reset();
			State->CharacterId = FGuid();
			State->GroupId = FGuid();
		}
	}
	Player->Account.Reset();
	Player->CentralSession.Reset();
	Player->StaffRole = EOWGStaffRole::None;
	Player->bRejected = true;
	Player->SetLifeSpan(GraceSeconds);
}

void AOWGGameMode::CheckLogin(TWeakObjectPtr<AOWGPlayerController> Player)
{
	if (Player.IsValid() && Player->Account.IsEmpty() && !Player->bRejected)
	{
		Disconnect(Player.Get(), TEXT("Die Anmeldung hat zu lange gedauert."));
	}
}

bool AOWGGameMode::IsMuted(AOWGPlayerController* Player) const
{
	if (Player->MutedUntil <= GetUnixNow())
	{
		return false;
	}
	Player->ClientNotify(FString::Printf(TEXT("Du bist stummgeschaltet: %s"),
		*DescribeEnd(Player->MutedUntil == MAX_int64 ? 0 : Player->MutedUntil)));
	return true;
}

bool AOWGGameMode::CanStaffAct(AOWGPlayerController* Player) const
{
	constexpr double ActionInterval = 0.25;
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Database.IsOpen() || Player->StaffRole < EOWGStaffRole::Moderator || Now < Player->NextStaffTime)
	{
		return false;
	}
	Player->NextStaffTime = Now + ActionInterval;
	return true;
}

void AOWGGameMode::LogStaff(const AOWGPlayerController* Player, const FString& Message)
{
	const FString Line = FString::Printf(TEXT("%s (%s): %s"),
		Player->ActiveCharacter.IsSet() ? *Player->ActiveCharacter->Summary.Name : TEXT("?"), OWGStaff::GetRoleName(Player->StaffRole), *Message);
	UE_LOG(LogOWG, Display, TEXT("Moderation: %s"), *Line);
	Database.AddStaffLog(GetUnixNow(), Line);
	AddAgentEvent(TEXT("moderation"), Line);
}

void AOWGGameMode::Punish(AOWGPlayerController* Player, const FString& Name, EOWGPenalty Kind, int32 Minutes, const FString& Reason)
{
	FOWGAccountEntry Target;
	if (!CanStaffAct(Player) || Kind > EOWGPenalty::Ban)
	{
		return;
	}
	if (!Database.FindAccount(Name, Target))
	{
		Player->ClientNotify(TEXT("Diesen Spieler gibt es nicht."));
		return;
	}
	if (Minutes > MaxPenaltyMinutes || !OWGStaff::CanPunish(Player->StaffRole, GetStaffRole(Target.Account), Kind, Minutes, GetModMaxMinutes()))
	{
		Player->ClientNotify(TEXT("Das darfst du bei diesem Spieler nicht."));
		return;
	}
	const FString CleanReason = CleanText(Reason, MaxReasonLength);
	if (CleanReason.Len() < MinReasonLength)
	{
		Player->ClientNotify(TEXT("Bitte einen Grund angeben."));
		return;
	}

	AOWGPlayerController* Online = nullptr;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->Account == Target.Account)
		{
			Online = *It;
		}
	}
	if (Kind == EOWGPenalty::Kick && !Online)
	{
		Player->ClientNotify(TEXT("Der Spieler ist nicht online."));
		return;
	}

	FOWGPenaltyRecord Record;
	Record.Account = Target.Account;
	Record.Kind = Kind;
	Record.Reason = CleanReason;
	Record.CreatedAt = GetUnixNow();
	const bool bLasting = Kind == EOWGPenalty::Mute || Kind == EOWGPenalty::Ban;
	Record.EndsAt = bLasting && Minutes > 0 ? Record.CreatedAt + int64(Minutes) * 60 : 0;
	// Sperrt der Betreiber, gilt das ueberall. Dann merkt es sich die Zentrale und nicht diese Welt.
	const bool bGlobal = bTicketLogin && Kind == EOWGPenalty::Ban && Player->StaffRole == EOWGStaffRole::Operator;
	if (bGlobal)
	{
		const TSharedPtr<FJsonObject> Event = AddAgentEvent(TEXT("ban"), FString::Printf(TEXT("%s überall gesperrt"), *Target.Name));
		Event->SetStringField(TEXT("account"), Target.Account);
		Event->SetStringField(TEXT("issuer"), Player->Account);
		Event->SetNumberField(TEXT("minutes"), Minutes);
		Event->SetStringField(TEXT("reason"), CleanReason);
		GlobalBans.Add(Target.Account);
	}
	else if (!Database.AddPenalty(Record))
	{
		Player->ClientNotify(TEXT("Das ließ sich nicht speichern."));
		return;
	}

	const FString End = DescribeEnd(Record.EndsAt);
	switch (Kind)
	{
	case EOWGPenalty::Warning:
		LogStaff(Player, FString::Printf(TEXT("%s verwarnt. Grund: %s"), *Target.Name, *CleanReason));
		if (Online && Online->ActiveCharacter.IsSet())
		{
			Online->ClientShowEvents({ TEXT("Verwarnung: ") + CleanReason });
		}
		else
		{
			Database.AddEvent(Target.CharacterId, Record.CreatedAt, TEXT("Verwarnung: ") + CleanReason);
		}
		break;
	case EOWGPenalty::Mute:
		LogStaff(Player, FString::Printf(TEXT("%s stumm %s. Grund: %s"), *Target.Name, *End, *CleanReason));
		if (Online)
		{
			// Eine laengere Strafe, die schon laeuft, bleibt bestehen.
			Online->MutedUntil = FMath::Max(Online->MutedUntil, Record.EndsAt > 0 ? Record.EndsAt : MAX_int64);
			Online->ClientNotify(FString::Printf(TEXT("Du bist stummgeschaltet: %s. Grund: %s"), *End, *CleanReason));
		}
		break;
	case EOWGPenalty::Kick:
		LogStaff(Player, FString::Printf(TEXT("%s rausgeworfen. Grund: %s"), *Target.Name, *CleanReason));
		Disconnect(Online, TEXT("Du wurdest vom Server geworfen. Grund: ") + CleanReason);
		break;
	case EOWGPenalty::Ban:
		LogStaff(Player, FString::Printf(TEXT("%s %sgesperrt %s. Grund: %s"), *Target.Name, bGlobal ? TEXT("überall ") : TEXT(""), *End, *CleanReason));
		if (Online)
		{
			Disconnect(Online, FString::Printf(TEXT("Du bist %s gesperrt: %s. Grund: %s"), bGlobal ? TEXT("auf allen Servern") : TEXT("auf diesem Server"), *End, *CleanReason));
		}
		break;
	}
	SendStaffView(Player);
}

void AOWGGameMode::LiftPenalty(AOWGPlayerController* Player, const FString& Name, EOWGPenalty Kind)
{
	FOWGAccountEntry Target;
	if (!CanStaffAct(Player) || (Kind != EOWGPenalty::Mute && Kind != EOWGPenalty::Ban) || !Database.FindAccount(Name, Target))
	{
		return;
	}
	if (!OWGStaff::CanLift(Player->StaffRole, GetStaffRole(Target.Account), Kind))
	{
		Player->ClientNotify(TEXT("Das darfst du bei diesem Spieler nicht."));
		return;
	}
	if (bTicketLogin && Kind == EOWGPenalty::Ban && GlobalBans.Contains(Target.Account))
	{
		if (Player->StaffRole != EOWGStaffRole::Operator)
		{
			Player->ClientNotify(TEXT("Diese Sperre gilt überall und kommt vom Betreiber."));
			return;
		}
		const TSharedPtr<FJsonObject> Event = AddAgentEvent(TEXT("unban"), FString::Printf(TEXT("%s überall freigegeben"), *Target.Name));
		Event->SetStringField(TEXT("account"), Target.Account);
		Event->SetStringField(TEXT("issuer"), Player->Account);
		GlobalBans.Remove(Target.Account);
	}
	if (!Database.LiftPenalties(Target.Account, Kind, GetUnixNow()))
	{
		Player->ClientNotify(TEXT("Das ließ sich nicht speichern."));
		return;
	}
	LogStaff(Player, FString::Printf(TEXT("%s: %s aufgehoben"), *Target.Name, Kind == EOWGPenalty::Mute ? TEXT("Stummschaltung") : TEXT("Sperre")));
	if (Kind == EOWGPenalty::Mute)
	{
		for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
		{
			if (It->Account == Target.Account)
			{
				It->MutedUntil = 0;
				It->ClientNotify(TEXT("Du darfst wieder schreiben."));
			}
		}
	}
	SendStaffView(Player);
}

void AOWGGameMode::SetStaffRole(AOWGPlayerController* Player, const FString& Name, EOWGStaffRole Role)
{
	FOWGAccountEntry Target;
	if (!CanStaffAct(Player) || !Database.FindAccount(Name, Target))
	{
		return;
	}
	if (!OWGStaff::CanSetRole(Player->StaffRole, GetStaffRole(Target.Account), Role))
	{
		Player->ClientNotify(TEXT("Diese Rolle darfst du nicht vergeben."));
		return;
	}
	if (!Database.SaveStaffRole(Target.Account, int32(Role)))
	{
		Player->ClientNotify(TEXT("Das ließ sich nicht speichern."));
		return;
	}
	StaffRoles.Add(Target.Account, int32(Role));
	LogStaff(Player, FString::Printf(TEXT("%s ist jetzt %s"), *Target.Name, OWGStaff::GetRoleName(Role)));
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->Account == Target.Account)
		{
			It->StaffRole = GetStaffRole(Target.Account);
			It->ClientNotify(FString::Printf(TEXT("Du bist jetzt %s."), OWGStaff::GetRoleName(Role)));
		}
	}
	SendStaffView(Player);
}

void AOWGGameMode::SetServerMessage(AOWGPlayerController* Player, const FString& Text)
{
	constexpr int32 MaxMessageLength = 500;
	if (!CanStaffAct(Player))
	{
		return;
	}
	const FString Clean = CleanText(Text, MaxMessageLength);
	// Dieselbe Datei wie Scripts/nachricht.sh, damit beide Wege denselben Stand zeigen
	if (!FFileHelper::SaveStringToFile(Clean, *GetDefault<UOWGServerConfig>()->GetMessagePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Player->ClientNotify(TEXT("Das ließ sich nicht speichern."));
		return;
	}
	ReadServerMessage();
	LogStaff(Player, Clean.IsEmpty() ? FString(TEXT("Nachricht an alle entfernt")) : TEXT("Nachricht an alle: ") + Clean);
	SendStaffView(Player);
}

void AOWGGameMode::SendStaffView(AOWGPlayerController* Player)
{
	if (!Database.IsOpen() || Player->StaffRole < EOWGStaffRole::Moderator)
	{
		return;
	}
	const int64 Now = GetUnixNow();
	TArray<FOWGAccountEntry> Accounts;
	TArray<FOWGPenaltyRecord> Penalties;
	TArray<TPair<int64, FString>> Log;
	if (!Database.LoadAccounts(Accounts) || !Database.LoadCurrentPenalties(Now, Penalties) || !Database.LoadStaffLog(LogLines, Log))
	{
		return;
	}
	TSet<FGuid> Online;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (It->ActiveCharacter.IsSet())
		{
			Online.Add(It->ActiveCharacter->Summary.Id);
		}
	}
	TMap<FString, FOWGStaffEntry> States;
	for (const FOWGPenaltyRecord& Penalty : Penalties)
	{
		FOWGStaffEntry& State = States.FindOrAdd(Penalty.Account);
		int64& Until = Penalty.Kind == EOWGPenalty::Mute ? State.MutedUntil : State.BannedUntil;
		if (Penalty.Kind == EOWGPenalty::Warning)
		{
			++State.Warnings;
		}
		else if (Penalty.Kind == EOWGPenalty::Mute || Penalty.Kind == EOWGPenalty::Ban)
		{
			// -1 = dauerhaft, das schlaegt jede Frist.
			Until = Until < 0 || Penalty.EndsAt == 0 ? -1 : FMath::Max(Until, Penalty.EndsAt);
		}
	}

	FOWGStaffView View;
	// Erst wer online ist, dann der Rest, beides nach Namen
	for (const bool bOnline : { true, false })
	{
		for (const FOWGAccountEntry& Account : Accounts)
		{
			if (Online.Contains(Account.CharacterId) != bOnline || View.Entries.Num() >= MaxListedPlayers)
			{
				continue;
			}
			FOWGStaffEntry Entry = States.FindRef(Account.Account);
			Entry.Name = Account.Name;
			Entry.bOnline = bOnline;
			Entry.Role = GetStaffRole(Account.Account);
			if (Entry.BannedUntil == 0 && GlobalBans.Contains(Account.Account))
			{
				Entry.BannedUntil = -1; // Das genaue Ende kennt nur die Zentrale.
			}
			View.Entries.Add(Entry);
		}
	}
	for (const TPair<int64, FString>& Line : Log)
	{
		View.Log.Add(OWGStaff::FormatTime(Line.Key) + TEXT("  ") + Line.Value);
	}
	Player->ClientShowStaff(View);
}
