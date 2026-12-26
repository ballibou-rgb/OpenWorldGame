#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TimerHandle.h"
#include "InputCoreTypes.h"
#include "OWGTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "OWGUISubsystem.generated.h"

class AOWGPlayerController;
class FOWGMenuKeys;
class SOWGBackdrop;
class SOWGStaffMenu;
class SWidget;
struct FOWGTradeView;
class UOWGVitalsComponent;

/** Zeigt je nach Lage Verbindungsmenue, Charakterwahl oder Spielanzeige. Fehlt im Server-Build. */
UCLASS()
class UOWGUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	void ShowConnect();
	/** Key abfragen oder pruefen, danach geht es zum Verbindungsmenue */
	void ShowKey();
	void AcceptKey();
	void ShowCharacters(const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message);
	void ShowHud();
	/** Ladeanzeige. Details duerfen sich waehrend der Anzeige aendern. */
	void ShowLoading(const FString& Title, const FString& Details, float Start, float End, bool bCancel);
	void ShowConnecting(const FString& Target);
	/** Die eigene Figur ist da. Das Spiel beginnt, sobald auch die Landschaft steht. */
	void EnterWorld();
	void WaitForWorld();
	void CancelConnection();
	float GetLoadingProgress() const;
	FText GetLoadingDetails() const;
	/** Wie weit ist die Landschaft gebaut? 0 bis 1 */
	float GetWorldProgress() const;
	void ShowEvents(const TArray<FString>& Lines);
	/** Mehrere Texte kommen nacheinander. */
	void ShowText(const FString& Title, const FString& Text, FName Profession);
	void ShowNextText();
	void ShowGameMenu();
	void ShowMap();
	void ShowPause();
	/** Beide fuehren dorthin zurueck, wo sie geoeffnet wurden: Pause oder Verbindungsmenue. */
	void ShowSettings();
	void ShowInfo();
	void ShowStaff(const FOWGStaffView& View);
	void RequestStaff();
	void HandleDisconnected(const FString& Reason);
	/** Unreal startet unter Linux manchmal im Fenster, obwohl Vollbild eingestellt ist. */
	void ApplyWindowMode();
	void ShowPreviousMenu();
	/** Uebernimmt Lautstaerke und Sichtfeld. */
	void ApplyPlayerSettings();
	void ShowTrade(const FOWGTradeView& View);
	void ShowInventory();
	void ShowBuildMenu();
	void ShowStorage(const FString& Title, const TArray<FOWGItemStack>& Contents, const TArray<FOWGItemStack>& Own);
	void Notify(const FString& Message);
	void AddChatLine(EOWGChatChannel Channel, const FString& Sender, const FString& Text);
	/** Spielanzeige bleibt zu sehen, dazu kommt die Eingabezeile. */
	void ShowChat(EOWGChatChannel Channel);
	void SendChat(const FString& Text);
	void ShowPlayers(const TArray<FOWGPlayerListEntry>& Entries, int32 Total);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error);

	/** Gemalter Hintergrund, solange man noch nicht in der Welt ist */
	void ShowBackdrop(bool bShow);
	/** None = alle Epochen im Wechsel */
	void ShowEpoch(FName Epoch);
	/** Focus = Eingabefeld, das sofort Tasten bekommen soll */
	void SetWidget(const TSharedPtr<SWidget>& NewWidget, bool bMenu, const TSharedPtr<SWidget>& Focus = nullptr);
	/** Nach SetWidget: Esc und diese Tasten schliessen das Menue. */
	void SetCloseKeys(const FSimpleDelegate& OnClose, const TArray<FKey>& Keys = TArray<FKey>());
	/** Wie SetCloseKeys, zurueck ins Spiel */
	void CloseToGame(const TArray<FKey>& Keys = TArray<FKey>());
	TSharedRef<SWidget> MakeHud();
	FText GetInventoryText() const;
	/** Bauteil und Tasten, leer = man baut nicht */
	FText GetBuildingText() const;
	FText GetWorldText() const;
	FText GetBodyText() const;
	/** Was gerade auf die Figur wirkt, je Zeile ein Zustand */
	FText GetEffectText() const;
	/** Leben, Essen, Wasser, Ausdauer von 0 bis 1 */
	float GetVital(int32 Index) const;
	const UOWGVitalsComponent* FindVitals() const;
	FText GetNoticeText() const;
	/** Die letzten Zeilen, beim Schreiben auch aeltere */
	FText GetChatText() const;
	/** Bildrate, Ping, Serverleistung. Leer, wenn abgeschaltet. */
	FText GetStatsText() const;
	void ToggleStats();
	/** Nachricht des Betreibers, leer ohne Server */
	FText GetServerMessage() const;
	/** Dieselbe Nachricht, aber nur kurz nach dem Betreten der Welt oder einer Aenderung */
	FText GetNewServerMessage() const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	TSharedPtr<SWidget> Widget;
	TSharedPtr<FOWGMenuKeys> MenuKeys;
	TSharedPtr<SOWGBackdrop> Backdrop;
	/** Gesetzt, solange die Moderation offen ist */
	TSharedPtr<SOWGStaffMenu> StaffMenu;
	FTimerHandle WindowTimer;
	FTimerHandle WorldTimer;
	FString LoadingDetails;
	/** Teil des Balkens, den dieser Schritt fuellt */
	float LoadingStart = 0.f;
	float LoadingEnd = 1.f;
	bool bLoadingWorld = false;
	double LoadingSince = 0.0;
	bool bWindowChecked = false;
	/** Einmal je Programmstart genuegt */
	bool bKeyAccepted = false;
	/** Bleibt ueber den Kartenwechsel erhalten und erscheint dann im Verbindungsmenue. */
	FString LastError;
	/** Ereignisse koennen vor der eigenen Figur ankommen, dann warten sie hier auf die Spielanzeige. */
	TArray<FString> PendingEvents;
	struct FStoryText
	{
		FString Title;
		FString Text;
		FName Profession;
	};
	TArray<FStoryText> StoryTexts;
	bool bReading = false;
	bool bInWorld = false;
	FString Notice;
	double NoticeTime = 0.0;

	struct FChatLine
	{
		FString Text;
		double Time = 0.0;
	};
	TArray<FChatLine> ChatLines;
	EOWGChatChannel ChatChannel = EOWGChatChannel::World;
	bool bTyping = false;
	/** Geglaettete Dauer eines Bildes in Sekunden, damit die Anzeige nicht zappelt */
	mutable double FrameSeconds = 0.0;
	/** Merken sich beim Zeichnen, seit wann die Nachricht zu sehen ist. */
	mutable FString ShownServerMessage;
	mutable double ServerMessageTime = 0.0;
};
