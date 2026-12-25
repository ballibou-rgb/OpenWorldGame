#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGTestArena.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UStaticMeshComponent;

/** Vorlaeufige Welt: ein flacher Boden mit einer Farbe je Biom, dazu Sonne und Himmel. Wird vom Server erzeugt. */
UCLASS()
class OPENWORLDGAME_API AOWGTestArena : public AActor
{
	GENERATED_BODY()

public:
	AOWGTestArena();

	virtual void Tick(float DeltaSeconds) override;

	/** Oeffnet oder schliesst den Boden ueber einem umgegrabenen Wuerfel. Sichtbar nach RebuildGround. */
	void SetHole(const FIntVector& Chunk, bool bHole);
	void RebuildGround();

protected:
	virtual void BeginPlay() override;

private:
	void ColorTiles();
	void ShowLightning(const FVector& Location);

	/** Karte, fuer die der Boden zuletzt eingefaerbt wurde */
	int32 ShownRevision = 0;
	int32 ShownSeason = -1;
	/** Heller Himmel kurz nach einem Blitz, klingt schnell ab */
	float Flash = 0.f;
	bool bListening = false;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tiles;

	/** Ersatzstuecke fuer Kacheln mit Loechern */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Patches;
	TMap<UStaticMeshComponent*, int32> TileOfPatch;
	/** Je Kachel 25 Zeilen mit je 25 Feldern zu 8 m, gesetztes Bit = Loch */
	TMap<int32, TArray<uint32>> Holes;
	TSet<int32> ChangedTiles;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;
};
