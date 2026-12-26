#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "OWGCharacterMovement.generated.h"

/**
 * Bewegung der Spielfigur mit Klettern an Leitern. Auf der Leiter gilt der Flugmodus: Ob jemand klettert, folgt nur aus
 * Ort und Eingabe, deshalb kommen Client und Server ohne eigene Nachrichten auf dasselbe Ergebnis.
 */
UCLASS()
class OPENWORLDGAME_API UOWGCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

	bool IsClimbing() const { return MovementMode == MOVE_Flying; }
	/** Waagerechte Richtung zur Leiter, an der die Figur haengt. Null ohne Leiter */
	FVector GetLadderDirection() const;

private:
	FVector GetFeet() const;
};
