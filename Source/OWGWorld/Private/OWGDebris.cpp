#include "OWGDebris.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "OWGSurface.h"

namespace
{
	constexpr float DebrisLifetime = 2.5f;
}

AOWGDebris::AOWGDebris()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AOWGDebris::Burst(UWorld* World, const FVector& Location, const FOWGBurst& Burst)
{
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (AOWGDebris* Debris = World->SpawnActor<AOWGDebris>(Location, FRotator::ZeroRotator))
	{
		Debris->Fill(Burst);
	}
}

void AOWGDebris::Fill(const FOWGBurst& Burst)
{
	Gravity = Burst.Gravity;
	Ground = Burst.Ground;
	SetLifeSpan(DebrisLifetime);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	for (int32 Index = 0; Index < Burst.Count; ++Index)
	{
		UStaticMeshComponent* Mesh = NewObject<UStaticMeshComponent>(this);
		Mesh->SetupAttachment(RootComponent);
		Mesh->SetStaticMesh(Cube);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetCastShadow(false);
		const float Scale = Burst.Size * float(FMath::FRandRange(0.6, 1.4)) / 100.f;
		Mesh->SetRelativeScale3D(Burst.bFlat ? FVector(Scale, Scale * 0.6f, Scale * 0.1f) : FVector(Scale, Scale, Scale));
		Mesh->SetRelativeLocation(FVector(FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-0.5, 1.0)) * Burst.Radius);
		Mesh->SetRelativeRotation(FRotator(FMath::FRandRange(0.0, 360.0), FMath::FRandRange(0.0, 360.0), 0.0));
		Mesh->RegisterComponent();
		// Jedes Stueck etwas anders hell, sonst wirkt es wie Konfetti.
		OWGSurface::SetColor(*Mesh, Burst.Color * float(FMath::FRandRange(0.7, 1.2)));
		Meshes.Add(Mesh);

		FPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Velocity = FVector(FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(-1.0, 1.0), FMath::FRandRange(0.2, 1.2)) * Burst.Speed;
		Piece.Spin = FRotator(FMath::FRandRange(-400.0, 400.0), FMath::FRandRange(-400.0, 400.0), 0.0);
	}
}

void AOWGDebris::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	constexpr float Fall = 980.f;
	// Am Ende schrumpfen die Stuecke weg, statt schlagartig zu verschwinden.
	constexpr float ShrinkSeconds = 0.6f;
	Age += DeltaSeconds;
	const float Shrink = Age > DebrisLifetime - ShrinkSeconds ? FMath::Max(0.f, 1.f - DeltaSeconds / ShrinkSeconds * 3.f) : 1.f;
	for (int32 Index = 0; Index < Meshes.Num(); ++Index)
	{
		FPiece& Piece = Pieces[Index];
		UStaticMeshComponent& Mesh = *Meshes[Index];
		FVector Location = Mesh.GetComponentLocation();
		if (Location.Z > Ground || Piece.Velocity.Z > 0.0)
		{
			Piece.Velocity.Z -= Fall * Gravity * DeltaSeconds;
			// Blaetter bremst die Luft staerker.
			Piece.Velocity = Piece.Velocity * FMath::Max(0.f, 1.f - DeltaSeconds * (Gravity < 0.5f ? 1.5f : 0.3f));
			Location = Location + Piece.Velocity * DeltaSeconds;
			Location.Z = FMath::Max(Location.Z, Ground);
			Mesh.SetWorldLocationAndRotation(Location, Mesh.GetComponentRotation() + Piece.Spin * DeltaSeconds);
		}
		if (Shrink < 1.f)
		{
			Mesh.SetWorldScale3D(Mesh.GetComponentScale() * Shrink);
		}
	}
}
