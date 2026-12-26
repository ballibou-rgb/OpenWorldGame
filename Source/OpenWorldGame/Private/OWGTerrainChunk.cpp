#include "OWGTerrainChunk.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGLand.h"
#include "OWGSurface.h"
#include "OWGTestArena.h"
#include "ProceduralMeshComponent.h"

AOWGTerrainChunk::AOWGTerrainChunk()
{
	bReplicates = true;
	NetDormancy = DORM_DormantAll;

	Mesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = Mesh;
}

void AOWGTerrainChunk::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGTerrainChunk, Digs);
}

bool AOWGTerrainChunk::IsTerrain(const AActor* Actor)
{
	return Cast<AOWGTerrainChunk>(Actor) || Cast<AOWGTestArena>(Actor);
}

FIntVector AOWGTerrainChunk::GetChunk() const
{
	// Aus der Mitte bestimmt, damit gerundete Positionen nichts ausmachen
	constexpr double Half = OWGTerrain::ChunkSize * 0.5;
	return OWGTerrain::GetChunkAt(GetActorLocation() + FVector(Half, Half, Half));
}

void AOWGTerrainChunk::BeginPlay()
{
	Super::BeginPlay();
	Rebuild();
	SetHoleInGround(true);
}

void AOWGTerrainChunk::EndPlay(const EEndPlayReason::Type Reason)
{
	SetHoleInGround(false);
	Super::EndPlay(Reason);
}

void AOWGTerrainChunk::SetHoleInGround(bool bHole)
{
	const FIntVector Chunk = GetChunk();
	if (Chunk.Z == 0 && !bHole)
	{
		OWGLand::SetDug(Chunk.X, Chunk.Y, false);
	}
	if (!OWGTerrain::HasSurface(Chunk))
	{
		return;
	}
	for (TActorIterator<AOWGTestArena> It(GetWorld()); It; ++It)
	{
		It->SetHole(Chunk, bHole);
	}
}

void AOWGTerrainChunk::AddDig(const FOWGDig& Dig)
{
	Digs.Add(Dig);
	FlushNetDormancy();
	ForceNetUpdate();
}

void AOWGTerrainChunk::OnRep_Digs()
{
	Rebuild();
}

void AOWGTerrainChunk::Refresh()
{
	bFieldReady = false;
	Applied = 0;
	Rebuild();
	SetHoleInGround(true);
}

void AOWGTerrainChunk::Rebuild()
{
	if (!bFieldReady)
	{
		bFieldReady = true;
		Field = OWGTerrain::FField(GetChunk());
	}
	for (; Applied < Digs.Num(); ++Applied)
	{
		Field.Apply(Digs[Applied]);
	}

	const FIntVector Chunk = GetChunk();
	if (Chunk.Z == 0)
	{
		OWGLand::SetDug(Chunk.X, Chunk.Y, Field.IsOpenBelowWater());
	}

	constexpr int32 LayerCount = int32(OWGTerrain::ELayer::Count);
	OWGTerrain::FMesh Layers[LayerCount];
	Field.BuildMesh(OWGSettings::Get(TEXT("EarthDepthMeters")) * 100.0, Layers);

	// Oben dasselbe Material wie der unberuehrte Boden ringsum
	const FVector Center = GetActorLocation() + FVector(OWGTerrain::ChunkSize * 0.5, OWGTerrain::ChunkSize * 0.5, 0.0);
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Center));
	const FName Grounds[LayerCount] = { Biome ? AOWGTestArena::GetGroundAt(*Biome, Center) : FName(), TEXT("Ground_Mud"), TEXT("Rock_Granite") };
	const FLinearColor Colors[LayerCount] = {
		Biome ? FLinearColor(FColor::FromHex(Biome->Color)) : FLinearColor(0.2f, 0.3f, 0.1f),
		FLinearColor(0.16f, 0.09f, 0.05f), FLinearColor(0.25f, 0.25f, 0.27f) };
	for (int32 Layer = 0; Layer < LayerCount; ++Layer)
	{
		if (Layers[Layer].Triangles.IsEmpty())
		{
			Mesh->ClearMeshSection(Layer);
			continue;
		}
		Mesh->CreateMeshSection(Layer, Layers[Layer].Vertices, Layers[Layer].Triangles, Layers[Layer].Normals,
			TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ true);
		if (GetNetMode() != NM_DedicatedServer)
		{
			Mesh->SetMaterial(Layer, OWGSurface::MakeGround(*this, Grounds[Layer], Colors[Layer]));
		}
	}
}
