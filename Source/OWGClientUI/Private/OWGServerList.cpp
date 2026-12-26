#include "OWGServerList.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	constexpr int32 MaxServers = 200;

	FString GetText(const FJsonObject& Object, const TCHAR* Field, int32 MaxLength)
	{
		FString Text;
		Object.TryGetStringField(Field, Text);
		return Text.TrimStartAndEnd().Left(MaxLength);
	}

	FString DescribeMode(const FJsonObject& Object)
	{
		const FString Mode = GetText(Object, TEXT("mode"), 16);
		if (Mode == TEXT("Always"))
		{
			return TEXT("Gesetzlos");
		}
		if (Mode == TEXT("Off"))
		{
			return TEXT("Friedlich");
		}
		if (Mode == TEXT("War"))
		{
			int32 Delay = 0;
			return Object.TryGetNumberField(TEXT("warDelayMinutes"), Delay)
				? FString::Printf(TEXT("Kriegserklärung (%d min Vorlauf)"), Delay) : FString(TEXT("Kriegserklärung"));
		}
		return FString();
	}

	FString DescribeEpochs(const FJsonObject& Object)
	{
		const FString Epochs = GetText(Object, TEXT("epochs"), 32);
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, FName(*Epochs));
		return Epochs == TEXT("Mixed") ? FString(TEXT("Alle Epochen")) : Row ? Row->DisplayName : FString();
	}

	void AddDetail(FString& Details, const FString& Text)
	{
		if (!Text.IsEmpty())
		{
			Details += Details.IsEmpty() ? Text : TEXT("  |  ") + Text;
		}
	}
}

bool OWGServerList::IsValidAddress(const FString& Address)
{
	if (Address.IsEmpty() || Address.Len() > 253)
	{
		return false;
	}
	for (const TCHAR Char : Address)
	{
		const bool bAllowed = (Char >= TEXT('a') && Char <= TEXT('z')) || (Char >= TEXT('A') && Char <= TEXT('Z'))
			|| (Char >= TEXT('0') && Char <= TEXT('9')) || Char == TEXT('.') || Char == TEXT('-');
		if (!bAllowed)
		{
			return false;
		}
	}
	return true;
}

bool OWGServerList::Parse(const FString& Json, TArray<FOWGServerInfo>& Out)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	const TArray<TSharedPtr<FJsonValue>>* Servers = nullptr;
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid() || !Root->TryGetArrayField(TEXT("servers"), Servers))
	{
		return false;
	}

	for (const TSharedPtr<FJsonValue>& Value : *Servers)
	{
		const TSharedPtr<FJsonObject>* Entry = nullptr;
		if (Out.Num() >= MaxServers || !Value.IsValid() || !Value->TryGetObject(Entry))
		{
			continue;
		}
		const FJsonObject& Object = **Entry;
		FOWGServerInfo Server;
		Server.Name = GetText(Object, TEXT("name"), 60);
		Server.Description = GetText(Object, TEXT("description"), 160);
		Server.Address = GetText(Object, TEXT("address"), 254);
		if (Server.Name.IsEmpty() || !IsValidAddress(Server.Address)
			|| !Object.TryGetNumberField(TEXT("port"), Server.Port) || Server.Port < 1 || Server.Port > 65535)
		{
			continue;
		}

		AddDetail(Server.Details, DescribeMode(Object));
		AddDetail(Server.Details, DescribeEpochs(Object));
		int32 MaxPlayers = 0;
		if (Object.TryGetNumberField(TEXT("maxPlayers"), MaxPlayers))
		{
			// Nur die Zentrale weiss, wer online ist. In einer Liste von Hand fehlt die Zahl.
			int32 Players = 0;
			AddDetail(Server.Details, Object.TryGetNumberField(TEXT("players"), Players)
				? FString::Printf(TEXT("%d von %d Spielern"), Players, MaxPlayers) : FString::Printf(TEXT("max. %d Spieler"), MaxPlayers));
		}
		AddDetail(Server.Details, GetText(Object, TEXT("region"), 16));
		Out.Add(Server);
	}
	return true;
}
