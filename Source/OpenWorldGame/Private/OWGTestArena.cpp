#include "OWGTestArena.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGSurface.h"
#include "OWGTerrainChunk.h"
#include "UObject/ConstructorHelpers.h"

AOWGTestArena::AOWGTestArena()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	using namespace OWGBiomeMap;

	// Der Wuerfel ist 1 m gross. Die Oberkante des Bodens liegt auf Z = 0.
	for (int32 Index = 0; Index < TileCount; ++Index)
	{
		UStaticMeshComponent* Tile = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Tile%d"), Index));
		Tile->SetupAttachment(RootComponent);
		Tile->SetStaticMesh(Cube.Object);
		Tile->SetRelativeLocation(GetTileCenter(Index) - FVector(0.0, 0.0, 50.0));
		Tile->SetRelativeScale3D(FVector(TileSize / 100.0, TileSize / 100.0, 1.0));
		Tile->SetCollisionProfileName(TEXT("BlockAll"));
		Tiles.Add(Tile);
	}

	// Unsichtbare Waende, damit niemand vom Rand faellt
	const double HalfX = TilesX * TileSize * 0.5;
	const double HalfY = TilesY * TileSize * 0.5;
	const FVector WallCenters[] = { {HalfX, 0.0, 0.0}, {-HalfX, 0.0, 0.0}, {0.0, HalfY, 0.0}, {0.0, -HalfY, 0.0} };
	for (int32 Index = 0; Index < int32(UE_ARRAY_COUNT(WallCenters)); ++Index)
	{
		UBoxComponent* Wall = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Wall%d"), Index));
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeLocation(WallCenters[Index]);
		Wall->SetBoxExtent(Index < 2 ? FVector(50.0, HalfY, 5000.0) : FVector(HalfX, 50.0, 5000.0));
		Wall->SetCollisionProfileName(TEXT("BlockAll"));
	}

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->bAtmosphereSunLight = true;

	// Der Mond steht der Sonne gegenueber und faerbt auch den Nachthimmel leicht blau.
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(RootComponent);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetLightColor(FLinearColor(0.55f, 0.68f, 1.f));
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;

	USkyAtmosphereComponent* Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(RootComponent);

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
}

void AOWGTestArena::BeginPlay()
{
	Super::BeginPlay();
	// Umgegrabene Wuerfel koennen vor dem Boden angekommen sein.
	for (TActorIterator<AOWGTerrainChunk> It(GetWorld()); It; ++It)
	{
		if (It->GetChunk().Z == 0)
		{
			SetHole(It->GetChunk(), true);
		}
	}
	RebuildGround();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
	}
}

void AOWGTestArena::SetHole(const FIntVector& Chunk, bool bHole)
{
	constexpr int32 Side = int32(OWGBiomeMap::TileSize / OWGTerrain::ChunkSize);
	const int32 X = Chunk.X + OWGBiomeMap::TilesX * Side / 2;
	const int32 Y = Chunk.Y + OWGBiomeMap::TilesY * Side / 2;
	if (X < 0 || Y < 0 || X >= OWGBiomeMap::TilesX * Side || Y >= OWGBiomeMap::TilesY * Side)
	{
		return;
	}
	const int32 Tile = Y / Side * OWGBiomeMap::TilesX + X / Side;
	TArray<uint32>& Rows = Holes.FindOrAdd(Tile);
	if (Rows.IsEmpty())
	{
		Rows.SetNumZeroed(Side);
	}
	const uint32 Bit = 1u << (X % Side);
	uint32& Row = Rows[Y % Side];
	Row = bHole ? (Row | Bit) : (Row & ~Bit);
	ChangedTiles.Add(Tile);
}

void AOWGTestArena::RebuildGround()
{
	constexpr int32 Side = int32(OWGBiomeMap::TileSize / OWGTerrain::ChunkSize);
	constexpr double Size = OWGTerrain::ChunkSize;
	if (ChangedTiles.IsEmpty())
	{
		return;
	}
	for (int32 Index = Patches.Num() - 1; Index >= 0; --Index)
	{
		if (ChangedTiles.Contains(TileOfPatch.FindRef(Patches[Index])))
		{
			TileOfPatch.Remove(Patches[Index]);
			Patches[Index]->DestroyComponent();
			Patches.RemoveAtSwap(Index);
		}
	}

	for (const int32 Tile : ChangedTiles)
	{
		const TArray<uint32>& Rows = Holes.FindOrAdd(Tile);
		const bool bWhole = !Rows.ContainsByPredicate([](uint32 Row) { return Row != 0; });
		Tiles[Tile]->SetVisibility(bWhole);
		Tiles[Tile]->SetCollisionProfileName(bWhole ? TEXT("BlockAll") : TEXT("NoCollision"));
		if (bWhole)
		{
			continue;
		}
		// Den Rest der Kachel mit moeglichst wenigen Rechtecken auslegen: gleiche Zeilen zusammen, darin zusammenhaengende Felder.
		const FVector Corner = OWGBiomeMap::GetTileCenter(Tile) - FVector(OWGBiomeMap::TileSize * 0.5, OWGBiomeMap::TileSize * 0.5, 0.0);
		for (int32 FirstRow = 0; FirstRow < Side;)
		{
			int32 EndRow = FirstRow + 1;
			while (EndRow < Side && Rows[EndRow] == Rows[FirstRow])
			{
				++EndRow;
			}
			for (int32 First = 0; First < Side;)
			{
				if (Rows[FirstRow] & (1u << First))
				{
					++First;
					continue;
				}
				int32 End = First + 1;
				while (End < Side && !(Rows[FirstRow] & (1u << End)))
				{
					++End;
				}
				UStaticMeshComponent* Patch = NewObject<UStaticMeshComponent>(this);
				Patch->SetupAttachment(RootComponent);
				Patch->SetStaticMesh(Tiles[Tile]->GetStaticMesh());
				Patch->SetRelativeLocation(Corner + FVector((First + End) * 0.5 * Size, (FirstRow + EndRow) * 0.5 * Size, -50.0));
				Patch->SetRelativeScale3D(FVector((End - First) * Size / 100.0, (EndRow - FirstRow) * Size / 100.0, 1.0));
				Patch->SetCollisionProfileName(TEXT("BlockAll"));
				// Dasselbe Material wie die Kachel, damit Schnee und Biomfarbe mitwechseln
				Patch->SetMaterial(0, OWGSurface::Get(*Tiles[Tile]));
				Patch->RegisterComponent();
				Patches.Add(Patch);
				TileOfPatch.Add(Patch, Tile);
				First = End;
			}
			FirstRow = EndRow;
		}
	}
	ChangedTiles.Reset();
}

void AOWGTestArena::ColorTiles()
{
	const FLinearColor SnowColor(0.85f, 0.88f, 0.92f);
	for (int32 Index = 0; Index < Tiles.Num(); ++Index)
	{
		const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeOfTile(Index));
		if (!Biome)
		{
			continue;
		}
		const bool bSnow = !Biome->bOpenWater && OWGWeather::GetAirTemperature(*Biome, ShownSeason, false) <= 0.f;
		if (!OWGSurface::SetGround(*Tiles[Index], bSnow ? FName(TEXT("Ground_Snow")) : Biome->Ground))
		{
			OWGSurface::SetColor(*Tiles[Index], bSnow ? SnowColor : FLinearColor(FColor::FromHex(Biome->Color)));
		}
	}
	// Die Ersatzstuecke uebernehmen das neue Material ihrer Kachel.
	for (UStaticMeshComponent* Patch : Patches)
	{
		Patch->SetMaterial(0, OWGSurface::Get(*Tiles[TileOfPatch.FindRef(Patch)]));
	}
}

void AOWGTestArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RebuildGround();
	// Der Weltcode kann vor oder nach dem Boden ankommen.
	AOWGGameState* WorldState = GetWorld()->GetGameState<AOWGGameState>();
	const int32 Season = WorldState ? int32(WorldState->GetSeason()) : 0;
	if (ShownRevision != OWGBiomeMap::GetRevision() || ShownSeason != Season)
	{
		ShownRevision = OWGBiomeMap::GetRevision();
		ShownSeason = Season;
		ColorTiles();
	}
	if (WorldState && !bListening)
	{
		bListening = true;
		WorldState->OnLightning.AddUObject(this, &AOWGTestArena::ShowLightning);
	}
	Flash = FMath::Max(0.f, Flash - DeltaSeconds * 4.f);
	if (const AOWGGameState* State = GetWorld()->GetGameState<AOWGGameState>())
	{
		// 6 Uhr: Sonne am Horizont, 12 Uhr: im Zenit, nachts unter dem Boden
		const float SunPitch = (6.f - State->GetHour()) * 15.f;
		Sun->SetRelativeRotation(FRotator(SunPitch, 30.f, 0.f));
		Moon->SetRelativeRotation(FRotator(-SunPitch, 210.f, 0.f));

		// Wetter dort, wo der Spieler gerade ist
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		const FOWGWeather Weather = State->GetWeather(Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector);
		constexpr float ClearSun = 10.f;
		// 1 = senkrecht oben, unter 0 = unter dem Horizont. Der Uebergang in der Daemmerung ist weich.
		const float SunHeight = float(FMath::Sin(FMath::DegreesToRadians(-SunPitch)));
		const float Day = FMath::Clamp(SunHeight * 8.f + 0.5f, 0.f, 1.f);
		const float MoonLight = OWGSettings::Get(TEXT("MoonLight"));
		Sun->SetIntensity(Day * (ClearSun * (1.f - 0.85f * Weather.Clouds) + Flash * 40.f));
		Moon->SetIntensity((1.f - Day) * (MoonLight * (1.f - 0.6f * Weather.Clouds) + Flash * 40.f));
		Fog->SetFogDensity(0.005f + 0.15f * FMath::Max3(Weather.Fog, Weather.Sand, Weather.Rain * 0.3f));
	}
}

void AOWGTestArena::ShowLightning(const FVector&)
{
	Flash = 1.f;
}
