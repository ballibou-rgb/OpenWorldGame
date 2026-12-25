#include "OWGTestArena.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGGameState.h"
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

	USkyAtmosphereComponent* Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
}

void AOWGTestArena::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
	}
}

void AOWGTestArena::ColorTiles()
{
	for (int32 Index = 0; Index < Tiles.Num(); ++Index)
	{
		const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeOfTile(Index));
		UMaterialInstanceDynamic* Material = Tiles[Index]->CreateDynamicMaterialInstance(0);
		if (Biome && Material)
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Biome->Color)));
		}
	}
}

void AOWGTestArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Der Weltcode kann vor oder nach dem Boden ankommen.
	if (ShownRevision != OWGBiomeMap::GetRevision())
	{
		ShownRevision = OWGBiomeMap::GetRevision();
		ColorTiles();
	}
	if (const AOWGGameState* State = GetWorld()->GetGameState<AOWGGameState>())
	{
		// 6 Uhr: Sonne am Horizont, 12 Uhr: im Zenit, nachts unter dem Boden
		Sun->SetRelativeRotation(FRotator((6.f - State->GetHour()) * 15.f, 30.f, 0.f));
	}
}
