#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.generated.h"

/** Menge eines Gegenstands. Item ist die ID aus Items.json. */
USTRUCT()
struct OWGCORE_API FOWGItemStack
{
	GENERATED_BODY()

	UPROPERTY()
	FName Item;

	UPROPERTY()
	int32 Count = 0;
};

/** Was der Client in der Charakterauswahl sieht. */
USTRUCT()
struct OWGCORE_API FOWGCharacterSummary
{
	GENERATED_BODY()

	UPROPERTY()
	FGuid Id;

	UPROPERTY()
	FString Name;

	/** ID aus Epochs.json, nach dem Erstellen unveraenderlich. */
	UPROPERTY()
	FName Epoch;

	UPROPERTY()
	bool bFemale = false;

	/** 1 bis 4 */
	UPROPERTY()
	int32 Stage = 1;
};

/** Vollstaendiger Spielstand eines Charakters. Verlaesst den Server nie. */
struct FOWGCharacterRecord
{
	FOWGCharacterSummary Summary;
	bool bHasLocation = false;
	FVector Location = FVector::ZeroVector;
	double Yaw = 0.0;
	TArray<FOWGItemStack> Inventory;
};
