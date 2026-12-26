#include "OWGSmokeCloud.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "OWGSurface.h"

AOWGSmokeCloud::AOWGSmokeCloud()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	InitialLifeSpan = 20.f;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AOWGSmokeCloud::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	constexpr int32 Count = 14;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		UStaticMeshComponent* Puff = NewObject<UStaticMeshComponent>(this);
		Puff->SetupAttachment(RootComponent);
		Puff->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Puff->SetCastShadow(false);
		Puff->SetRelativeLocation(FRotator(0.0, Index * 137.5, 0.0).Vector() * (40.0 * Index) + FVector(0.0, 0.0, 60.0 + (Index % 4) * 70.0));
		Puff->RegisterComponent();
		OWGSurface::SetColor(*Puff, FString(TEXT("8A8A88")));
		Puffs.Add(Puff);
	}
}

void AOWGSmokeCloud::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	// Quillt schnell auf und loest sich zum Schluss auf.
	const double Size = 3.5 * FMath::Min(1.0, Age / 1.5) * FMath::Clamp((InitialLifeSpan - Age) / 5.0, 0.0, 1.0);
	for (UStaticMeshComponent* Puff : Puffs)
	{
		Puff->SetRelativeScale3D(FVector(Size, Size, Size));
	}
}
