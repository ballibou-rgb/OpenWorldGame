#include "OWGResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGDebris.h"
#include "OWGSurface.h"

namespace
{
	constexpr float ShakeSeconds = 0.25f;
	/** Anteil des Stamms, der nach dem Faellen stehen bleibt */
	constexpr float StumpShare = 0.08f;

	/** Aus der Stelle berechnet, damit jeder Baum etwas anders aussieht, aber fuer alle Spieler gleich */
	uint32 GetPlaceNumber(const FVector& Location)
	{
		return uint32(FMath::RoundToInt32(Location.X)) * 73856093u ^ uint32(FMath::RoundToInt32(Location.Y)) * 19349663u;
	}

	FLinearColor ReadColor(const FString& Hex)
	{
		return FLinearColor(FColor::FromHex(Hex));
	}
}

AOWGResourceNode::AOWGResourceNode()
{
	bReplicates = true;
	// Rohstoffe aendern sich selten: ruhend kosten sie den Server keine Netzwerkzeit.
	NetDormancy = DORM_DormantAll;
	// Es gibt Tausende davon: Einmal pro Sekunde pruefen genuegt, Aenderungen gehen mit ForceNetUpdate sofort raus.
	SetNetUpdateFrequency(1.f);
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(RootComponent);

	Trunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trunk"));
	Trunk->SetupAttachment(Pivot);
	// WorldStatic, damit die Objektsuche des Servers den Rohstoff findet
	Trunk->SetCollisionProfileName(TEXT("BlockAll"));

	Crown = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crown"));
	Crown->SetupAttachment(Pivot);
	Crown->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Crown->SetVisibility(false);

	Look = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Look"));
	Look->SetupAttachment(Pivot);
	Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look->SetVisibility(false);
}

void AOWGResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGResourceNode, NodeType);
	DOREPLIFETIME(AOWGResourceNode, bDepleted);
	DOREPLIFETIME(AOWGResourceNode, Hits);
}

const FOWGResourceNodeRow* AOWGResourceNode::GetRow() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGResourceNodeRow>(Data.ResourceNodes, NodeType);
}

void AOWGResourceNode::InitNode(const FString& InNodeId, FName InNodeType, bool bInDepleted)
{
	NodeId = InNodeId;
	NodeType = InNodeType;
	bDepleted = bInDepleted;
	Health = GetRow()->Health;
	if (GetRow()->bIsTree)
	{
		SetNetCullDistanceSquared(FMath::Square(OWGSettings::Get(TEXT("TreeSightMeters")) * 100.f));
	}
	OnRep_NodeType();
}

void AOWGResourceNode::BeginPlay()
{
	Super::BeginPlay();
	// Wer spaeter dazukommt, sieht bereits gefaellte Baeume nicht noch einmal fallen.
	ShowDepleted(/*bAnimate*/ false);
}

void AOWGResourceNode::ApplyDamage(int32 Damage)
{
	Health = FMath::Max(0, Health - Damage);
	++Hits;
	FlushNetDormancy();
	ForceNetUpdate();
}

void AOWGResourceNode::SetDepleted(bool bNewDepleted)
{
	bDepleted = bNewDepleted;
	Health = bDepleted ? 0 : GetRow()->Health;
	ShowDepleted(/*bAnimate*/ true);
	FlushNetDormancy();
	ForceNetUpdate();
}

void AOWGResourceNode::OnRep_NodeType()
{
	const FOWGResourceNodeRow* Row = GetRow();
	if (!Row)
	{
		return;
	}

	// Die Engine-Grundformen sind 1 m gross und in der Mitte zentriert.
	Trunk->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Row->Mesh));
	SetTrunkHeight(Row->Height);

	if (Row->bIsTree)
	{
		// Die Krone sitzt etwas ueber dem Stammende, damit sie ihn umschliesst.
		Crown->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Row->CrownMesh));
		Crown->SetVisibility(true);
		Crown->SetRelativeScale3D(FVector(Row->CrownWidth, Row->CrownWidth, Row->CrownHeight));
		Crown->SetRelativeLocation(FVector(0.f, 0.f, (Row->Height + Row->CrownHeight * 0.3f) * 100.f));
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		OWGSurface::SetColor(*Trunk, Row->Color);
		// Nur Baeume haben eine Krone.
		if (Row->bIsTree)
		{
			OWGSurface::SetColor(*Crown, Row->CrownColor);
		}
		UpdateLook();
	}
}

void AOWGResourceNode::UpdateLook()
{
	const FOWGResourceNodeRow* Row = GetRow();
	if (Row->Look.IsEmpty() && !OWGSurface::FindProp(NodeType, FName()))
	{
		return;
	}
	const uint32 Place = GetPlaceNumber(GetActorLocation());
	bHasLook = OWGSurface::FindProp(NodeType, FName()) || OWGSurface::FindModel(Row->Look[int32(Place % uint32(Row->Look.Num()))]);
	if (!bHasLook)
	{
		return;
	}
	ShowDepleted(/*bAnimate*/ false);
	Look->SetRelativeRotation(FRotator(0.0, double(Place / 11u % 360u), 0.0));
	if (Row->RequiredTool == EOWGToolType::Pickaxe && !OWGSurface::FindProp(NodeType, FName()))
	{
		// Erze erkennt man an ihrer Farbe, sonst saehen alle Felsen gleich aus.
		constexpr float Strength = 0.7f;
		const FLinearColor Ore = ReadColor(Row->Color);
		const float Brightest = FMath::Max3(Ore.R, Ore.G, FMath::Max(Ore.B, 0.08f));
		const FLinearColor Tint = FMath::Lerp(FLinearColor::White, Ore * (1.3f / Brightest), Strength);
		for (int32 Index = 0; Index < Look->GetNumMaterials(); ++Index)
		{
			if (UMaterialInstanceDynamic* Material = Look->CreateDynamicMaterialInstance(Index))
			{
				Material->SetVectorParameterValue(TEXT("Tint"), Tint);
			}
		}
	}
}

bool AOWGResourceNode::SetLook(FName Model, float Height)
{
	// Ein eigenes Modell dieser Pflanze geht den Scans vor, nur der Stumpf bleibt.
	UStaticMesh* Own = Model == TEXT("Stump_A") ? nullptr : OWGSurface::FindProp(NodeType, FName());
	UStaticMesh* Mesh = Own ? Own : OWGSurface::FindModel(Model);
	if (!Mesh)
	{
		return false;
	}
	// Die Scans sind verschieden gross und liegen nicht immer auf ihrem Nullpunkt.
	const FBox Bounds = Mesh->GetBoundingBox();
	const double Scale = Height * 100.0 / FMath::Max(1.0, Bounds.GetSize().Z);
	Look->SetStaticMesh(Mesh);
	Look->SetRelativeScale3D(FVector(Scale, Scale, Scale));
	Look->SetRelativeLocation(FVector(0.0, 0.0, -Bounds.Min.Z * Scale));
	return true;
}

void AOWGResourceNode::ShowShape(bool bTrunk, bool bCrown, bool bStump)
{
	const FOWGResourceNodeRow* Row = GetRow();
	Trunk->SetVisibility(bTrunk && !bHasLook);
	Crown->SetVisibility(bCrown && !bHasLook);
	if (!bHasLook)
	{
		return;
	}
	const uint32 Place = GetPlaceNumber(GetActorLocation());
	const FName Whole = Row->Look.IsEmpty() ? FName() : Row->Look[int32(Place % uint32(Row->Look.Num()))];
	const bool bFound = bStump ? SetLook(TEXT("Stump_A"), FMath::Clamp(Row->Width, 0.4f, 0.9f))
		: SetLook(Whole, Row->LookHeight * (0.85f + float(Place / 7u % 100u) * 0.003f));
	Look->SetVisibility(bTrunk && bFound);
}

void AOWGResourceNode::OnRep_Depleted()
{
	if (HasActorBegunPlay())
	{
		ShowDepleted(/*bAnimate*/ true);
	}
}

void AOWGResourceNode::OnRep_Hits()
{
	const FOWGResourceNodeRow* Row = GetRow();
	if (!HasActorBegunPlay() || !Row || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	ShakeTime = ShakeSeconds;
	SetActorTickEnabled(true);

	// Holzspaene oder Steinsplitter dort, wo ein Mensch hinschlaegt
	FOWGBurst Chips;
	Chips.Color = ReadColor(Row->Color);
	Chips.Count = 8;
	Chips.Size = 6.f;
	Chips.Radius = Row->Width * 50.f;
	Chips.bFlat = Row->bIsTree;
	Chips.Ground = GetActorLocation().Z;
	AOWGDebris::Burst(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, FMath::Min(100.f, Row->Height * 60.f)), Chips);
	if (Row->bIsTree)
	{
		BurstLeaves(Row->Height + Row->CrownHeight * 0.3f, 4);
	}
}

void AOWGResourceNode::SetTrunkHeight(float Height)
{
	const FOWGResourceNodeRow* Row = GetRow();
	Trunk->SetRelativeScale3D(FVector(Row->Width, Row->Width, Height));
	Trunk->SetRelativeLocation(FVector(0.f, 0.f, Height * 50.f));
}

FVector AOWGResourceNode::GetPointOnTree(float Height) const
{
	const FRotator Tilt(-FMath::Min(FallAngle, 90.f), FallYaw, 0.f);
	return GetActorLocation() + Tilt.RotateVector(FVector(0.0, 0.0, Height * 100.0));
}

void AOWGResourceNode::BurstLeaves(float Height, int32 Count) const
{
	const FOWGResourceNodeRow* Row = GetRow();
	FOWGBurst Leaves;
	Leaves.Color = ReadColor(Row->CrownColor);
	Leaves.Count = Count;
	Leaves.Size = 10.f;
	Leaves.Radius = Row->CrownWidth * 45.f;
	Leaves.Speed = 120.f;
	Leaves.Gravity = 0.15f;
	Leaves.bFlat = true;
	Leaves.Ground = GetActorLocation().Z;
	AOWGDebris::Burst(GetWorld(), GetPointOnTree(Height), Leaves);
}

void AOWGResourceNode::ShowDepleted(bool bAnimate)
{
	const FOWGResourceNodeRow* Row = GetRow();
	SetActorEnableCollision(!bDepleted);
	FallAngle = 0.f;
	ShakeTime = 0.f;
	NextLeaves = 0.f;
	Pivot->SetRelativeRotation(FRotator::ZeroRotator);
	if (!Row)
	{
		return;
	}

	const bool bShow = bDepleted && bAnimate && GetNetMode() != NM_DedicatedServer;
	const bool bFall = bShow && Row->bIsTree;
	const bool bStump = bDepleted && !bFall && Row->bIsTree;
	SetTrunkHeight(bStump ? Row->Height * StumpShare : Row->Height);
	ShowShape(!bDepleted || Row->bIsTree, (!bDepleted || bFall) && Row->bIsTree, bStump);
	SetActorTickEnabled(bFall);

	if (bFall)
	{
		// Aus der Stelle berechnet, damit der Baum bei allen in dieselbe Richtung faellt
		const FVector Location = GetActorLocation();
		FallYaw = float(FMath::Fmod(FMath::Abs(Location.X * 0.37 + Location.Y * 0.73), 360.0));
	}
	else if (bShow)
	{
		FOWGBurst Pieces;
		Pieces.Color = ReadColor(Row->Color);
		Pieces.Count = 14;
		Pieces.Size = FMath::Clamp(Row->Width * 22.f, 6.f, 30.f);
		Pieces.Radius = Row->Width * 45.f;
		Pieces.Ground = GetActorLocation().Z;
		AOWGDebris::Burst(GetWorld(), GetActorLocation() + FVector(0.0, 0.0, Row->Height * 40.f), Pieces);
	}
}

void AOWGResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const FOWGResourceNodeRow* Row = GetRow();
	if (!Row)
	{
		return;
	}

	if (!bDepleted)
	{
		// Nach einem Schlag kurz zittern
		ShakeTime = FMath::Max(0.f, ShakeTime - DeltaSeconds);
		const float Tilt = float(FMath::Sin(ShakeTime * 60.0)) * 1.5f * ShakeTime / ShakeSeconds;
		Pivot->SetRelativeRotation(FRotator(Tilt, 0.f, 0.f));
		SetActorTickEnabled(ShakeTime > 0.f);
		return;
	}

	// Der Baum kippt immer schneller, verliert dabei Laub und schlaegt am Ende auf.
	FallAngle += (10.f + FallAngle * 2.f) * DeltaSeconds;
	Pivot->SetRelativeRotation(FRotator(-FMath::Min(FallAngle, 90.f), FallYaw, 0.f));
	const float CrownMiddle = Row->Height + Row->CrownHeight * 0.3f;
	NextLeaves -= DeltaSeconds;
	if (NextLeaves <= 0.f)
	{
		NextLeaves = 0.2f;
		BurstLeaves(CrownMiddle, 4);
	}
	if (FallAngle < 90.f)
	{
		return;
	}

	BurstLeaves(CrownMiddle, 24);
	FOWGBurst Dust;
	Dust.Color = FLinearColor(0.35f, 0.28f, 0.2f);
	Dust.Count = 6;
	Dust.Size = 10.f;
	Dust.Radius = 60.f;
	Dust.Speed = 200.f;
	Dust.Ground = GetActorLocation().Z;
	for (const float Share : { 0.35f, 0.7f, 1.f })
	{
		AOWGDebris::Burst(GetWorld(), GetPointOnTree(Row->Height * Share), Dust);
	}
	// Es bleibt ein Stumpf, bis der Baum nachwaechst.
	FallAngle = 0.f;
	Pivot->SetRelativeRotation(FRotator::ZeroRotator);
	SetTrunkHeight(Row->Height * StumpShare);
	ShowShape(true, false, /*bStump*/ true);
	SetActorTickEnabled(false);
}
