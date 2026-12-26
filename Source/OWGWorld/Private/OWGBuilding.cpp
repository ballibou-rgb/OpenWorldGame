#include "OWGBuilding.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "TimerManager.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGShip.h"
#include "OWGSurface.h"
#include "UObject/ConstructorHelpers.h"

TFunction<bool(const AOWGBuilding&, const AActor*)> AOWGBuilding::CanSeeTrap;

namespace
{
	/** Alle Leitern dieses Prozesses. Beim Klettern wird jeden Schritt gesucht, da waere die Liste aller Bauteile zu lang. */
	TArray<TWeakObjectPtr<const AOWGBuilding>> Ladders;
}

const AOWGBuilding* AOWGBuilding::FindLadder(const UWorld* World, const FVector& Feet)
{
	constexpr double Side = 30.0;
	constexpr double Front = 70.0;
	constexpr double Below = 30.0;
	constexpr double Above = 40.0; // So hoch, dass man ueber die Kante des naechsten Bodens kommt
	Ladders.RemoveAll([](const TWeakObjectPtr<const AOWGBuilding>& Entry) { return !Entry.IsValid(); });
	for (const TWeakObjectPtr<const AOWGBuilding>& Entry : Ladders)
	{
		const FOWGBuildableRow* Row = Entry->GetRow();
		if (Entry->GetWorld() != World || !Row)
		{
			continue;
		}
		const FVector Local = Entry->GetActorTransform().InverseTransformPosition(Feet);
		if (FMath::Abs(Local.X) < Row->SizeX * 50.0 + Side && FMath::Abs(Local.Y) < Row->SizeY * 50.0 + Front
			&& Local.Z > -Below && Local.Z < Row->SizeZ * 100.0 + Above)
		{
			return Entry.Get();
		}
	}
	return nullptr;
}

TArray<FTransform> AOWGBuilding::GetPieces(const FOWGBuildableRow& Row)
{
	constexpr double Meter = 100.0;
	const double X = Row.SizeX;
	const double Y = Row.SizeY;
	const double Z = Row.SizeZ;
	TArray<FTransform> Result;
	auto Add = [&](const FRotator& Turn, const FVector& Middle, const FVector& Size) { Result.Add(FTransform(Turn, Middle * Meter, Size)); };
	if (Row.Shape == EOWGBuildShape::Stairs)
	{
		// Niedriger als 45 cm, sonst kaeme die Figur nicht hinauf
		constexpr double StepHeight = 0.3;
		const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Z / StepHeight));
		const double Rise = Z / Steps;
		const double Depth = Y / Steps;
		for (int32 Step = 0; Step < Steps; ++Step)
		{
			// Jede Stufe reicht unter die naechste, damit man nicht hindurchsieht.
			const double Length = Step + 1 < Steps ? Depth * 1.5 : Depth;
			Add(FRotator::ZeroRotator, FVector(0.0, -Y * 0.5 + Step * Depth + Length * 0.5, (Step + 0.5) * Rise), FVector(X, Length, Rise));
		}
	}
	else if (Row.Shape == EOWGBuildShape::Slope)
	{
		constexpr double Thickness = 0.2;
		const double Angle = FMath::RadiansToDegrees(FMath::Atan2(Z, Y));
		Add(FRotator(0.0, 0.0, -Angle), FVector(0.0, 0.0, Z * 0.5), FVector(X, FMath::Sqrt(Y * Y + Z * Z), Thickness));
	}
	else if (Row.Shape == EOWGBuildShape::Ladder)
	{
		constexpr double Rail = 0.08;
		constexpr double RungGap = 0.3;
		Add(FRotator::ZeroRotator, FVector((X - Rail) * 0.5, 0.0, Z * 0.5), FVector(Rail, Rail, Z));
		Add(FRotator::ZeroRotator, FVector((Rail - X) * 0.5, 0.0, Z * 0.5), FVector(Rail, Rail, Z));
		for (double Height = RungGap; Height < Z; Height += RungGap)
		{
			Add(FRotator::ZeroRotator, FVector(0.0, 0.0, Height), FVector(X, 0.05, 0.05));
		}
	}
	else if (Row.Shape == EOWGBuildShape::Hull)
	{
		constexpr double Sprit = 2.0;
		Add(FRotator::ZeroRotator, FVector(0.0, 0.0, Z * 0.5), FVector(X, Y, Z));
		Add(FRotator(20.0, 0.0, 0.0), FVector(X * 0.5 + Sprit * 0.4, 0.0, Z), FVector(Sprit, 0.15, 0.15));
	}
	return Result;
}

void AOWGBuilding::MakePieces(const FOWGBuildableRow& Row)
{
	const bool bLadder = Row.Shape == EOWGBuildShape::Ladder;
	if (Row.Shape == EOWGBuildShape::Box || !Pieces.IsEmpty())
	{
		return;
	}
	if (bLadder)
	{
		Ladders.Add(this);
	}
	else
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	const TArray<FTransform> Places = GetPieces(Row);
	for (int32 Index = 0; Index < Places.Num(); ++Index)
	{
		// Fester Name, damit Server und Client dieselbe Stufe meinen, wenn jemand darauf steht
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Piece%d"), Index)));
		Piece->SetNetAddressable();
		Piece->SetupAttachment(RootComponent);
		Piece->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *Row.Mesh));
		Piece->SetRelativeTransform(Places[Index]);
		// Gegen Sprossen wuerde man beim Klettern stossen, dort zaehlt der unsichtbare Quader.
		Piece->SetCollisionProfileName(bLadder ? TEXT("NoCollision") : TEXT("BlockAll"));
		Piece->RegisterComponent();
		Pieces.Add(Piece);
	}
}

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

	Look = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Look"));
	Look->SetupAttachment(RootComponent);
	Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look->SetVisibility(false);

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
	DOREPLIFETIME(AOWGBuilding, Style);
	DOREPLIFETIME(AOWGBuilding, Crop);
	DOREPLIFETIME(AOWGBuilding, bHalfGrown);
	DOREPLIFETIME(AOWGBuilding, bLit);
	DOREPLIFETIME(AOWGBuilding, bRipe);
	DOREPLIFETIME(AOWGBuilding, bOpen);
	DOREPLIFETIME(AOWGBuilding, bArmed);
	DOREPLIFETIME(AOWGBuilding, bBurning);
	DOREPLIFETIME(AOWGBuilding, Support);
}

bool AOWGBuilding::IsConstruction(const FOWGBuildableRow& Row)
{
	return Row.Function == EOWGBuildFunction::Structure || Row.Function == EOWGBuildFunction::Door
		|| Row.Function == EOWGBuildFunction::Keel || (Row.Function == EOWGBuildFunction::Trap && Row.bReusable);
}

bool AOWGBuilding::IsFloating(const FOWGBuildableRow& Row)
{
	return Row.Function == EOWGBuildFunction::Boat || Row.Function == EOWGBuildFunction::Keel;
}

const AOWGShip* AOWGBuilding::GetShip() const
{
	const AOWGShip* Self = Cast<AOWGShip>(this);
	return Self ? Self : Cast<AOWGShip>(GetAttachParentActor());
}

void AOWGBuilding::PutOnShip(AOWGShip& Ship)
{
	// Ruhende Teile koennten beim Client haengen bleiben, bevor er ihr Schiff kennt. Dafuer melden sie sich selten.
	SetNetDormancy(DORM_Awake);
	SetNetUpdateFrequency(2.f);
	AttachToActor(&Ship, FAttachmentTransformRules::KeepWorldTransform);
}

void AOWGBuilding::SetPlace(const FVector& Location, float Yaw)
{
	Record.Location = Location;
	Record.Yaw = Yaw;
}

bool AOWGBuilding::NeedsSupport(const FOWGBuildableRow& Row)
{
	// Beute und Graeber sind die einzigen Teile, die niemand bauen kann und die nichts kosten.
	const bool bLoot = Row.Function == EOWGBuildFunction::Storage && Row.Cost.IsEmpty();
	return !bLoot && Row.Function != EOWGBuildFunction::Boat;
}

OWGStability::FPart AOWGBuilding::MakePart(const FOWGBuildableRow& Row, const FVector& Location, float Yaw, bool bOnGround)
{
	OWGStability::FPart Part;
	Part.Box.Location = Location;
	Part.Box.Yaw = Yaw;
	Part.Box.Half = FVector(Row.SizeX, Row.SizeY, Row.SizeZ) * 50.0;
	Part.bGrounded = bOnGround;
	Part.bCarries = IsConstruction(Row);
	Part.LossUp = Row.SupportLossUp;
	Part.LossSide = Row.SupportLossSide;
	return Part;
}

OWGStability::FPart AOWGBuilding::GetPart() const
{
	// Aus der Lage des Actors, nicht aus dem Modell: Eine offene Tuer traegt genauso wie eine geschlossene.
	return MakePart(*GetRow(), GetActorLocation(), float(GetActorRotation().Yaw), bGrounded);
}

void AOWGBuilding::SetSupport(float NewSupport)
{
	if (NewSupport != Support)
	{
		Support = NewSupport;
		FlushNetDormancy();
	}
}

bool AOWGBuilding::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	const FOWGBuildableRow* Row = GetRow();
	const bool bHidden = Row && Row->Function == EOWGBuildFunction::Trap && !Row->bReusable;
	return Super::IsNetRelevantFor(RealViewer, ViewTarget, SrcLocation)
		&& (!bHidden || !CanSeeTrap || CanSeeTrap(*this, RealViewer));
}

bool AOWGBuilding::IsInFootprint(const FVector& Point, double Margin) const
{
	const FOWGBuildableRow* Row = GetRow();
	const FVector Local = GetActorTransform().InverseTransformPosition(Point);
	return FMath::Abs(Local.X) < Row->SizeX * 50.0 + Margin && FMath::Abs(Local.Y) < Row->SizeY * 50.0 + Margin;
}

const FOWGBuildableRow* AOWGBuilding::GetRow() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGBuildableRow>(Data.Buildables, Type);
}

void AOWGBuilding::InitBuilding(const FOWGBuildingRecord& InRecord)
{
	Type = InRecord.Type;
	Style = InRecord.Style;
	OnRep_Type();
	if (GetRow()->Function == EOWGBuildFunction::Trap)
	{
		// Sichtbarkeit haengt vom Zuschauer ab, deshalb darf eine Falle nie ruhen.
		NetDormancy = DORM_Awake;
	}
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
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Seed = Data.Find<FOWGItemRow>(Data.Items, Record.Crop);
	const bool bNewHalf = Seed && double(Record.RipeAt - Now) < Seed->GrowMinutes * 30.0 * OWGSettings::Get(TEXT("GrowTimeFactor"));
	if (bNewLit != bLit || bNewHalf != bHalfGrown || bNewRipe != bRipe || Record.Crop != Crop || Record.bOpen != bOpen || Record.bArmed != bArmed || Record.bBurning != bBurning)
	{
		bLit = bNewLit;
		bRipe = bNewRipe;
		Crop = Record.Crop;
		bHalfGrown = bNewHalf;
		bOpen = Record.bOpen;
		bArmed = Record.bArmed;
		bBurning = Record.bBurning;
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
	if (Row->Function == EOWGBuildFunction::Trap && !Row->bReusable)
	{
		// Man laeuft hinein statt dagegen, der Server findet sie trotzdem.
		Mesh->SetCollisionProfileName(TEXT("OverlapAll"));
	}

	MakePieces(*Row);

	if (GetNetMode() != NM_DedicatedServer)
	{
		const FName* OwnSurface = Row->EpochSurface.Find(Style);
		if (!OWGSurface::SetWall(*Mesh, OwnSurface ? *OwnSurface : Row->Surface, FVector(Row->SizeX, Row->SizeY, Row->SizeZ)))
		{
			OWGSurface::SetColor(*Mesh, Row->Color);
		}
		// Das Modell hat schon die richtige Groesse. Gegen den unsichtbaren Kasten laeuft man weiterhin.
		UStaticMesh* Prop = OWGSurface::FindProp(Type, Style);
		Look->SetStaticMesh(Prop);
		Look->SetVisibility(Prop != nullptr);
		Mesh->SetVisibility(Prop == nullptr && Pieces.IsEmpty());
		for (UStaticMeshComponent* Piece : Pieces)
		{
			if (!OWGSurface::SetWall(*Piece, OwnSurface ? *OwnSurface : Row->Surface, Piece->GetRelativeScale3D()))
			{
				OWGSurface::SetColor(*Piece, Row->Color);
			}
			Piece->SetVisibility(Prop == nullptr);
		}
		if (Type == TEXT("Grave") && !BirdTimer.IsValid())
		{
			constexpr float BirdDelay = 120.f;
			GetWorldTimerManager().SetTimer(BirdTimer, this, &AOWGBuilding::ShowBirds, BirdDelay, /*bLoop*/ false);
		}
	}
}

void AOWGBuilding::ShowBirds()
{
	constexpr int32 Birds = 4;
	constexpr double Height = 1400.0;
	constexpr double Radius = 600.0;
	USceneComponent* Pivot = NewObject<USceneComponent>(this);
	Pivot->SetupAttachment(RootComponent);
	Pivot->SetRelativeLocation(FVector(0.0, 0.0, Height));
	Pivot->RegisterComponent();
	URotatingMovementComponent* Circling = NewObject<URotatingMovementComponent>(this);
	Circling->SetUpdatedComponent(Pivot);
	Circling->RotationRate = FRotator(0.0, 35.0, 0.0);
	Circling->RegisterComponent();
	UStaticMesh* Model = OWGSurface::FindProp(TEXT("Animal_Raven"), FName());
	for (int32 Index = 0; Index < Birds; ++Index)
	{
		const FRotator Place(0.0, Index * 360.0 / Birds, 0.0);
		UStaticMeshComponent* Bird = NewObject<UStaticMeshComponent>(this);
		Bird->SetupAttachment(Pivot);
		Bird->SetStaticMesh(Model ? Model : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
		Bird->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bird->SetRelativeLocation(Place.Vector() * Radius + FVector(0.0, 0.0, Index * 90.0));
		Bird->SetRelativeRotation(Place + FRotator(0.0, 90.0, 0.0));
		Bird->SetRelativeScale3D(Model ? FVector(2.0, 2.0, 2.0) : FVector(0.8, 1.6, 0.15));
		Bird->RegisterComponent();
		if (!Model)
		{
			OWGSurface::SetColor(*Bird, FLinearColor(0.01f, 0.01f, 0.012f));
		}
	}
}

void AOWGBuilding::OnRep_State()
{
	if (const FOWGBuildableRow* Row = GetRow())
	{
		// Tueren schwingen um ihre linke Kante, ausgeloeste Fallen liegen flach am Boden.
		const double Hinge = Row->SizeX * 50.0;
		const bool bFlat = Row->Function == EOWGBuildFunction::Trap && !bArmed;
		Mesh->SetRelativeRotation(FRotator(0.0, bOpen ? 90.0 : 0.0, 0.0));
		Mesh->SetRelativeLocation(FVector(bOpen ? -Hinge : 0.0, bOpen ? Hinge : 0.0, Row->SizeZ * (bFlat ? 15.0 : 50.0)));
		Mesh->SetRelativeScale3D(FVector(Row->SizeX, Row->SizeY, Row->SizeZ * (bFlat ? 0.3 : 1.0)));
		Look->SetRelativeScale3D(FVector(1.0, 1.0, bFlat ? 0.3 : 1.0));
	}

	Light->SetVisibility(bLit || bBurning);
	Light->SetLightColor(bBurning ? FLinearColor(1.f, 0.25f, 0.05f) : FLinearColor(1.f, 0.55f, 0.2f));

	CropMesh->SetVisibility(!Crop.IsNone());
	CropMesh->SetRelativeScale3D(bRipe ? FVector(1.8f, 1.8f, 1.2f) : FVector(1.2f, 1.2f, 0.4f));
	CropMesh->SetRelativeLocation(FVector(0.f, 0.f, bRipe ? 60.f : 25.f));
	// Zuerst das eigene Modell der Pflanze, sonst Gras
	UStaticMesh* Own = Crop.IsNone() ? nullptr : OWGSurface::FindProp(FName(*(Crop.ToString() + TEXT("Node"))), FName());
	for (UStaticMeshComponent* Plant : CropRows)
	{
		Plant->DestroyComponent();
	}
	CropRows.Reset();
	const FOWGBuildableRow* Ground = GetRow();
	if (Own && Ground)
	{
		// Neun Pflanzen in drei Reihen: Setzling, halb hoch, reif
		const double Size = bRipe ? 1.0 : bHalfGrown ? 0.65 : 0.3;
		CropMesh->SetVisibility(false);
		for (int32 Index = 0; Index < 9; ++Index)
		{
			UStaticMeshComponent* Plant = NewObject<UStaticMeshComponent>(this);
			Plant->SetupAttachment(RootComponent);
			Plant->SetStaticMesh(Own);
			Plant->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Plant->SetRelativeLocation(FVector((Index % 3 - 1) * Ground->SizeX * 30.0, (Index / 3 - 1) * Ground->SizeY * 30.0, 5.0));
			Plant->SetRelativeRotation(FRotator(0.0, Index * 67.0, 0.0));
			Plant->SetRelativeScale3D(FVector(Size, Size, Size));
			Plant->RegisterComponent();
			CropRows.Add(Plant);
		}
	}
	else if (UStaticMesh* Plants = Crop.IsNone() ? nullptr : OWGSurface::FindModel(TEXT("Grass_A")))
	{
		const double Height = bRipe ? 110.0 : bHalfGrown ? 75.0 : 40.0;
		const double Scale = Height / FMath::Max(1.0, Plants->GetBoundingBox().GetSize().Z);
		CropMesh->SetStaticMesh(Plants);
		CropMesh->SetRelativeScale3D(FVector(1.6, 1.6, Scale));
		CropMesh->SetRelativeLocation(FVector(0.0, 0.0, 8.0));
	}
	else if (GetNetMode() != NM_DedicatedServer)
	{
		OWGSurface::SetColor(*CropMesh, bRipe ? FLinearColor(0.7f, 0.5f, 0.05f) : FLinearColor(0.1f, 0.35f, 0.05f));
	}
}
