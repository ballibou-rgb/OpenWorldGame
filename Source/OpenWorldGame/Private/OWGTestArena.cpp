#include "OWGTestArena.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AOWGTestArena::AOWGTestArena()
{
	bReplicates = true;
	bAlwaysRelevant = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// Der Wuerfel ist 1 m gross: 200 x 200 m Boden, Oberkante auf Z = 0.
	UStaticMeshComponent* Floor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Floor"));
	Floor->SetupAttachment(RootComponent);
	Floor->SetStaticMesh(Cube.Object);
	Floor->SetRelativeLocation(FVector(0.f, 0.f, -50.f));
	Floor->SetRelativeScale3D(FVector(200.f, 200.f, 1.f));
	Floor->SetCollisionProfileName(TEXT("BlockAll"));

	// Unsichtbare Waende, damit niemand vom Rand faellt
	const FVector WallCenters[] = { {10000.0, 0.0, 0.0}, {-10000.0, 0.0, 0.0}, {0.0, 10000.0, 0.0}, {0.0, -10000.0, 0.0} };
	for (int32 Index = 0; Index < int32(UE_ARRAY_COUNT(WallCenters)); ++Index)
	{
		UBoxComponent* Wall = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("Wall%d"), Index));
		Wall->SetupAttachment(RootComponent);
		Wall->SetRelativeLocation(WallCenters[Index]);
		Wall->SetBoxExtent(Index < 2 ? FVector(50.0, 10000.0, 2000.0) : FVector(10000.0, 50.0, 2000.0));
		Wall->SetCollisionProfileName(TEXT("BlockAll"));
	}

	// Orientierungspunkt in der Mitte
	UStaticMeshComponent* Landmark = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Landmark"));
	Landmark->SetupAttachment(RootComponent);
	Landmark->SetStaticMesh(Cube.Object);
	Landmark->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Landmark->SetRelativeScale3D(FVector(2.f, 2.f, 4.f));
	Landmark->SetCollisionProfileName(TEXT("BlockAll"));

	UDirectionalLightComponent* Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(RootComponent);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-45.f, 30.f, 0.f));
	Sun->bAtmosphereSunLight = true;

	USkyAtmosphereComponent* Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(RootComponent);

	USkyLightComponent* SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(RootComponent);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
}
