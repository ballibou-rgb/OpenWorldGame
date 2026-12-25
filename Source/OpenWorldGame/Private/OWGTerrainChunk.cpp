#include "OWGTerrainChunk.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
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
	if (Chunk.Z != 0)
	{
		return; // Nur dieser Wuerfel enthaelt die Oberflaeche.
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

	constexpr int32 LayerCount = int32(OWGTerrain::ELayer::Count);
	OWGTerrain::FMesh Layers[LayerCount];
	Field.BuildMesh(OWGSettings::Get(TEXT("EarthDepthMeters")) * 100.0, Layers);

	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(GetActorLocation() + FVector(1.0, 1.0, 0.0)));
	const FLinearColor Colors[LayerCount] = {
		Biome ? FLinearColor(FColor::FromHex(Biome->Color)) : FLinearColor(0.2f, 0.3f, 0.1f),
		FLinearColor(0.16f, 0.09f, 0.05f), FLinearColor(0.25f, 0.25f, 0.27f) };
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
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
			UMaterialInstanceDynamic* Colored = UMaterialInstanceDynamic::Create(Material, this);
			Colored->SetVectorParameterValue(TEXT("Color"), Colors[Layer]);
			Mesh->SetMaterial(Layer, Colored);
		}
	}
}
