#include "OWGBuilding.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "UObject/ConstructorHelpers.h"

AOWGBuilding::AOWGBuilding()
{
	bReplicates = true;
	NetDormancy = DORM_DormantAll;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	CropMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Crop"));
	CropMesh->SetupAttachment(RootComponent);
	CropMesh->SetStaticMesh(Cone.Object);
	CropMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CropMesh->SetVisibility(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(RootComponent);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetLightColor(FLinearColor(1.f, 0.55f, 0.2f));
	Light->SetAttenuationRadius(1500.f);
	Light->SetVisibility(false);
}

void AOWGBuilding::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGBuilding, Type);
	DOREPLIFETIME(AOWGBuilding, Crop);
	DOREPLIFETIME(AOWGBuilding, bLit);
	DOREPLIFETIME(AOWGBuilding, bRipe);
}

const FOWGBuildableRow* AOWGBuilding::GetRow() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGBuildableRow>(Data.Buildables, Type);
}

void AOWGBuilding::InitBuilding(const FOWGBuildingRecord& InRecord)
{
	Type = InRecord.Type;
	OnRep_Type();
	SetRecord(InRecord);
}

void AOWGBuilding::SetRecord(const FOWGBuildingRecord& NewRecord)
{
	Record = NewRecord;
	UpdateTimedState();
}

void AOWGBuilding::UpdateTimedState()
{
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	const bool bNewLit = Record.FuelUntil > Now;
	const bool bNewRipe = !Record.Crop.IsNone() && Record.RipeAt <= Now;
	if (bNewLit != bLit || bNewRipe != bRipe || Record.Crop != Crop)
	{
		bLit = bNewLit;
		bRipe = bNewRipe;
		Crop = Record.Crop;
		OnRep_State();
		FlushNetDormancy();
	}
}

void AOWGBuilding::OnRep_Type()
{
	const FOWGBuildableRow* Row = GetRow();
	if (!Row)
	{
		return;
	}

	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Row->Mesh));
	Mesh->SetRelativeScale3D(FVector(Row->SizeX, Row->SizeY, Row->SizeZ));
	Mesh->SetRelativeLocation(FVector(0.f, 0.f, Row->SizeZ * 50.f));
	Light->SetRelativeLocation(FVector(0.f, 0.f, Row->SizeZ * 100.f + 40.f));

	if (GetNetMode() != NM_DedicatedServer)
	{
		if (UMaterialInstanceDynamic* Material = Mesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Row->Color)));
		}
	}
}

void AOWGBuilding::OnRep_State()
{
	Light->SetVisibility(bLit);

	CropMesh->SetVisibility(!Crop.IsNone());
	CropMesh->SetRelativeScale3D(bRipe ? FVector(1.8f, 1.8f, 1.2f) : FVector(1.2f, 1.2f, 0.4f));
	CropMesh->SetRelativeLocation(FVector(0.f, 0.f, bRipe ? 60.f : 25.f));
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (UMaterialInstanceDynamic* Material = CropMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"),
				bRipe ? FLinearColor(0.7f, 0.5f, 0.05f) : FLinearColor(0.1f, 0.35f, 0.05f));
		}
	}
}
