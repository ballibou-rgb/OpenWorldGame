#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "OWGPlayerState.generated.h"

/** Was jeder ueber jeden Spieler sehen darf. */
UCLASS()
class OPENWORLDGAME_API AOWGPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Leer, solange der Spieler in der Charakterauswahl ist */
	UPROPERTY(Replicated)
	FString CharacterName;

	UPROPERTY(Replicated)
	FGuid CharacterId;

	/** Ungueltig ohne Gruppe */
	UPROPERTY(Replicated)
	FGuid GroupId;

	/** Wer in Diplomatie und Krieg zaehlt: die Gruppe oder, ohne Gruppe, der Charakter selbst */
	const FGuid& GetPartyId() const { return GroupId.IsValid() ? GroupId : CharacterId; }
};
