#include "OWGTestArena.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameState.h"
#include "OWGLand.h"
#include "OWGSurface.h"
#include "OWGTerrainChunk.h"
#include "ProceduralMeshComponent.h"

namespace
{
	constexpr int32 FieldsPerTile = int32(OWGBiomeMap::TileSize / OWGTerrain::ChunkSize);
	constexpr int32 CellsPerTile = int32(OWGBiomeMap::TileSize / OWGLand::Spacing);
	constexpr int32 CellsPerField = CellsPerTile / FieldsPerTile;
	static_assert(OWGTerrain::ChunkSize == OWGLand::FieldSize, "Wasserfelder und Grabwuerfel gehoeren zusammen");

	struct FQuads
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;

		/** Waagerechtes Rechteck, von oben sichtbar */
		void Add(double MinX, double MinY, double MaxX, double MaxY)
		{
			const int32 First = Vertices.Num();
			for (const FVector& Corner : { FVector(MinX, MinY, 0.0), FVector(MaxX, MinY, 0.0), FVector(MinX, MaxY, 0.0), FVector(MaxX, MaxY, 0.0) })
			{
				Vertices.Add(Corner);
				Normals.Add(FVector(0.0, 0.0, 1.0));
			}
			for (const int32 Corner : { 0, 3, 1, 0, 2, 3 })
			{
				Triangles.Add(First + Corner);
			}
		}
	};
}

AOWGTestArena::AOWGTestArena()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = true;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Water = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Water"));
	Water->SetupAttachment(RootComponent);
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);

	SwimFloor = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SwimFloor"));
	SwimFloor->SetupAttachment(RootComponent);
	SwimFloor->SetRelativeLocation(FVector(0.0, 0.0, -OWGLand::SwimDepth));
	SwimFloor->SetVisibility(false);
	SwimFloor->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	// Nicht WorldStatic: Bauen, Graben und Beute suchen den echten Grund.
	SwimFloor->SetCollisionObjectType(ECC_WorldDynamic);
	SwimFloor->SetCollisionResponseToAllChannels(ECR_Ignore);
	SwimFloor->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

	Beyond = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Beyond"));
	Beyond->SetupAttachment(RootComponent);
	Beyond->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Beyond->SetCastShadow(false);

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
		if (OWGTerrain::HasSurface(It->GetChunk()))
		{
			SetHole(It->GetChunk(), true);
		}
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
	}
}

void AOWGTestArena::SetHole(const FIntVector& Chunk, bool bHole)
{
	constexpr int32 Side = FieldsPerTile;
	const int32 X = Chunk.X + OWGBiomeMap::GetSide() * Side / 2;
	const int32 Y = Chunk.Y + OWGBiomeMap::GetSide() * Side / 2;
	if (X < 0 || Y < 0 || X >= OWGBiomeMap::GetSide() * Side || Y >= OWGBiomeMap::GetSide() * Side)
	{
		return;
	}
	if (bHole)
	{
		HoleChunks.Add(OWGTerrain::GetId(Chunk));
	}
	else
	{
		HoleChunks.Remove(OWGTerrain::GetId(Chunk));
	}
	// Offen, solange noch irgendein Wuerfel die Oberflaeche dieser Spalte zeigt
	const FIntPoint Range = OWGTerrain::GetSurfaceRange(Chunk.X, Chunk.Y);
	bool bOpen = false;
	for (int32 Z = Range.X; Z <= Range.Y; ++Z)
	{
		bOpen |= HoleChunks.Contains(OWGTerrain::GetId(FIntVector(Chunk.X, Chunk.Y, Z)));
	}

	const int32 Tile = Y / Side * OWGBiomeMap::GetSide() + X / Side;
	TArray<uint32>& Rows = Holes.FindOrAdd(Tile);
	if (Rows.IsEmpty())
	{
		Rows.SetNumZeroed(Side);
	}
	const uint32 Bit = 1u << (X % Side);
	uint32& Row = Rows[Y % Side];
	if (((Row & Bit) != 0) != bOpen)
	{
		Row ^= Bit;
		ChangedTiles.Add(Tile);
	}
}

void AOWGTestArena::CreateTiles()
{
	const int32 Count = OWGBiomeMap::GetTileCount();
	while (Tiles.Num() < Count)
	{
		// Fester Name und Netzadresse: Der Server nennt in den Bewegungen, auf welchem Bauteil eine Figur steht.
		UProceduralMeshComponent* Tile = NewObject<UProceduralMeshComponent>(this, FName(*FString::Printf(TEXT("Tile%d"), Tiles.Num())));
		Tile->SetNetAddressable();
		Tile->SetupAttachment(RootComponent);
		Tile->SetCollisionProfileName(TEXT("BlockAll"));
		Tile->RegisterComponent();
		Tiles.Add(Tile);
	}
	for (int32 Index = 0; Index < Tiles.Num(); ++Index)
	{
		Tiles[Index]->ClearAllMeshSections();
		Tiles[Index]->SetRelativeLocation(OWGBiomeMap::GetTileCenter(FMath::Min(Index, Count - 1)));
	}
	Sections.Reset();
	Sections.SetNum(Tiles.Num());
	Details.Init(EDetail::None, Count);
}

AOWGTestArena::EDetail AOWGTestArena::GetWantedDetail(int32 Tile) const
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return EDetail::Fine;
	}
	// Zwei Grenzen, damit eine Kachel nicht staendig wechselt, wenn jemand genau am Rand steht
	constexpr double FineDistance = 80000.0;
	constexpr double CoarseDistance = 110000.0;
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Viewer ? Viewer->GetPawn() : nullptr;
	if (!Pawn)
	{
		return EDetail::Coarse;
	}
	const double Distance = FVector::Dist2D(OWGBiomeMap::GetTileCenter(Tile), Pawn->GetActorLocation());
	return Distance < (Details[Tile] == EDetail::Fine ? CoarseDistance : FineDistance) ? EDetail::Fine : EDetail::Coarse;
}

float AOWGTestArena::GetProgress() const
{
	if (BuiltRevision == 0 || BuiltRevision != OWGBiomeMap::GetRevision())
	{
		return 0.f;
	}
	// Es zaehlt die Umgebung. Hat die Figur noch keinen Platz, die ganze Welt.
	int32 Fine = 0;
	int32 FineReady = 0;
	int32 Ready = 0;
	for (int32 Tile = 0; Tile < Details.Num(); ++Tile)
	{
		const bool bFine = GetWantedDetail(Tile) == EDetail::Fine;
		Fine += bFine ? 1 : 0;
		FineReady += bFine && Details[Tile] == EDetail::Fine ? 1 : 0;
		Ready += Details[Tile] != EDetail::None ? 1 : 0;
	}
	return Fine > 0 ? float(FineReady) / float(Fine) : float(Ready) / float(FMath::Max(1, Details.Num()));
}

void AOWGTestArena::RebuildGround(int32 MaxTiles)
{
	if (BuiltRevision != OWGBiomeMap::GetRevision())
	{
		BuiltRevision = OWGBiomeMap::GetRevision();
		BuiltWater = -1;
		CreateTiles();
		if (GetNetMode() != NM_DedicatedServer)
		{
			Holes.Reset();
			HoleChunks.Reset();
			for (TActorIterator<AOWGTerrainChunk> It(GetWorld()); It; ++It)
			{
				It->Refresh();
			}
			BuildBeyond();
		}
	}
	if (BuiltRevision == 0)
	{
		return; // Noch keine Karte
	}

	const APlayerController* Viewer = GetNetMode() == NM_DedicatedServer ? nullptr : GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Viewer ? Viewer->GetPawn() : nullptr;
	const FVector Here = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
	TArray<TPair<double, int32>> Waiting;
	for (int32 Tile = 0; Tile < Details.Num(); ++Tile)
	{
		if (Details[Tile] != GetWantedDetail(Tile) || ChangedTiles.Contains(Tile))
		{
			Waiting.Add(TPair<double, int32>(FVector::Dist2D(OWGBiomeMap::GetTileCenter(Tile), Here), Tile));
		}
	}
	Waiting.Sort([](const TPair<double, int32>& First, const TPair<double, int32>& Second) { return First.Key < Second.Key; });
	for (int32 Index = 0; Index < FMath::Min(MaxTiles, Waiting.Num()); ++Index)
	{
		const int32 Tile = Waiting[Index].Value;
		ChangedTiles.Remove(Tile);
		Details[Tile] = GetWantedDetail(Tile);
		BuildTile(Tile, Details[Tile] == EDetail::Fine);
		bRecolor = true;
	}

	if (BuiltWater != OWGLand::GetWaterRevision())
	{
		BuiltWater = OWGLand::GetWaterRevision();
		BuildWater();
	}
}

FName AOWGTestArena::GetGroundAt(const FOWGBiomeRow& Biome, const FVector& Location)
{
	constexpr double BeachHeight = 120.0;
	constexpr double SteepNormal = 0.8; // etwa 37 Grad
	if (OWGLand::GetHeight(Location.X, Location.Y) < BeachHeight)
	{
		return Biome.Shore;
	}
	return OWGLand::GetNormal(Location.X, Location.Y).Z < SteepNormal ? FName(TEXT("Rock_Granite")) : Biome.Ground;
}

void AOWGTestArena::BuildTile(int32 Tile, bool bFine)
{
	// In der Ferne genuegt ein Fuenfundzwanzigstel der Dreiecke, ohne Kollision und ohne Loecher.
	const int32 Stride = bFine ? 1 : 5;
	constexpr int32 PointsPerSide = CellsPerTile + 1;
	struct FSection
	{
		FGround Ground;
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<int32> Triangles;
		TArray<int32> Known; // Gitterpunkt -> Ecke
	};
	TArray<FSection> Parts;
	const FVector Center = OWGBiomeMap::GetTileCenter(Tile);
	const FVector Corner = Center - FVector(OWGBiomeMap::TileSize * 0.5, OWGBiomeMap::TileSize * 0.5, 0.0);
	const TArray<uint32>* Rows = Holes.Find(Tile);
	const bool bServer = GetNetMode() == NM_DedicatedServer;

	for (int32 Y = 0; Y < CellsPerTile; Y += Stride)
	{
		for (int32 X = 0; X < CellsPerTile; X += Stride)
		{
			if (bFine && Rows && !Rows->IsEmpty() && ((*Rows)[Y / CellsPerField] & (1u << (X / CellsPerField))))
			{
				continue;
			}
			FGround Ground;
			if (!bServer)
			{
				const FVector Middle = Corner + FVector((X + Stride * 0.5) * OWGLand::Spacing, (Y + Stride * 0.5) * OWGLand::Spacing, 0.0);
				Ground.Biome = OWGBiomeMap::GetBiomeAt(Middle);
				const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(Ground.Biome);
				Ground.Texture = Biome ? GetGroundAt(*Biome, Middle) : FName();
			}
			int32 Index = Parts.IndexOfByPredicate([&](const FSection& Part) { return Part.Ground.Biome == Ground.Biome && Part.Ground.Texture == Ground.Texture; });
			if (Index == INDEX_NONE)
			{
				Index = Parts.AddDefaulted();
				Parts[Index].Ground = Ground;
				Parts[Index].Known.Init(INDEX_NONE, PointsPerSide * PointsPerSide);
			}
			FSection& Part = Parts[Index];
			auto GetVertex = [&](int32 PointX, int32 PointY)
			{
				int32& Vertex = Part.Known[PointY * PointsPerSide + PointX];
				if (Vertex == INDEX_NONE)
				{
					FVector Location = Corner + FVector(PointX * OWGLand::Spacing, PointY * OWGLand::Spacing, 0.0);
					Location.Z = OWGLand::GetHeight(Location.X, Location.Y);
					Vertex = Part.Vertices.Add(Location - Center);
					Part.Normals.Add(OWGLand::GetNormal(Location.X, Location.Y));
				}
				return Vertex;
			};
			// Dieselbe Diagonale wie in OWGLand::GetHeight
			const int32 Near = GetVertex(X, Y);
			const int32 Far = GetVertex(X + Stride, Y + Stride);
			for (const int32 Vertex : { Near, Far, GetVertex(X + Stride, Y), Near, GetVertex(X, Y + Stride), Far })
			{
				Part.Triangles.Add(Vertex);
			}
		}
	}

	Tiles[Tile]->ClearAllMeshSections();
	Sections[Tile].Reset();
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		Tiles[Tile]->CreateMeshSection(Index, Parts[Index].Vertices, Parts[Index].Triangles, Parts[Index].Normals,
			TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ bFine);
		Sections[Tile].Add(Parts[Index].Ground);
	}
}

void AOWGTestArena::BuildWater()
{
	// Moeglichst wenige Rechtecke: gleiche Zeilen zusammen, darin zusammenhaengende Felder
	const int32 Half = OWGLand::GetHalfFields();
	auto IsSameRow = [Half](int32 First, int32 Second)
	{
		for (int32 X = -Half; X < Half; ++X)
		{
			if (OWGLand::IsWetField(X, First) != OWGLand::IsWetField(X, Second))
			{
				return false;
			}
		}
		return true;
	};
	FQuads Quads;
	constexpr double Size = OWGLand::FieldSize;
	for (int32 FirstRow = -Half; FirstRow < Half;)
	{
		int32 EndRow = FirstRow + 1;
		while (EndRow < Half && IsSameRow(EndRow, FirstRow))
		{
			++EndRow;
		}
		for (int32 First = -Half; First < Half;)
		{
			if (!OWGLand::IsWetField(First, FirstRow))
			{
				++First;
				continue;
			}
			int32 End = First + 1;
			while (End < Half && OWGLand::IsWetField(End, FirstRow))
			{
				++End;
			}
			Quads.Add(First * Size, FirstRow * Size, End * Size, EndRow * Size);
			First = End;
		}
		FirstRow = EndRow;
	}
	// Etwas ueber den Rand hinaus: Bis der Server jemanden auf die andere Seite setzt, schwimmt er noch ein Stueck weiter.
	constexpr double Margin = 20000.0;
	const double Edge = Half * Size;
	FQuads Floor = Quads;
	Floor.Add(-Edge - Margin, -Edge - Margin, Edge + Margin, -Edge);
	Floor.Add(-Edge - Margin, Edge, Edge + Margin, Edge + Margin);
	Floor.Add(-Edge - Margin, -Edge, -Edge, Edge);
	Floor.Add(Edge, -Edge, Edge + Margin, Edge);
	SwimFloor->ClearAllMeshSections();
	SwimFloor->CreateMeshSection(0, Floor.Vertices, Floor.Triangles, Floor.Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ true);
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Ausserhalb der Welt geht das Meer bis zum Horizont weiter.
	constexpr double Horizon = 1000000.0;
	Quads.Add(-Horizon, -Horizon, Horizon, -Edge);
	Quads.Add(-Horizon, Edge, Horizon, Horizon);
	Quads.Add(-Horizon, -Edge, -Edge, Edge);
	Quads.Add(Edge, -Edge, Horizon, Edge);
	Water->ClearAllMeshSections();
	Water->CreateMeshSection(0, Quads.Vertices, Quads.Triangles, Quads.Normals, TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
	Water->SetMaterial(0, OWGSurface::MakeWater(*this));
}

void AOWGTestArena::BuildBeyond()
{
	// Hinter dem Rand sieht man schon die Kueste der anderen Seite. Nur zum Anschauen, grob und ohne Baeume.
	constexpr double Step = 1600.0;
	constexpr double Reach = 100000.0;
	constexpr double SeenDepth = -600.0; // tiefer verdeckt es das Wasser
	const int32 Side = FMath::RoundToInt32((OWGBiomeMap::GetHalfSize() + Reach) * 2.0 / Step);
	auto GetHeight = [](const FVector& Location)
	{
		const FVector There = OWGBiomeMap::Wrap(Location);
		return OWGLand::GetHeight(There.X, There.Y);
	};
	struct FSection
	{
		FName Biome;
		TArray<FVector> Vertices;
		TArray<FVector> Normals;
		TArray<int32> Triangles;
	};
	TArray<FSection> Parts;
	for (int32 Y = 0; Y < Side; ++Y)
	{
		for (int32 X = 0; X < Side; ++X)
		{
			const FVector Corner(X * Step - OWGBiomeMap::GetHalfSize() - Reach, Y * Step - OWGBiomeMap::GetHalfSize() - Reach, 0.0);
			const FVector Middle = Corner + FVector(Step * 0.5, Step * 0.5, 0.0);
			const FVector Offsets[] = { FVector(0.0, 0.0, 0.0), FVector(Step, Step, 0.0), FVector(Step, 0.0, 0.0), FVector(0.0, Step, 0.0) };
			const bool bInside = FMath::Abs(Middle.X) < OWGBiomeMap::GetHalfSize() && FMath::Abs(Middle.Y) < OWGBiomeMap::GetHalfSize();
			if (bInside || GetHeight(Middle) < SeenDepth)
			{
				continue;
			}
			const FName Biome = OWGBiomeMap::GetBiomeAt(OWGBiomeMap::Wrap(Middle));
			int32 Index = Parts.IndexOfByPredicate([&](const FSection& Part) { return Part.Biome == Biome; });
			if (Index == INDEX_NONE)
			{
				Index = Parts.AddDefaulted();
				Parts[Index].Biome = Biome;
			}
			FSection& Part = Parts[Index];
			const int32 First = Part.Vertices.Num();
			for (const FVector& Offset : Offsets)
			{
				FVector Location = Corner + Offset;
				Location.Z = GetHeight(Location);
				const FVector There = OWGBiomeMap::Wrap(Location);
				Part.Vertices.Add(Location);
				Part.Normals.Add(OWGLand::GetNormal(There.X, There.Y));
			}
			for (const int32 Vertex : { 0, 1, 2, 0, 3, 1 })
			{
				Part.Triangles.Add(First + Vertex);
			}
		}
	}
	Beyond->ClearAllMeshSections();
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		Beyond->CreateMeshSection(Index, Parts[Index].Vertices, Parts[Index].Triangles, Parts[Index].Normals,
			TArray<FVector2D>(), TArray<FColor>(), TArray<FProcMeshTangent>(), /*bCreateCollision*/ false);
		if (const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(Parts[Index].Biome))
		{
			Beyond->SetMaterial(Index, GetGround(Biome->bOpenWater ? Biome->Shore : Biome->Ground, Biome->Color));
		}
	}
}

UMaterialInterface* AOWGTestArena::GetGround(FName Texture, const FString& Color)
{
	// Ohne Fototextur zaehlt die Farbe, dann braucht jede Farbe ihr eigenes Material.
	const FName Key(*(Texture.ToString() + TEXT("_") + Color));
	TObjectPtr<UMaterialInterface>& Material = Materials.FindOrAdd(Key);
	if (!Material)
	{
		Material = OWGSurface::MakeGround(*this, Texture, FLinearColor(FColor::FromHex(Color)));
	}
	return Material;
}

void AOWGTestArena::ColorTiles()
{
	const FString SnowColor = TEXT("EEF1F6");
	const FString SandColor = TEXT("C8B48A");
	const FString RockColor = TEXT("77777A");
	for (int32 Tile = 0; Tile < Sections.Num(); ++Tile)
	{
		for (int32 Index = 0; Index < Sections[Tile].Num(); ++Index)
		{
			const FGround& Ground = Sections[Tile][Index];
			const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(Ground.Biome);
			if (!Biome)
			{
				continue;
			}
			// Am Strand bleibt kein Schnee liegen, am Steilhang schaut der Fels heraus.
			const bool bSnow = Ground.Texture == Biome->Ground && Biome->Ground != Biome->Shore && !Biome->bOpenWater
				&& OWGWeather::GetAirTemperature(*Biome, ShownSeason, false) <= 0.f;
			Tiles[Tile]->SetMaterial(Index, bSnow ? GetGround(TEXT("Ground_Snow"), SnowColor)
				: GetGround(Ground.Texture, Ground.Texture == Biome->Shore ? SandColor : Ground.Texture == Biome->Ground ? Biome->Color : RockColor));
		}
	}
}

void AOWGTestArena::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Der Weltcode kann vor oder nach dem Boden ankommen. Ohne ihn stuende hier noch die Karte des vorigen Servers.
	AOWGGameState* WorldState = GetWorld()->GetGameState<AOWGGameState>();
	if (!WorldState || WorldState->GetWorldCode().IsEmpty())
	{
		return;
	}
	constexpr int32 TilesPerFrame = 2;
	RebuildGround(TilesPerFrame);
	const int32 Season = int32(WorldState->GetSeason());
	if (bRecolor || ShownSeason != Season)
	{
		bRecolor = false;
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
		CoverCheckIn -= DeltaSeconds;
		if (Pawn && CoverCheckIn <= 0.f)
		{
			CoverCheckIn = 0.5f;
			UpdateCover(Pawn->GetActorLocation());
		}
		const FOWGWeather Weather = State->GetWeather(Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector);
		constexpr float ClearSun = 10.f;
		// 1 = senkrecht oben, unter 0 = unter dem Horizont. Der Uebergang in der Daemmerung ist weich.
		const float SunHeight = float(FMath::Sin(FMath::DegreesToRadians(-SunPitch)));
		const float Day = FMath::Clamp(SunHeight * 8.f + 0.5f, 0.f, 1.f);
		const float MoonLight = OWGSettings::Get(TEXT("MoonLight"));
		Sun->SetIntensity(Day * (ClearSun * (1.f - 0.85f * Weather.Clouds) + Flash * 40.f));
		Moon->SetIntensity((1.f - Day) * (MoonLight * (1.f - 0.6f * Weather.Clouds) + Flash * 40.f));
		// Unter Wasser sieht man nicht weit.
		const APlayerCameraManager* Camera = Player ? Player->PlayerCameraManager : nullptr;
		const FVector Eye = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
		const bool bUnderWater = Eye.Z < 0.0 && OWGLand::IsWetField(FMath::FloorToInt32(Eye.X / OWGLand::FieldSize), FMath::FloorToInt32(Eye.Y / OWGLand::FieldSize));
		Fog->SetFogDensity(bUnderWater ? 0.4f : 0.005f + 0.15f * FMath::Max3(Weather.Fog, Weather.Sand, Weather.Rain * 0.3f));
	}
}

void AOWGTestArena::UpdateCover(const FVector& Center)
{
	constexpr double MoveBeforeUpdate = 1200.0;
	const double Reach = OWGSettings::Get(TEXT("GroundCoverMeters")) * 100.0;
	const double Density = OWGSettings::Get(TEXT("GroundCoverDensity"));

	// Unter Haeusern und in Gruben waechst nichts.
	TSet<int32> HoleFields;
	for (TActorIterator<AOWGTerrainChunk> It(GetWorld()); It; ++It)
	{
		HoleFields.Add(It->GetChunk().Y * 4096 + It->GetChunk().X);
	}
	TArray<TPair<FVector, double>> Obstacles;
	int32 Count = HoleChunks.Num();
	for (TActorIterator<AOWGBuilding> It(GetWorld()); It; ++It)
	{
		++Count;
		const FOWGBuildableRow* Row = It->GetRow();
		if (Row && FVector::Dist2D(It->GetActorLocation(), Center) < Reach + MoveBeforeUpdate)
		{
			Obstacles.Add(TPair<FVector, double>(It->GetActorLocation(), FMath::Max(Row->SizeX, Row->SizeY) * 60.0 + 20.0));
		}
	}
	if (FVector::Dist2D(Center, CoverCenter) < MoveBeforeUpdate && Count == CoverObstacles && CoverSeason == ShownSeason)
	{
		return;
	}
	CoverCenter = Center;
	CoverObstacles = Count;
	CoverSeason = ShownSeason;

	TMap<FName, TArray<FTransform>> Places;
	const int32 FieldX0 = FMath::FloorToInt32((Center.X - Reach) / OWGLand::FieldSize);
	const int32 FieldX1 = FMath::FloorToInt32((Center.X + Reach) / OWGLand::FieldSize);
	const int32 FieldY0 = FMath::FloorToInt32((Center.Y - Reach) / OWGLand::FieldSize);
	const int32 FieldY1 = FMath::FloorToInt32((Center.Y + Reach) / OWGLand::FieldSize);
	for (int32 FieldY = FieldY0; FieldY <= FieldY1; ++FieldY)
	{
		for (int32 FieldX = FieldX0; FieldX <= FieldX1; ++FieldX)
		{
			const FVector Corner(FieldX * OWGLand::FieldSize, FieldY * OWGLand::FieldSize, 0.0);
			const FVector Middle = Corner + FVector(OWGLand::FieldSize * 0.5, OWGLand::FieldSize * 0.5, 0.0);
			const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Middle));
			const bool bHole = HoleFields.Contains(FieldY * 4096 + FieldX);
			if (!Biome || bHole || FVector::Dist2D(Middle, Center) > Reach || OWGWeather::GetAirTemperature(*Biome, ShownSeason, false) <= 0.f)
			{
				continue;
			}
			// Derselbe Platz ergibt immer dieselben Pflanzen, egal von wo man kommt.
			FRandomStream Random(FieldX * 73856093 ^ FieldY * 19349663);
			for (const TPair<FName, int32>& Plant : Biome->Cover)
			{
				for (int32 Index = 0; Index < FMath::RoundToInt32(Plant.Value * Density); ++Index)
				{
					FVector Place = Corner + FVector(Random.FRand() * OWGLand::FieldSize, Random.FRand() * OWGLand::FieldSize, 0.0);
					const double Yaw = Random.FRand() * 360.0;
					const double Size = 0.7 + Random.FRand() * 0.7;
					Place.Z = OWGLand::GetHeight(Place.X, Place.Y);
					const bool bBlocked = Obstacles.ContainsByPredicate([&](const TPair<FVector, double>& Obstacle)
					{
						return FVector::Dist2D(Obstacle.Key, Place) < Obstacle.Value && FMath::Abs(Obstacle.Key.Z - Place.Z) < 300.0;
					});
					constexpr double DryHeight = 60.0;
					constexpr double MinNormal = 0.8;
					if (!bBlocked && Place.Z > DryHeight && OWGLand::GetNormal(Place.X, Place.Y).Z > MinNormal)
					{
						Places.FindOrAdd(Plant.Key).Add(FTransform(FRotator(0.0, Yaw, 0.0), Place - FVector(0.0, 0.0, 3.0), FVector(Size, Size, Size)));
					}
				}
			}
		}
	}

	for (const TPair<FName, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& Pair : Covers)
	{
		Pair.Value->ClearInstances();
	}
	for (const TPair<FName, TArray<FTransform>>& Pair : Places)
	{
		TObjectPtr<UHierarchicalInstancedStaticMeshComponent>& Cover = Covers.FindOrAdd(Pair.Key);
		if (!Cover)
		{
			UStaticMesh* Mesh = OWGSurface::FindModel(Pair.Key);
			if (!Mesh)
			{
				Covers.Remove(Pair.Key);
				continue;
			}
			Cover = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
			Cover->SetupAttachment(RootComponent);
			Cover->SetStaticMesh(Mesh);
			Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Cover->SetCastShadow(false);
			Cover->SetCullDistances(int32(Reach * 0.7), int32(Reach));
			Cover->RegisterComponent();
		}
		Cover->AddInstances(Pair.Value, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
	}
}

void AOWGTestArena::ShowLightning(const FVector&)
{
	Flash = 1.f;
}
