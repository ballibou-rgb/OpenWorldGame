#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "OWGTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "OWGUISubsystem.generated.h"

class AOWGPlayerController;
class SWidget;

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
	void ShowCharacters(const TArray<FOWGCharacterSummary>& Characters, const TArray<FName>& Epochs, const FString& Message);
	void ShowHud();
	void ShowEvents(const TArray<FString>& Lines);
	void ShowGameMenu();
	void ShowMap();
	void ShowPause();
	/** Zurueck geht es dorthin, wo die Einstellungen geoeffnet wurden. */
	void ShowSettings();
	void CloseSettings();
	/** Uebernimmt Lautstaerke und Sichtfeld. */
	void ApplyPlayerSettings();
	void ShowInventory();
	void ShowBuildMenu();
	void ShowStorage(const FString& Title, const TArray<FOWGItemStack>& Contents, const TArray<FOWGItemStack>& Own);
	void Notify(const FString& Message);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error);

	void SetWidget(const TSharedPtr<SWidget>& NewWidget, bool bMenu);
	FText GetInventoryText() const;
	FText GetStatusText() const;
	FText GetNoticeText() const;

	TWeakObjectPtr<AOWGPlayerController> Player;
	TSharedPtr<SWidget> Widget;
	/** Bleibt ueber den Kartenwechsel erhalten und erscheint dann im Verbindungsmenue. */
	FString LastError;
	/** Ereignisse koennen vor der eigenen Figur ankommen, dann warten sie hier auf die Spielanzeige. */
	TArray<FString> PendingEvents;
	bool bInWorld = false;
	FString Notice;
	double NoticeTime = 0.0;
};
