#include "OWGMaster.h"

#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGLand.h"
#include "OWGSurface.h"

namespace
{
	constexpr double HalfHeight = 90.0;
}

AOWGMaster::AOWGMaster()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	NetDormancy = DORM_DormantAll; // aendert sich nie
	// Den Rauch soll man von weitem sehen.
	SetNetCullDistanceSquared(FMath::Square(60000.f));

	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	Capsule->InitCapsuleSize(40.f, float(HalfHeight));
	Capsule->SetCollisionProfileName(TEXT("BlockAll"));
	RootComponent = Capsule;

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetMobility(EComponentMobility::Movable);
	Glow->SetLightColor(FLinearColor(1.f, 0.5f, 0.2f));
	Glow->SetAttenuationRadius(2500.f);
	Glow->SetRelativeLocation(FVector(250.0, 0.0, 120.0));
}

void AOWGMaster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGMaster, Profession);
}

const FOWGMasterRow* AOWGMaster::GetRow() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGMasterRow>(Data.Masters, Profession);
}

void AOWGMaster::InitMaster(FName InProfession)
{
	Profession = InProfession;
	OnRep_Profession();
}

void AOWGMaster::OnRep_Profession()
{
	const FOWGMasterRow* Row = GetRow();
	if (!Row || GetNetMode() == NM_DedicatedServer || Body->GetStaticMesh())
	{
		return;
	}
	if (UStaticMesh* Figure = OWGSurface::FindProp(FName(*(TEXT("Master") + Profession.ToString())), FName()))
	{
		Body->SetStaticMesh(Figure);
		Body->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
	}
	else
	{
		Body->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
		Body->SetRelativeScale3D(FVector(0.6, 0.6, 1.8));
		OWGSurface::SetColor(*Body, Row->Color);
	}
	for (int32 Index = 0; Index < Row->Props.Num(); ++Index)
	{
		AddProp(Row->Props[Index], Index);
	}
	constexpr int32 Puffs = 9;
	for (int32 Index = 0; Index < Puffs; ++Index)
	{
		UStaticMeshComponent* Puff = NewObject<UStaticMeshComponent>(this);
		Puff->SetupAttachment(RootComponent);
		Puff->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		Puff->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Puff->SetCastShadow(false);
		Puff->RegisterComponent();
		OWGSurface::SetColor(*Puff, Row->SmokeColor);
		Smoke.Add(Puff);
	}
}

void AOWGMaster::AddProp(FName Buildable, int32 Index)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, Buildable);
	if (!Row)
	{
		return;
	}
	// Im Halbkreis hinter dem Meister, jedes Teil auf seinem eigenen Stueck Boden
	const FVector Side = FRotator(0.0, 90.0 + Index * 45.0, 0.0).Vector() * 350.0;
	const FVector Center = GetActorLocation() + GetActorRotation().RotateVector(Side);
	const double Ground = OWGLand::GetHeight(Center.X, Center.Y) - GetActorLocation().Z;
	UStaticMeshComponent* Prop = NewObject<UStaticMeshComponent>(this);
	Prop->SetupAttachment(RootComponent);
	Prop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (UStaticMesh* Model = OWGSurface::FindProp(Buildable, FName()))
	{
		Prop->SetStaticMesh(Model);
		Prop->SetRelativeLocation(FVector(Side.X, Side.Y, Ground));
	}
	else
	{
		Prop->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Row->Mesh));
		Prop->SetRelativeLocation(FVector(Side.X, Side.Y, Ground + Row->SizeZ * 50.0));
		Prop->SetRelativeScale3D(FVector(Row->SizeX, Row->SizeY, Row->SizeZ));
		if (!OWGSurface::SetWall(*Prop, Row->Surface, FVector(Row->SizeX, Row->SizeY, Row->SizeZ)))
		{
			OWGSurface::SetColor(*Prop, Row->Color);
		}
	}
	Prop->SetRelativeRotation(FRotator(0.0, 90.0 + Index * 45.0 + 180.0, 0.0));
	Prop->RegisterComponent();
}

void AOWGMaster::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Smoke.IsEmpty())
	{
		return;
	}
	// Rauchfahne aus Kugeln, die aufsteigen, groesser werden und abtreiben
	constexpr double Height = 4500.0;
	constexpr double Seconds = 24.0;
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Smoke.Num(); ++Index)
	{
		const double Age = FMath::Frac(Now / Seconds + double(Index) / Smoke.Num());
		const double Size = 0.6 + Age * 5.0;
		Smoke[Index]->SetRelativeLocation(FVector(250.0 + Age * Age * 900.0, FMath::Sin(Now * 0.3 + Index) * 60.0 * Age, 150.0 + Age * Height));
		Smoke[Index]->SetRelativeScale3D(FVector(Size, Size, Size * 0.7) * FMath::Min(1.0, (1.0 - Age) * 5.0));
	}
}
