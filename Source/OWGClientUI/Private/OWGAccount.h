#pragma once

#include "CoreMinimal.h"
#include "Interfaces/IHttpRequest.h"

class FJsonObject;

enum class EOWGAccountState : uint8
{
	Ready,   // darf spielen
	Offline, // Zentrale nicht erreichbar, also keine Pruefung. Der Spielserver prueft trotzdem.
	Rejected, // Key stimmt nicht, neuer Versuch moeglich
	Final     // Key ungueltig oder Konto gesperrt, das Spiel endet
};

/**
 * Key und Anmeldung bei der Zentrale. Gespeichert wird nie der Key, nur ein Kennzeichen, das sich auf der Webseite widerrufen laesst.
 * Entscheiden darf hier nichts: Wer das Spiel veraendert, kommt trotzdem auf keinen Server.
 */
class FOWGAccount
{
public:
	using FDone = TFunction<void(EOWGAccountState State, const FString& Message)>;
	/** Bei Erfolg liegt die Eintrittskarte in OWGSession, sonst steht der Grund in Message. */
	using FTicketDone = TFunction<void(bool bReady, const FString& Message)>;

	static FOWGAccount& Get();

	/** false im Entwicklermodus: keine Adresse eingebaut oder mit -OWGDev gestartet */
	static bool IsNeeded();
	bool HasToken() const { return !Token.IsEmpty(); }

	void Check(FDone Done);
	void Activate(const FString& Key, FDone Done);
	void Login(const FString& Email, const FString& Password, FDone Done);
	void RequestTicket(const FString& Target, FTicketDone Done);
	void Forget();

private:
	using FAnswer = TFunction<void(int32 Code, const TSharedPtr<FJsonObject>& Data)>;

	FOWGAccount();
	/** Code 0 = keine Verbindung */
	void Post(const FString& Path, const TSharedRef<FJsonObject>& Data, FAnswer Done);
	/** Gemeinsame Auswertung von Anmelden und Pruefen */
	void HandleAccount(int32 Code, const TSharedPtr<FJsonObject>& Data, const FDone& Done);
	void Save() const;

	FString Token;
	/** Serveradresse -> Notpass, falls die Zentrale einmal ausfaellt */
	TMap<FString, FString> Passes;
};
