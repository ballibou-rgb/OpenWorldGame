#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGTestArena.generated.h"

class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInterface;
class UProceduralMeshComponent;
struct FOWGBiomeRow;

/**
 * Boden mit den Hoehen aus OWGLand, Wasser, Sonne und Himmel. Uebertragen wird nur der Weltcode,
 * das Netz baut jeder Rechner selbst. Wo jemand graebt, uebernimmt AOWGTerrainChunk.
 */
UCLASS()
class OPENWORLDGAME_API AOWGTestArena : public AActor
{
	GENERATED_BODY()

public:
	AOWGTestArena();

	virtual void Tick(float DeltaSeconds) override;

	/** Oeffnet oder schliesst den Boden ueber einem umgegrabenen Wuerfel. Wirkt nach RebuildGround. */
	void SetHole(const FIntVector& Chunk, bool bHole);
	/**
	 * Baut, was sich seit dem letzten Mal geaendert hat, beim ersten Mal die ganze Welt. Danach stimmt auch die Kollision.
	 * MaxTiles: Der Client baut nur wenige Kacheln je Bild, damit nichts stockt. Die naechsten kommen zuerst.
	 */
	void RebuildGround(int32 MaxTiles = MAX_int32);
	/** Wie viel vom Boden steht schon? 0 bis 1 */
	float GetProgress() const;

	/** Bodentextur an einer Stelle: Strand, Fels am Steilhang oder der Boden des Bioms */
	static FName GetGroundAt(const FOWGBiomeRow& Biome, const FVector& Location);

protected:
	virtual void BeginPlay() override;

private:
	/** Ein Teil des Bodens mit eigenem Material */
	struct FGround
	{
		FName Biome;
		FName Texture;
	};

	enum class EDetail : uint8
	{
		None,
		Coarse,
		Fine
	};

	void CreateTiles();
	/** Der Server baut alles fein, der Client nur die Umgebung. Auf grober Landschaft kann niemand stehen. */
	EDetail GetWantedDetail(int32 Tile) const;
	void BuildTile(int32 Tile, bool bFine);
	void BuildWater();
	/** Kueste der gegenueberliegenden Seite */
	void BuildBeyond();
	void ColorTiles();
	void ShowLightning(const FVector& Location);
	/** Gras, Farn und kleine Steine rund um den Spieler. Nur Aussehen, jeder Client rechnet sie selbst aus. */
	void UpdateCover(const FVector& Center);
	UMaterialInterface* GetGround(FName Texture, const FString& Color);

	/** Karte, fuer die Boden, Wasser und Farben zuletzt gebaut wurden */
	int32 BuiltRevision = 0;
	int32 BuiltWater = -1;
	int32 ShownSeason = -1;
	bool bRecolor = false;
	/** Heller Himmel kurz nach einem Blitz, klingt schnell ab */
	float Flash = 0.f;
	bool bListening = false;

	UPROPERTY()
	TArray<TObjectPtr<UProceduralMeshComponent>> Tiles;
	/** Je Kachel: was zu welchem Abschnitt des Netzes gehoert */
	TArray<TArray<FGround>> Sections;
	TArray<EDetail> Details;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Water;

	/** Was man ueber den Rand der Karte hinweg sieht */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Beyond;

	/** Unsichtbar unter der Wasseroberflaeche: Darauf bewegen sich Schwimmende. Haelt nur Figuren und Tiere auf. */
	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> SwimFloor;

	UPROPERTY()
	TMap<FName, TObjectPtr<UMaterialInterface>> Materials;

	UPROPERTY()
	TMap<FName, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Covers;
	/** Wo und fuer wie viele Gebaeude und Loecher der Bewuchs zuletzt verteilt wurde */
	FVector CoverCenter = FVector(1.0e9, 0.0, 0.0);
	int32 CoverObstacles = -1;
	int32 CoverSeason = -1;
	float CoverCheckIn = 0.f;

	/** Je Kachel 25 Zeilen mit je 25 Feldern zu 8 m, gesetztes Bit = Loch */
	TMap<int32, TArray<uint32>> Holes;
	/** Umgegrabene Wuerfel, die ein Loch offen halten. In einer Spalte koennen es mehrere sein. */
	TSet<int32> HoleChunks;
	TSet<int32> ChangedTiles;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;
};
