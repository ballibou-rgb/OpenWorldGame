// Verbindung zum Agent auf demselben Rechner: Anmeldung mit Eintrittskarte, Meldungen, Rauswuerfe. Plan: Docs/ZENTRALE.md
#include "OWGGameMode.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/PlatformMisc.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OWGGameState.h"
#include "OWGLog.h"
#include "OWGPlayerController.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

namespace
{
	constexpr float StatusSeconds = 3.f;
	constexpr int32 MaxQueuedEvents = 1000;

	/** Antwort des Agents oder nullptr */
	TSharedPtr<FJsonObject> ReadAnswer(const FHttpResponsePtr& Response, bool bConnected)
	{
		TSharedPtr<FJsonObject> Answer;
		if (bConnected && Response.IsValid() && Response->GetResponseCode() == 200)
		{
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
			if (!FJsonSerializer::Deserialize(Reader, Answer))
			{
				Answer.Reset();
			}
		}
		return Answer;
	}
}

bool AOWGGameMode::PrepareLogin(FString& OutError)
{
	AgentUrl = FPlatformMisc::GetEnvironmentVariable(TEXT("OWG_AGENT_URL"));
	AgentToken = FPlatformMisc::GetEnvironmentVariable(TEXT("OWG_AGENT_TOKEN"));
	bTicketLogin = FPlatformMisc::GetEnvironmentVariable(TEXT("OWG_LOGIN")) == TEXT("ticket");
	if (bTicketLogin)
	{
		if (AgentUrl.IsEmpty() || AgentToken.IsEmpty())
		{
			OutError = TEXT("OWG_LOGIN=ticket braucht OWG_AGENT_URL und OWG_AGENT_TOKEN");
			return false;
		}
		return true;
	}
	// Ohne Pruefung nur, wenn es ausdruecklich so gewollt ist. Ein vergessener Schalter darf keinen offenen Server ergeben.
	if (!FParse::Param(FCommandLine::Get(), TEXT("OWGDev")))
	{
		OutError = TEXT("Ohne Zentrale startet der Server nur im Entwicklermodus: -OWGDev");
		return false;
	}
	UE_LOG(LogOWG, Warning, TEXT("ENTWICKLERMODUS: Es wird kein Key geprueft, jeder kommt herein. Nicht fuer oeffentliche Server."));
	return true;
}

void AOWGGameMode::StartAgentLink()
{
	if (AgentUrl.IsEmpty())
	{
		return;
	}
	AddAgentEvent(TEXT("bereit"), TEXT("Welt bereit"));
	GetWorldTimerManager().SetTimer(AgentTimer, this, &AOWGGameMode::SendAgentStatus, StatusSeconds, /*bLoop*/ true);
	SendAgentStatus();
}

TSharedRef<IHttpRequest, ESPMode::ThreadSafe> AOWGGameMode::MakeAgentRequest(const FString& Path, const TSharedRef<FJsonObject>& Data) const
{
	FString Body;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Data, Writer);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(AgentUrl + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AgentToken);
	Request->SetTimeout(15.f);
	Request->SetContentAsString(Body);
	return Request;
}

TSharedPtr<FJsonObject> AOWGGameMode::AddAgentEvent(const FString& Kind, const FString& Text)
{
	const TSharedPtr<FJsonObject> Event = MakeShared<FJsonObject>();
	Event->SetStringField(TEXT("kind"), Kind);
	Event->SetStringField(TEXT("text"), Text);
	if (!AgentUrl.IsEmpty())
	{
		AgentEvents.Add(Event);
		if (AgentEvents.Num() > MaxQueuedEvents)
		{
			AgentEvents.RemoveAt(0);
		}
	}
	return Event;
}

void AOWGGameMode::JoinWithTicket(AOWGPlayerController* Player, const FString& Ticket)
{
	constexpr int32 MaxTicketLength = 500;
	if (Player->bLoginPending || Ticket.IsEmpty() || Ticket.Len() > MaxTicketLength)
	{
		if (!Player->bLoginPending)
		{
			Disconnect(Player, TEXT("Für diesen Server brauchst du einen gültigen Key."));
		}
		return;
	}
	Player->bLoginPending = true;
	const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("ticket"), Ticket);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = MakeAgentRequest(TEXT("/game/join"), Data);
	Request->OnProcessRequestComplete().BindUObject(this, &AOWGGameMode::HandleJoinAnswer, TWeakObjectPtr<AOWGPlayerController>(Player));
	Request->ProcessRequest();
}

void AOWGGameMode::HandleJoinAnswer(FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected, TWeakObjectPtr<AOWGPlayerController> Player)
{
	// Ist der Spieler schon wieder weg, laeuft seine Sitzung bei der Zentrale von selbst ab.
	if (!Player.IsValid() || Player->bRejected || !Database.IsOpen())
	{
		return;
	}
	Player->bLoginPending = false;
	const TSharedPtr<FJsonObject> Answer = ReadAnswer(Response, bConnected);
	bool bAccepted = false;
	FString Account;
	FString Session;
	if (!Answer.IsValid() || !Answer->TryGetBoolField(TEXT("ok"), bAccepted) || !bAccepted
		|| !Answer->TryGetStringField(TEXT("account"), Account) || !Answer->TryGetStringField(TEXT("session"), Session) || Account.IsEmpty() || Session.IsEmpty())
	{
		FString Reason = TEXT("Die Anmeldung ist gerade nicht erreichbar. Bitte versuche es gleich noch einmal.");
		if (Answer.IsValid())
		{
			Answer->TryGetStringField(TEXT("reason"), Reason);
		}
		Disconnect(Player.Get(), Reason);
		return;
	}
	FString Role;
	Answer->TryGetStringField(TEXT("role"), Role);
	CentralRoles.Add(Account, int32(Role == TEXT("operator") ? EOWGStaffRole::Operator : Role == TEXT("owner") ? EOWGStaffRole::Owner : EOWGStaffRole::None));
	if (AdmitPlayer(Player.Get(), Account))
	{
		Player->CentralSession = Session;
		SendCharacters(Player.Get());
	}
}

void AOWGGameMode::SendAgentStatus()
{
	if (bAgentBusy)
	{
		return;
	}
	bAgentBusy = true;
	const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Players;
	for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
	{
		if (!It->Account.IsEmpty() && !It->CentralSession.IsEmpty())
		{
			const TSharedPtr<FJsonObject> Entry = MakeShared<FJsonObject>();
			Entry->SetStringField(TEXT("account"), It->Account);
			Entry->SetStringField(TEXT("session"), It->CentralSession);
			Players.Add(MakeShared<FJsonValueObject>(Entry));
		}
	}
	TArray<TSharedPtr<FJsonValue>> Events;
	for (const TSharedPtr<FJsonObject>& Event : AgentEvents)
	{
		Events.Add(MakeShared<FJsonValueObject>(Event));
	}
	SentEvents = AgentEvents.Num();
	Data->SetArrayField(TEXT("players"), Players);
	Data->SetArrayField(TEXT("events"), Events);
	Data->SetNumberField(TEXT("ticks"), GetWorldState()->ServerTicks);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = MakeAgentRequest(TEXT("/game/status"), Data);
	Request->OnProcessRequestComplete().BindUObject(this, &AOWGGameMode::HandleStatusAnswer);
	Request->ProcessRequest();
}

void AOWGGameMode::HandleStatusAnswer(FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
{
	bAgentBusy = false;
	const TSharedPtr<FJsonObject> Answer = ReadAnswer(Response, bConnected);
	if (!Answer.IsValid())
	{
		return; // Die Meldungen bleiben stehen und gehen beim naechsten Mal mit.
	}
	AgentEvents.RemoveAt(0, FMath::Min(SentEvents, AgentEvents.Num()));

	const TArray<TSharedPtr<FJsonValue>>* Bans = nullptr;
	if (Answer->TryGetArrayField(TEXT("bans"), Bans))
	{
		GlobalBans.Reset();
		for (const TSharedPtr<FJsonValue>& Ban : *Bans)
		{
			GlobalBans.Add(Ban->AsString());
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Kicks = nullptr;
	if (Answer->TryGetArrayField(TEXT("kicks"), Kicks))
	{
		for (const TSharedPtr<FJsonValue>& Kick : *Kicks)
		{
			const TSharedPtr<FJsonObject>* Entry = nullptr;
			FString Session;
			FString Reason;
			if (!Kick->TryGetObject(Entry) || !(*Entry)->TryGetStringField(TEXT("session"), Session) || !(*Entry)->TryGetStringField(TEXT("reason"), Reason))
			{
				continue;
			}
			AOWGPlayerController* Target = nullptr;
			for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
			{
				if (!Session.IsEmpty() && It->CentralSession == Session)
				{
					Target = *It;
				}
			}
			if (Target)
			{
				Disconnect(Target, Reason);
			}
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Notices = nullptr;
	if (Answer->TryGetArrayField(TEXT("notices"), Notices))
	{
		for (const TSharedPtr<FJsonValue>& Notice : *Notices)
		{
			for (TActorIterator<AOWGPlayerController> It(GetWorld()); It; ++It)
			{
				// Die Meldung verschwindet schnell, im Chat steht sie laenger.
				It->ClientNotify(Notice->AsString());
				It->ClientChat(EOWGChatChannel::World, TEXT("Server"), Notice->AsString());
			}
		}
	}
}
