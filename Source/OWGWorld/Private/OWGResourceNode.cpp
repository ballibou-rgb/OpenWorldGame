#include "OWGResourceNode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"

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
}

void AOWGResourceNode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGResourceNode, NodeType);
	DOREPLIFETIME(AOWGResourceNode, bDepleted);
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
	Trunk->SetRelativeScale3D(FVector(Row->Width, Row->Width, Row->Height));
	Trunk->SetRelativeLocation(FVector(0.f, 0.f, Row->Height * 50.f));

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
		if (UMaterialInstanceDynamic* Material = Trunk->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Row->Color)));
		}
		// Nur Baeume haben eine Krone.
		if (UMaterialInstanceDynamic* Material = Row->bIsTree ? Crown->CreateAndSetMaterialInstanceDynamic(0) : nullptr)
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Row->CrownColor)));
		}
	}
}

void AOWGResourceNode::OnRep_Depleted()
{
	if (HasActorBegunPlay())
	{
		ShowDepleted(/*bAnimate*/ true);
	}
}

void AOWGResourceNode::ShowDepleted(bool bAnimate)
{
	const FOWGResourceNodeRow* Row = GetRow();
	SetActorEnableCollision(!bDepleted);
	FallAngle = 0.f;
	Pivot->SetRelativeRotation(FRotator::ZeroRotator);

	const bool bFall = bDepleted && bAnimate && Row && Row->bIsTree && GetNetMode() != NM_DedicatedServer;
	Trunk->SetVisibility(!bDepleted || bFall);
	Crown->SetVisibility((!bDepleted || bFall) && Row && Row->bIsTree);
	SetActorTickEnabled(bFall);
}

void AOWGResourceNode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Der Baum kippt immer schneller und verschwindet, wenn er liegt.
	FallAngle += (10.f + FallAngle * 2.f) * DeltaSeconds;
	Pivot->SetRelativeRotation(FRotator(-FMath::Min(FallAngle, 90.f), 0.f, 0.f));
	if (FallAngle >= 90.f)
	{
		Trunk->SetVisibility(false);
		Crown->SetVisibility(false);
		SetActorTickEnabled(false);
	}
}
