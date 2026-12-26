#include "OWGAccount.h"

#include "Dom/JsonObject.h"
#include "HAL/PlatformProperties.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "OWGBuildSettings.h"
#include "OWGLog.h"
#include "OWGSession.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	const TCHAR* const NoConnection = TEXT("Die Anmeldung ist gerade nicht erreichbar.");

	FString GetAccountFile()
	{
		return FPaths::ProjectSavedDir() / TEXT("OWGAccount.json");
	}

	FString WriteJson(const TSharedRef<FJsonObject>& Object)
	{
		FString Text;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
		FJsonSerializer::Serialize(Object, Writer);
		return Text;
	}

	TSharedPtr<FJsonObject> ReadJson(const FString& Text)
	{
		TSharedPtr<FJsonObject> Object;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Object) ? Object : nullptr;
	}

	FString GetMessage(const TSharedPtr<FJsonObject>& Data)
	{
		FString Message = TEXT("Die Anmeldung hat nicht geklappt.");
		if (Data.IsValid())
		{
			Data->TryGetStringField(TEXT("error"), Message);
		}
		return Message;
	}
}

FOWGAccount& FOWGAccount::Get()
{
	static FOWGAccount Account;
	return Account;
}

bool FOWGAccount::IsNeeded()
{
	return FCString::Strlen(OWGBuildSettings::AccountServiceUrl) > 0 && !FParse::Param(FCommandLine::Get(), TEXT("OWGDev"));
}

FOWGAccount::FOWGAccount()
{
	FString Text;
	if (!FPaths::FileExists(GetAccountFile()) || !FFileHelper::LoadFileToString(Text, *GetAccountFile()))
	{
		return;
	}
	const TSharedPtr<FJsonObject> Data = ReadJson(Text);
	const TSharedPtr<FJsonObject>* Stored = nullptr;
	if (Data.IsValid())
	{
		Data->TryGetStringField(TEXT("token"), Token);
		if (Data->TryGetObjectField(TEXT("passes"), Stored))
		{
			for (const auto& Pair : (*Stored)->Values)
			{
				Passes.Add(FString(*Pair.Key), Pair.Value->AsString());
			}
		}
	}
}

void FOWGAccount::Save() const
{
	const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	const TSharedRef<FJsonObject> Stored = MakeShared<FJsonObject>();
	for (const TPair<FString, FString>& Pass : Passes)
	{
		Stored->SetStringField(Pass.Key, Pass.Value);
	}
	Data->SetStringField(TEXT("token"), Token);
	Data->SetObjectField(TEXT("passes"), Stored);
	if (!FFileHelper::SaveStringToFile(WriteJson(Data), *GetAccountFile()))
	{
		UE_LOG(LogOWG, Warning, TEXT("Anmeldung liess sich nicht speichern"));
	}
}

void FOWGAccount::Forget()
{
	Token.Reset();
	Passes.Reset();
	Save();
}

void FOWGAccount::Post(const FString& Path, const TSharedRef<FJsonObject>& Data, FAnswer Done)
{
	const FString Base = OWGBuildSettings::AccountServiceUrl;
	if (!Base.StartsWith(TEXT("https://")) && !Base.StartsWith(TEXT("http://127.0.0.1")))
	{
		UE_LOG(LogOWG, Error, TEXT("AccountServiceUrl muss mit https:// beginnen"));
		Done(0, nullptr);
		return;
	}
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Base + Path);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	if (!Token.IsEmpty())
	{
		Request->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + Token);
	}
	Request->SetTimeout(10.f);
	Request->SetContentAsString(WriteJson(Data));
	Request->OnProcessRequestComplete().BindLambda([Done](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnected)
	{
		if (!bConnected || !Response.IsValid() || Response->GetResponseCode() >= 500)
		{
			Done(0, nullptr);
			return;
		}
		Done(Response->GetResponseCode(), ReadJson(Response->GetContentAsString()));
	});
	Request->ProcessRequest();
}

void FOWGAccount::HandleAccount(int32 Code, const TSharedPtr<FJsonObject>& Data, const FDone& Done)
{
	if (Code == 0)
	{
		Done(EOWGAccountState::Offline, NoConnection);
		return;
	}
	if (Code == 401)
	{
		// Auf der Webseite abgemeldet oder Passwort geaendert
		Forget();
		Done(EOWGAccountState::Rejected, TEXT("Bitte melde dich neu an."));
		return;
	}
	bool bFinal = false;
	if (Code != 200 || !Data.IsValid())
	{
		if (Data.IsValid())
		{
			Data->TryGetBoolField(TEXT("final"), bFinal);
		}
		Done(bFinal ? EOWGAccountState::Final : EOWGAccountState::Rejected, GetMessage(Data));
		return;
	}
	FString NewToken;
	if (Data->TryGetStringField(TEXT("token"), NewToken))
	{
		Token = NewToken;
		Save();
	}
	FString Ban;
	bool bHasGame = false;
	Data->TryGetStringField(TEXT("ban"), Ban);
	Data->TryGetBoolField(TEXT("hasGame"), bHasGame);
	if (!Ban.IsEmpty())
	{
		Done(EOWGAccountState::Final, Ban);
	}
	else if (!bHasGame)
	{
		Forget();
		Done(EOWGAccountState::Rejected, TEXT("Zu diesem Konto gehört kein gültiger Key."));
	}
	else
	{
		Done(EOWGAccountState::Ready, FString());
	}
}

void FOWGAccount::Check(FDone Done)
{
	Post(TEXT("/v1/me"), MakeShared<FJsonObject>(), [this, Done](int32 Code, const TSharedPtr<FJsonObject>& Data) { HandleAccount(Code, Data, Done); });
}

void FOWGAccount::Activate(const FString& Key, FDone Done)
{
	const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("key"), Key);
	Data->SetStringField(TEXT("device"), FString(FPlatformProperties::IniPlatformName()));
	Post(TEXT("/v1/activate"), Data, [this, Done](int32 Code, const TSharedPtr<FJsonObject>& Answer) { HandleAccount(Code, Answer, Done); });
}

void FOWGAccount::Login(const FString& Email, const FString& Password, FDone Done)
{
	const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("email"), Email);
	Data->SetStringField(TEXT("password"), Password);
	Data->SetStringField(TEXT("device"), FString(FPlatformProperties::IniPlatformName()));
	Post(TEXT("/v1/login"), Data, [this, Done](int32 Code, const TSharedPtr<FJsonObject>& Answer) { HandleAccount(Code, Answer, Done); });
}

void FOWGAccount::RequestTicket(const FString& Target, FTicketDone Done)
{
	constexpr int32 DefaultPort = 7777;
	FString Address = Target;
	FString PortText;
	int32 Port = DefaultPort;
	if (Target.Split(TEXT(":"), &Address, &PortText))
	{
		Port = FCString::Atoi(*PortText);
	}
	const TSharedRef<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("address"), Address);
	Data->SetNumberField(TEXT("port"), Port);
	const FString Server = FString::Printf(TEXT("%s:%d"), *Address, Port);
	Post(TEXT("/v1/ticket"), Data, [this, Done, Server](int32 Code, const TSharedPtr<FJsonObject>& Answer)
	{
		FString Ticket;
		FString Pass;
		if (Code == 200 && Answer.IsValid() && Answer->TryGetStringField(TEXT("ticket"), Ticket))
		{
			if (Answer->TryGetStringField(TEXT("pass"), Pass))
			{
				Passes.Add(Server, Pass);
				Save();
			}
			OWGSession::Ticket() = Ticket;
			Done(true, FString());
			return;
		}
		// Zentrale weg: Mit dem Notpass kommt man auf Server, auf denen man vor kurzem war.
		if (const FString* Known = Code == 0 ? Passes.Find(Server) : nullptr)
		{
			OWGSession::Ticket() = *Known;
			Done(true, FString());
			return;
		}
		Done(false, Code == 0 ? FString(NoConnection) : GetMessage(Answer));
	});
}
