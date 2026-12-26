#include "OWGCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Animation/AnimInstance.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/HitResult.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Net/UnrealNetwork.h"
#include "OWGAnimal.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGCharacterMovement.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameMode.h"
#include "OWGInventoryComponent.h"
#include "OWGLand.h"
#include "OWGPlacement.h"
#include "OWGPlayerController.h"
#include "OWGPlayerSettings.h"
#include "OWGShip.h"
#include "OWGSurface.h"
#include "OWGTypes.h"
#include "OWGTerrainChunk.h"
#include "OWGVitalsComponent.h"
#include "UObject/ConstructorHelpers.h"

AOWGCharacter::AOWGCharacter(const FObjectInitializer& Initializer)
	: Super(Initializer.SetDefaultSubobjectClass<UOWGCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 90.f);
	Inventory = CreateDefaultSubobject<UOWGInventoryComponent>(TEXT("Inventory"));
	Vitals = CreateDefaultSubobject<UOWGVitalsComponent>(TEXT("Vitals"));

	// Die Figur dreht sich in Laufrichtung, die Kamera folgt der Maus.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = 450.f;
	Movement->JumpZVelocity = 450.f;
	// Schleichen: langsam, dafuer entdeckt man versteckte Fallen.
	Movement->GetNavAgentPropertiesRef().bCanCrouch = true;
	Movement->SetCrouchedHalfHeight(65.f);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	CameraBoom->TargetArmLength = 400.f;
	CameraBoom->bUsePawnControlRotation = true;

	UCameraComponent* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);

	// Platzhalter, bis es echte Figuren gibt: Zylinder als Koerper, Wuerfel als Blickrichtung.
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(Cylinder.Object);
	Body->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.8f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	MountMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mount"));
	MountMesh->SetupAttachment(RootComponent);
	MountMesh->SetStaticMesh(Cube.Object);
	MountMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MountMesh->SetVisibility(false);

	CartMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cart"));
	CartMesh->SetupAttachment(RootComponent);
	CartMesh->SetStaticMesh(Cube.Object);
	CartMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CartMesh->SetVisibility(false);

	PreviewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Preview"));
	PreviewMesh->SetupAttachment(RootComponent);
	PreviewMesh->SetUsingAbsoluteLocation(true);
	PreviewMesh->SetUsingAbsoluteRotation(true);
	PreviewMesh->SetUsingAbsoluteScale(true);
	PreviewMesh->SetStaticMesh(Cube.Object);
	PreviewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PreviewMesh->SetCastShadow(false);
	PreviewMesh->SetVisibility(false);

	HandLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("HandLight"));
	HandLight->SetupAttachment(RootComponent);
	HandLight->SetMobility(EComponentMobility::Movable);
	HandLight->SetRelativeLocation(FVector(40.0, 35.0, 60.0));
	HandLight->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	HandLight->SetVisibility(false);

	// Echte Figur, falls es eine gibt. Unreal-Figuren stehen auf ihrem Nullpunkt und schauen nach +Y.
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -90.0), FRotator(0.0, -90.0, 0.0));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HeldRoot"));
	HeldRoot->SetupAttachment(RootComponent);
	HeldRoot->SetRelativeLocation(FVector(35.0, 45.0, -10.0));

	// Platzhalter fuer das, was die Figur in den Haenden haelt: Stiel, Kopf oder Klinge, Schild
	auto MakeHeld = [&](const TCHAR* Name)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Cube.Object);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetVisibility(false);
		return Part;
	};
	HeldHandle = MakeHeld(TEXT("HeldHandle"));
	HeldHandle->SetupAttachment(HeldRoot);
	HeldHead = MakeHeld(TEXT("HeldHead"));
	HeldHead->SetupAttachment(HeldRoot);
	HeldShield = MakeHeld(TEXT("HeldShield"));
	HeldShield->SetRelativeLocation(FVector(30.0, -48.0, 10.0));

	Face = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Face"));
	Face->SetupAttachment(RootComponent);
	Face->SetStaticMesh(Cube.Object);
	Face->SetRelativeLocation(FVector(35.f, 0.f, 60.f));
	Face->SetRelativeScale3D(FVector(0.2f, 0.4f, 0.15f));
	Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AOWGCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		// Einmal um die Welt: Hinter dem Rand geht es gegenueber weiter. Dort liegt immer offenes Meer, der Wechsel faellt kaum auf.
		const FVector Here = GetActorLocation();
		bool bTurned = false;
		FVector There = OWGBiomeMap::Wrap(Here, &bTurned);
		if (bTurned)
		{
			// Ein Stueck vom Pol weg: Bis der Client die neue Richtung kennt, laeuft er noch kurz zurueck.
			constexpr double PoleMargin = 400.0;
			There.Y = FMath::Clamp(There.Y, PoleMargin - OWGBiomeMap::GetHalfSize(), OWGBiomeMap::GetHalfSize() - PoleMargin);
			TeleportTo(There, GetActorRotation() + FRotator(0.0, 180.0, 0.0), /*bIsATest*/ false, /*bNoCheck*/ true);
			GetCharacterMovement()->Velocity = FVector(-GetVelocity().X, -GetVelocity().Y, GetVelocity().Z);
			if (APlayerController* Steering = GetController<APlayerController>())
			{
				const FRotator Turned = Steering->GetControlRotation() + FRotator(0.0, 180.0, 0.0);
				Steering->SetControlRotation(Turned);
				Steering->ClientSetRotation(Turned);
			}
		}
		else if (FVector::Dist(Here, There) > 1.0)
		{
			TeleportTo(There, GetActorRotation(), /*bIsATest*/ false, /*bNoCheck*/ true);
		}
	}
	UpdateFloating();
	UpdateHandLight();
	UpdateHeldItems();
	if (IsLocallyControlled())
	{
		AOWGPlayerController* Player = GetController<AOWGPlayerController>();
		if (Player)
		{
			Player->OfferHotbar(*Inventory);
		}
		UpdatePreview();
		// Weich nachziehen statt springen
		CameraBoom->TargetArmLength = float(FMath::FInterpTo(CameraBoom->TargetArmLength, GetCameraDistance(), DeltaSeconds, 10.f));
	}
}

void AOWGCharacter::UpdateHandLight()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	float Meters = 0.f;
	for (const EOWGEquipSlot Slot : { EOWGEquipSlot::MainHand, EOWGEquipSlot::OffHand })
	{
		const FOWGItemRow* Row = Inventory->GetWorn(Slot);
		Meters = Row ? FMath::Max(Meters, Row->LightMeters) : Meters;
	}
	HandLight->SetVisibility(Meters > 0.f);
	HandLight->SetAttenuationRadius(FMath::Max(100.f, Meters * 100.f));
}

void AOWGCharacter::UpdateHeldItems()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FOWGItemRow* Main = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	const FOWGItemRow* Off = Inventory->GetWorn(EOWGEquipSlot::OffHand);
	if (Main == ShownMain && Off == ShownOff)
	{
		return;
	}
	ShownMain = Main;
	ShownOff = Off;

	const FLinearColor Wood(0.25f, 0.14f, 0.06f);
	const FLinearColor Metal(0.45f, 0.46f, 0.5f);
	HeldHandle->SetVisibility(Main != nullptr);
	HeldHead->SetVisibility(Main != nullptr);
	HeldShield->SetVisibility(Off && Off->Block > 0);
	if (Main)
	{
		// Alles in Metern, von der Hand aus. Der Stiel zeigt nach oben.
		double Handle = 0.9;
		FVector Head(0.3, 0.05, 0.18); // Axt und Hammer
		double HeadShift = 0.1;
		if (Main->ToolType == EOWGToolType::Pickaxe || Main->ToolType == EOWGToolType::Hoe)
		{
			Head = FVector(0.6, 0.05, 0.07);
			HeadShift = 0.0;
		}
		else if (Main->ToolType == EOWGToolType::Shovel)
		{
			Handle = 1.2;
			Head = FVector(0.04, 0.22, 0.3);
			HeadShift = 0.0;
		}
		else if (Main->ToolType == EOWGToolType::Knife || Main->ToolType == EOWGToolType::Sickle || Main->ToolType == EOWGToolType::Chisel)
		{
			Handle = 0.15;
			Head = FVector(0.05, 0.015, 0.22);
			HeadShift = 0.0;
		}
		else if (Main->ProjectileSpeed > 0.f || Main->ToolType == EOWGToolType::Rod)
		{
			Handle = 1.5;
			Head = FVector(0.05, 0.05, 0.05);
			HeadShift = 0.0;
		}
		else if (Main->ToolType == EOWGToolType::None && Main->DamageType == EOWGDamageType::Slash)
		{
			Handle = 0.2;
			Head = FVector(0.07, 0.02, 0.85);
			HeadShift = 0.0;
		}
		else if (Main->ToolType == EOWGToolType::None && Main->DamageType == EOWGDamageType::Pierce)
		{
			Handle = 1.7;
			Head = FVector(0.07, 0.03, 0.25);
			HeadShift = 0.0;
		}
		constexpr double Meter = 100.0;
		const FVector Middle(0.0, 0.0, Handle * Meter * 0.25);
		HeldHandle->SetRelativeLocation(Middle);
		HeldHandle->SetRelativeScale3D(FVector(0.04, 0.04, Handle));
		HeldHead->SetRelativeLocation(Middle + FVector(HeadShift * Meter, 0.0, (Handle + Head.Z) * Meter * 0.5));
		HeldHead->SetRelativeScale3D(Head);
		OWGSurface::SetColor(*HeldHandle, Wood);
		OWGSurface::SetColor(*HeldHead, Metal);
	}
	if (Off && Off->Block > 0)
	{
		HeldShield->SetRelativeScale3D(FVector(0.5, 0.05, 0.7));
		OWGSurface::SetColor(*HeldShield, Wood);
	}
}

void AOWGCharacter::Landed(const FHitResult& Hit)
{
	const double Speed = -GetVelocity().Z;
	Super::Landed(Hit);
	if (HasAuthority())
	{
		if (AOWGGameMode* Mode = GetWorld()->GetAuthGameMode<AOWGGameMode>())
		{
			Mode->HandleFall(this, Speed);
		}
	}
}

void AOWGCharacter::SetShownEffects(const TArray<FName>& Names)
{
	if (Names != ShownEffects)
	{
		ShownEffects = Names;
	}
}

void AOWGCharacter::SetCart(bool bCart)
{
	if (bCart != bHasCart)
	{
		bHasCart = bCart;
		OnRep_Cart();
	}
}

void AOWGCharacter::OnRep_Cart()
{
	CartMesh->SetVisibility(bHasCart);
	if (GetNetMode() == NM_DedicatedServer || !bHasCart)
	{
		return;
	}
	if (UStaticMesh* Model = OWGSurface::FindProp(TEXT("CartModel"), FName()))
	{
		CartMesh->SetStaticMesh(Model);
		CartMesh->SetRelativeScale3D(FVector(1.0, 1.0, 1.0));
		CartMesh->SetRelativeLocation(FVector(-280.0, 0.0, -90.0));
		return;
	}
	CartMesh->SetRelativeScale3D(FVector(2.2, 1.4, 0.7));
	CartMesh->SetRelativeLocation(FVector(-280.0, 0.0, -20.0));
	OWGSurface::SetColor(*CartMesh, FString(TEXT("6A4A28")));
}

void AOWGCharacter::SetClimbAngle(float Degrees)
{
	ClimbAngle = Degrees;
	OnRep_MoveSpeed();
}

void AOWGCharacter::LiftModel(double Lift)
{
	const FVector Place(0.0, 0.0, Lift - 90.0);
	GetMesh()->SetRelativeLocation(Place);
	// Unreal schiebt das Modell beim Glaetten der Bewegung und beim Ducken selbst herum und braucht dafuer die Ruhelage.
	CacheInitialMeshOffset(Place, FRotator(0.0, -90.0, 0.0));
}

void AOWGCharacter::UpdateFloating()
{
	constexpr float WalkJump = 450.f;
	constexpr float SwimJump = 700.f; // damit man auch eine steile Uferkante hinaufkommt
	const double FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const bool bSwimming = OWGLand::IsSwimming(FVector(GetActorLocation().X, GetActorLocation().Y, FeetZ));
	// Server und Client rechnen dasselbe, sonst wuerde der Sprung zurueckgesetzt.
	GetCharacterMovement()->JumpZVelocity = bSwimming ? SwimJump : WalkJump;
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	// Ein Boot liegt im Wasser, obwohl die Figur darunter steht.
	const double Lift = bSwimming && bOnBoat ? -FeetZ - MountHeight * 40.0 : 0.0;
	if (Lift != ShownLift)
	{
		ShownLift = Lift;
		Body->SetRelativeLocation(FVector(0.0, 0.0, MountHeight * 60.0 + Lift));
		LiftModel(MountHeight * 60.0 + Lift);
		MountMesh->SetRelativeLocation(FVector(0.0, 0.0, MountHeight * 50.0 - 90.0 + Lift));
	}
}

void AOWGCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGCharacter, Epoch);
	DOREPLIFETIME(AOWGCharacter, bFemale);
	DOREPLIFETIME(AOWGCharacter, Mount);
	DOREPLIFETIME(AOWGCharacter, MountTraits);
	DOREPLIFETIME(AOWGCharacter, bMountOld);
	DOREPLIFETIME(AOWGCharacter, MoveSpeed);
	DOREPLIFETIME(AOWGCharacter, ClimbAngle);
	DOREPLIFETIME(AOWGCharacter, bHasCart);
	DOREPLIFETIME_CONDITION(AOWGCharacter, Helm, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AOWGCharacter, ShownEffects, COND_OwnerOnly);
}

void AOWGCharacter::SetIdentity(const FOWGCharacterSummary& Summary)
{
	Epoch = Summary.Epoch;
	bFemale = Summary.bFemale;
	OnRep_Appearance();
}

void AOWGCharacter::SetMount(FName MountId, const FOWGAnimalTraits& Traits, bool bOld)
{
	Mount = MountId;
	MountTraits = Traits;
	bMountOld = bOld;
	OnRep_Appearance();
}

void AOWGCharacter::SetMoveSpeed(float Speed)
{
	MoveSpeed = Speed;
	OnRep_MoveSpeed();
}

void AOWGCharacter::OnRep_MoveSpeed()
{
	const float SneakSpeed = OWGSettings::Get(TEXT("SneakSpeed"));
	GetCharacterMovement()->MaxWalkSpeed = MoveSpeed;
	GetCharacterMovement()->SetWalkableFloorAngle(ClimbAngle);
	GetCharacterMovement()->MaxWalkSpeedCrouched = FMath::Min(MoveSpeed, SneakSpeed);
}

void AOWGCharacter::OnRep_Appearance()
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGEpochRow* Row = Data.Find<FOWGEpochRow>(Data.Epochs, Epoch);
	if (!Row || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	// Platzhalter-Optik: Farbe zeigt die Epoche, Statur das Geschlecht.
	const float Width = bFemale ? 0.55f : 0.7f;
	Body->SetRelativeScale3D(FVector(Width, Width, 1.8f));
	OWGSurface::SetColor(*Body, Row->Color);

	// Die echte Figur ersetzt den Zylinder, sobald ihre Dateien da sind.
	const FString& ModelPath = bFemale ? Row->FemaleModel : Row->MaleModel;
	USkeletalMesh* Model = ModelPath.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *ModelPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Model != GetMesh()->GetSkeletalMeshAsset())
	{
		GetMesh()->SetSkeletalMeshAsset(Model);
		GetMesh()->SetAnimInstanceClass(Model && !Row->Animation.IsEmpty()
			? LoadClass<UAnimInstance>(nullptr, *Row->Animation, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr);
		Body->SetVisibility(!Model);
		Face->SetVisibility(!Model);
		if (Model)
		{
			const FAttachmentTransformRules Keep = FAttachmentTransformRules::KeepRelativeTransform;
			HeldRoot->AttachToComponent(GetMesh(), Keep, TEXT("hand_r"));
			HeldRoot->SetRelativeLocation(FVector::ZeroVector);
			HeldRoot->SetRelativeRotation(FRotator(OWGSettings::Get(TEXT("HeldPitch")), OWGSettings::Get(TEXT("HeldYaw")), OWGSettings::Get(TEXT("HeldRoll"))));
			HeldShield->AttachToComponent(GetMesh(), Keep, TEXT("hand_l"));
			HeldShield->SetRelativeLocation(FVector::ZeroVector);
		}
	}

	// Reittier oder Boot steht auf dem Boden, die Figur sitzt darauf.
	FVector MountSize = FVector::ZeroVector;
	FString MountColor;
	bool bBoat = false;
	if (const FOWGAnimalRow* Animal = Data.Find<FOWGAnimalRow>(Data.Animals, Mount))
	{
		MountSize = FVector(Animal->Size * 1.4, Animal->Size * 0.7, Animal->Size);
		MountColor = Animal->Color;
	}
	else if (const FOWGBuildableRow* Boat = Data.Find<FOWGBuildableRow>(Data.Buildables, Mount))
	{
		MountSize = FVector(Boat->SizeX, Boat->SizeY, Boat->SizeZ);
		MountColor = Boat->Color;
		bBoat = true;
	}
	bOnBoat = bBoat;
	MountHeight = MountSize.Z;
	ShownLift = 0.0;
	const bool bMounted = MountSize.Z > 0.0;
	Body->SetRelativeLocation(FVector(0.0, 0.0, MountSize.Z * 60.0));
	LiftModel(MountSize.Z * 60.0);
	MountMesh->SetVisibility(bMounted);
	if (bMounted)
	{
		MountMesh->SetRelativeScale3D(MountSize);
		MountMesh->SetRelativeLocation(FVector(0.0, 0.0, MountSize.Z * 50.0 - 90.0));
		FLinearColor Tint = FLinearColor::White;
		UStaticMesh* MountModel = bBoat ? nullptr : AOWGAnimal::FindLook(Mount, MountTraits, bMountOld, /*bYoung*/ false, Tint);
		const FOWGAnimalFactors Factors = AOWGAnimal::ComputeFactors(MountTraits, bMountOld);
		if (MountModel)
		{
			// Modelle stehen auf ihrem Nullpunkt und haben schon die richtige Groesse.
			MountMesh->SetRelativeScale3D(FVector(Factors.Size, Factors.Size * Factors.Width, Factors.Size));
			MountMesh->SetRelativeLocation(FVector(0.0, 0.0, -90.0));
		}
		MountMesh->EmptyOverrideMaterials();
		MountMesh->SetStaticMesh(MountModel ? MountModel : LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		if (MountModel)
		{
			OWGSurface::SetTint(*MountMesh, Tint);
		}
		else
		{
			OWGSurface::SetColor(*MountMesh, MountColor);
		}
	}
}

void AOWGCharacter::CreateInput()
{
	auto MakeAction = [this](EInputActionValueType Type)
	{
		UInputAction* Action = NewObject<UInputAction>(this);
		Action->ValueType = Type;
		return Action;
	};
	MoveAction = MakeAction(EInputActionValueType::Axis2D);
	LookAction = MakeAction(EInputActionValueType::Axis2D);
	JumpAction = MakeAction(EInputActionValueType::Boolean);
	InteractAction = MakeAction(EInputActionValueType::Boolean);
	NextItemAction = MakeAction(EInputActionValueType::Boolean);
	SlotAction = MakeAction(EInputActionValueType::Axis1D);
	ZoomInAction = MakeAction(EInputActionValueType::Boolean);
	ZoomOutAction = MakeAction(EInputActionValueType::Boolean);
	UseAction = MakeAction(EInputActionValueType::Boolean);
	DemolishAction = MakeAction(EInputActionValueType::Boolean);
	MenuAction = MakeAction(EInputActionValueType::Boolean);
	DismountAction = MakeAction(EInputActionValueType::Boolean);
	SneakAction = MakeAction(EInputActionValueType::Boolean);
	SprintAction = MakeAction(EInputActionValueType::Boolean);
	AttackAction = MakeAction(EInputActionValueType::Boolean);
	HeavyAction = MakeAction(EInputActionValueType::Boolean);
	PetAction = MakeAction(EInputActionValueType::Boolean);
	MapAction = MakeAction(EInputActionValueType::Boolean);
	PauseAction = MakeAction(EInputActionValueType::Boolean);
	WorldChatAction = MakeAction(EInputActionValueType::Boolean);
	AllyChatAction = MakeAction(EInputActionValueType::Boolean);
	PlayersAction = MakeAction(EInputActionValueType::Boolean);
	StatsAction = MakeAction(EInputActionValueType::Boolean);
	BuildMenuAction = MakeAction(EInputActionValueType::Boolean);
	InventoryAction = MakeAction(EInputActionValueType::Boolean);
	SnapAction = MakeAction(EInputActionValueType::Boolean);
	RotateAction = MakeAction(EInputActionValueType::Boolean);
	CancelAction = MakeAction(EInputActionValueType::Boolean);

	InputMapping = NewObject<UInputMappingContext>(this);

	// Tasten liefern X = 1. Vor/zurueck liegt auf Y, dafuer tauscht Swizzle die Achsen.
	auto MapMoveKey = [this](const FKey& Key, bool bForwardAxis, bool bNegative)
	{
		FEnhancedActionKeyMapping& Mapping = InputMapping->MapKey(MoveAction, Key);
		if (bNegative)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
		}
		if (bForwardAxis)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(InputMapping));
		}
	};
	MapMoveKey(EKeys::W, true, false);
	MapMoveKey(EKeys::S, true, true);
	MapMoveKey(EKeys::D, false, false);
	MapMoveKey(EKeys::A, false, true);

	InputMapping->MapKey(LookAction, EKeys::Mouse2D);
	InputMapping->MapKey(JumpAction, EKeys::SpaceBar);
	InputMapping->MapKey(InteractAction, EKeys::E);
	InputMapping->MapKey(AttackAction, EKeys::LeftMouseButton);
	InputMapping->MapKey(HeavyAction, EKeys::MiddleMouseButton);
	InputMapping->MapKey(PetAction, EKeys::G);
	InputMapping->MapKey(NextItemAction, EKeys::Q);
	InputMapping->MapKey(ZoomInAction, EKeys::MouseScrollUp);
	InputMapping->MapKey(ZoomOutAction, EKeys::MouseScrollDown);
	// Alle Zifferntasten liegen auf einer Aktion, der Wert sagt, welcher Platz gemeint ist.
	const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine, EKeys::Zero };
	for (int32 Index = 0; Index < int32(UE_ARRAY_COUNT(Digits)); ++Index)
	{
		UInputModifierScalar* Scalar = NewObject<UInputModifierScalar>(InputMapping);
		Scalar->Scalar = FVector(Index + 1.0, 1.0, 1.0);
		InputMapping->MapKey(SlotAction, Digits[Index]).Modifiers.Add(Scalar);
	}
	InputMapping->MapKey(UseAction, EKeys::F);
	InputMapping->MapKey(DemolishAction, EKeys::X);
	InputMapping->MapKey(MenuAction, EKeys::J);
	InputMapping->MapKey(InventoryAction, EKeys::Tab);
	InputMapping->MapKey(InventoryAction, EKeys::I);
	InputMapping->MapKey(BuildMenuAction, EKeys::B);
	InputMapping->MapKey(SnapAction, EKeys::LeftAlt);
	InputMapping->MapKey(DismountAction, EKeys::C);
	InputMapping->MapKey(SneakAction, EKeys::LeftControl);
	InputMapping->MapKey(SprintAction, EKeys::LeftShift);
	InputMapping->MapKey(MapAction, EKeys::M);
	InputMapping->MapKey(PauseAction, EKeys::Escape);
	InputMapping->MapKey(WorldChatAction, EKeys::Enter);
	InputMapping->MapKey(AllyChatAction, EKeys::V);
	InputMapping->MapKey(PlayersAction, EKeys::P);
	InputMapping->MapKey(StatsAction, EKeys::F10);
	InputMapping->MapKey(RotateAction, EKeys::R);
	InputMapping->MapKey(CancelAction, EKeys::RightMouseButton);
}

void AOWGCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!InputMapping)
	{
		CreateInput();
	}

	if (const APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			InputSubsystem->AddMappingContext(InputMapping, 0);
		}
	}

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AOWGCharacter::Move);
	Input->BindAction(MoveAction, ETriggerEvent::Completed, this, &AOWGCharacter::StopMoving);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AOWGCharacter::Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &AOWGCharacter::JumpOrDodge);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AOWGCharacter::RequestInteract);
	Input->BindAction(NextItemAction, ETriggerEvent::Started, this, &AOWGCharacter::SelectNextItem);
	Input->BindAction(SlotAction, ETriggerEvent::Started, this, &AOWGCharacter::SelectSlot);
	Input->BindAction(ZoomInAction, ETriggerEvent::Started, this, &AOWGCharacter::ZoomIn);
	Input->BindAction(ZoomOutAction, ETriggerEvent::Started, this, &AOWGCharacter::ZoomOut);
	Input->BindAction(UseAction, ETriggerEvent::Started, this, &AOWGCharacter::UseSelectedItem);
	Input->BindAction(DemolishAction, ETriggerEvent::Started, this, &AOWGCharacter::Demolish);
	Input->BindAction(MenuAction, ETriggerEvent::Started, this, &AOWGCharacter::ToggleMenu);
	Input->BindAction(MapAction, ETriggerEvent::Started, this, &AOWGCharacter::ToggleMap);
	Input->BindAction(PauseAction, ETriggerEvent::Started, this, &AOWGCharacter::TogglePause);
	Input->BindAction(WorldChatAction, ETriggerEvent::Started, this, &AOWGCharacter::OpenWorldChat);
	Input->BindAction(AllyChatAction, ETriggerEvent::Started, this, &AOWGCharacter::OpenAllyChat);
	Input->BindAction(PlayersAction, ETriggerEvent::Started, this, &AOWGCharacter::RequestPlayers);
	Input->BindAction(StatsAction, ETriggerEvent::Started, this, &AOWGCharacter::ToggleStats);
	Input->BindAction(BuildMenuAction, ETriggerEvent::Started, this, &AOWGCharacter::ToggleBuildMenu);
	Input->BindAction(InventoryAction, ETriggerEvent::Started, this, &AOWGCharacter::ToggleInventory);
	Input->BindAction(SnapAction, ETriggerEvent::Started, this, &AOWGCharacter::ToggleSnapping);
	Input->BindAction(DismountAction, ETriggerEvent::Started, this, &AOWGCharacter::Dismount);
	Input->BindAction(SprintAction, ETriggerEvent::Started, this, &AOWGCharacter::StartSprinting);
	Input->BindAction(SprintAction, ETriggerEvent::Completed, this, &AOWGCharacter::StopSprinting);
	Input->BindAction(SneakAction, ETriggerEvent::Started, this, &AOWGCharacter::StartSneaking);
	Input->BindAction(SneakAction, ETriggerEvent::Completed, this, &AOWGCharacter::StopSneaking);
	Input->BindAction(RotateAction, ETriggerEvent::Started, this, &AOWGCharacter::RotatePreview);
	Input->BindAction(CancelAction, ETriggerEvent::Started, this, &AOWGCharacter::StartBlock);
	Input->BindAction(CancelAction, ETriggerEvent::Completed, this, &AOWGCharacter::StopBlock);
	Input->BindAction(AttackAction, ETriggerEvent::Started, this, &AOWGCharacter::StartAttack);
	Input->BindAction(AttackAction, ETriggerEvent::Completed, this, &AOWGCharacter::ReleaseAttack);
	Input->BindAction(HeavyAction, ETriggerEvent::Started, this, &AOWGCharacter::HeavyAttack);
	Input->BindAction(PetAction, ETriggerEvent::Started, this, &AOWGCharacter::CommandPets);
}

void AOWGCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Direction = Value.Get<FVector2D>();
	if (Helm)
	{
		Steer(FMath::RoundToInt32(Direction.Y), FMath::RoundToInt32(Direction.X));
		return;
	}
	const UOWGCharacterMovement* Movement = Cast<UOWGCharacterMovement>(GetCharacterMovement());
	if (Movement && Movement->IsClimbing())
	{
		// Vor heisst hinauf, dabei leicht an die Leiter gedrueckt: So kommt man oben ueber die Kante. Seitlich steigt man ab.
		AddMovementInput(FVector::UpVector, float(Direction.Y));
		AddMovementInput(Movement->GetLadderDirection(), float(FMath::Max(0.0, Direction.Y) * 0.4));
		AddMovementInput(FRotationMatrix(FRotator(0.f, GetControlRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y), float(Direction.X));
		return;
	}
	const FRotationMatrix CameraYaw(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(CameraYaw.GetUnitAxis(EAxis::X), Direction.Y);
	AddMovementInput(CameraYaw.GetUnitAxis(EAxis::Y), Direction.X);
}

void AOWGCharacter::Look(const FInputActionValue& Value)
{
	// Pitch umkehren: Maus nach oben = Blick nach oben.
	const UOWGPlayerSettings& Settings = UOWGPlayerSettings::Get();
	const FVector2D Delta = Value.Get<FVector2D>() * Settings.MouseSensitivity;
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(Settings.bInvertMouseY ? Delta.Y : -Delta.Y);
}

FName AOWGCharacter::GetSelectedItem() const
{
	const AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	return Player && Inventory->CountItem(Player->SelectedItem) > 0 ? Player->SelectedItem : FName();
}

void AOWGCharacter::ChangeSelection(int32 Step)
{
	TArray<FName> Items;
	for (const FOWGItemStack& Stack : Inventory->GetStacks())
	{
		Items.AddUnique(Stack.Item);
	}
	AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	if (Player && Items.Num() > 0)
	{
		Player->SelectedItem = Items[(Items.IndexOfByKey(Player->SelectedItem) + Step + Items.Num()) % Items.Num()];
	}
}

void AOWGCharacter::SelectNextItem()
{
	ChangeSelection(1);
}

void AOWGCharacter::SelectSlot(const FInputActionValue& Value)
{
	AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	if (!Player)
	{
		return;
	}
	// Wer zur Waffe greift, will nicht mehr bauen.
	CancelPreview();
	const int32 Slot = FMath::RoundToInt32(Value.Get<float>()) - 1;
	if (Slot >= FOWGHotbar::SlotCount)
	{
		// Taste 0: Hand leeren
		const TArray<FOWGItemStack>& Worn = Inventory->GetEquipment();
		const int32 Hand = int32(EOWGEquipSlot::MainHand);
		if (Worn.IsValidIndex(Hand) && Worn[Hand].Count > 0)
		{
			Player->ServerUnequip(EOWGEquipSlot::MainHand);
		}
		return;
	}
	const FName Item = Player->Hotbar.Get(Slot);
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGItemRow* Row = Data.Find<FOWGItemRow>(Data.Items, Item);
	if (!Row)
	{
		Player->OnNotify.Broadcast(FString::Printf(TEXT("Feld %d ist frei. Belegen kannst du es im Inventar (Tab)."), Slot + 1));
		return;
	}
	if (Row->Slot != EOWGEquipSlot::None && Inventory->IsWearing(Item))
	{
		Player->ServerUnequip(Row->Slot);
		return;
	}
	if (Inventory->CountItem(Item) <= 0)
	{
		Player->OnNotify.Broadcast(FString::Printf(TEXT("%s hast du nicht dabei."), *Row->DisplayName));
		return;
	}
	if (Row->Slot != EOWGEquipSlot::None)
	{
		Player->ServerUseItem(Item);
		return;
	}
	Player->SelectedItem = Item;
	// Saatgut bleibt in der Hand, auch wenn man es essen koennte.
	const bool bConsume = Row->GrowMinutes <= 0 && (Row->Food > 0 || Row->Water > 0 || Row->Heal > 0 || !Row->Effect.IsNone()
		|| Row->bCuresPoison || Row->bStopsBleeding || Row->bCuresSickness);
	if (bConsume)
	{
		Player->ServerUseItem(Item);
	}
	else
	{
		Player->OnNotify.Broadcast(FString::Printf(TEXT("%s gewählt. E benutzt es am Ziel, F sofort."), *Row->DisplayName));
	}
}

float AOWGCharacter::GetCameraDistance() const
{
	return FMath::Clamp(UOWGPlayerSettings::Get().CameraDistance, OWGSettings::Get(TEXT("CameraNear")), OWGSettings::Get(TEXT("CameraFar")));
}

void AOWGCharacter::Zoom(int32 Step)
{
	const AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	if (Player && !Player->PendingBuildable.IsNone())
	{
		TurnPreview(Step);
		return;
	}
	// In Prozent statt in Zentimetern: nah dran fein, weit weg grob
	constexpr float StepFactor = 1.15f;
	UOWGPlayerSettings::Get().CameraDistance = GetCameraDistance() * (Step > 0 ? StepFactor : 1.f / StepFactor);
}

void AOWGCharacter::ZoomIn()
{
	Zoom(-1);
}

void AOWGCharacter::ZoomOut()
{
	Zoom(1);
}

void AOWGCharacter::UseSelectedItem()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->ServerUseItem(GetSelectedItem());
	}
}

void AOWGCharacter::Demolish()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->ServerDemolish();
	}
}

void AOWGCharacter::ToggleMenu()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->OnToggleMenu.Broadcast();
	}
}

void AOWGCharacter::ToggleBuildMenu()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		// Das Menue beginnt immer ohne Bauteil: Wer es schliesst, ohne etwas zu waehlen, baut nicht mehr.
		CancelPreview();
		Player->OnToggleBuildMenu.Broadcast();
	}
}

void AOWGCharacter::ToggleInventory()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->OnToggleInventory.Broadcast();
	}
}

void AOWGCharacter::ToggleSnapping()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->bSnapping = !Player->bSnapping;
	}
}

void AOWGCharacter::ToggleMap()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->OnToggleMap.Broadcast();
	}
}

void AOWGCharacter::TogglePause()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		if (!Player->PendingBuildable.IsNone())
		{
			CancelPreview();
			return;
		}
		Player->OnTogglePause.Broadcast();
	}
}

void AOWGCharacter::OpenWorldChat()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->OnOpenChat.Broadcast(EOWGChatChannel::World);
	}
}

void AOWGCharacter::OpenAllyChat()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->OnOpenChat.Broadcast(EOWGChatChannel::Allies);
	}
}

void AOWGCharacter::RequestPlayers()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->ServerRequestPlayers();
	}
}

void AOWGCharacter::ToggleStats()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->OnToggleStats.Broadcast();
	}
}

void AOWGCharacter::RequestInteract()
{
	ServerInteract(GetSelectedItem());
}

void AOWGCharacter::StartAttack()
{
	// Im Baumodus setzt derselbe Klick das Bauteil.
	AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	if (Player && !Player->PendingBuildable.IsNone())
	{
		// Genau das setzen, was die Vorschau zeigt. Der Server prueft den Platz noch einmal.
		const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
		if (const FOWGBuildableRow* Row = Data.Find<FOWGBuildableRow>(Data.Buildables, Player->PendingBuildable))
		{
			const FOWGPlacement Placement = FOWGPlacement::Aim(*this, *Row, Player->PendingRotation, Player->bSnapping);
			Player->ServerBuild(Player->PendingBuildable,
				Placement.Ship ? Placement.Ship->GetActorTransform().InverseTransformPosition(Placement.Location) : Placement.Location,
				Player->PendingRotation, Placement.Ship);
		}
		return;
	}

	const FOWGItemRow* Hand = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	FVector Point;
	if (Hand && Hand->ProjectileSpeed > 0.f)
	{
		ServerStartDraw();
	}
	else if (Hand && (Hand->ToolType == EOWGToolType::Shovel || Hand->ToolType == EOWGToolType::Pickaxe) && AimAtTerrain(Point))
	{
		ServerDig(Point, /*bFill*/ false);
	}
	else
	{
		ServerAttack(/*bHeavy*/ false);
	}
}

void AOWGCharacter::ReleaseAttack()
{
	const FOWGItemRow* Hand = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	const AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	if (Hand && Hand->ProjectileSpeed > 0.f && Player && Player->PendingBuildable.IsNone())
	{
		ServerShoot(GetControlRotation().Vector());
	}
}

void AOWGCharacter::HeavyAttack()
{
	ServerAttack(/*bHeavy*/ true);
}

void AOWGCharacter::StartBlock()
{
	const AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	if (Player && !Player->PendingBuildable.IsNone())
	{
		CancelPreview();
		return;
	}
	const FOWGItemRow* Hand = Inventory->GetWorn(EOWGEquipSlot::MainHand);
	FVector Point;
	if (Hand && Hand->ToolType == EOWGToolType::Shovel && AimAtTerrain(Point))
	{
		ServerDig(Point, /*bFill*/ true);
		return;
	}
	bWantsBlock = true;
	ServerSetBlocking(true);
}

void AOWGCharacter::StopBlock()
{
	if (bWantsBlock)
	{
		bWantsBlock = false;
		ServerSetBlocking(false);
	}
}

void AOWGCharacter::StopMoving()
{
	Steer(0, 0);
}

void AOWGCharacter::Steer(int32 Throttle, int32 Turn)
{
	// Nur Aenderungen schicken. Der Server merkt sich, was zuletzt galt.
	const FIntPoint Wanted(Throttle, Turn);
	if (Helm && Wanted != SentSteering)
	{
		SentSteering = Wanted;
		ServerSteer(Throttle, Turn);
	}
}

void AOWGCharacter::OnRep_Helm()
{
	SentSteering = FIntPoint(0, 0);
}

void AOWGCharacter::ServerSteer_Implementation(int32 Throttle, int32 Turn)
{
	if (AOWGShip* Ship = Helm ? Cast<AOWGShip>(Helm->GetAttachParentActor()) : nullptr)
	{
		Ship->Steer(this, float(Throttle), float(Turn));
	}
}

void AOWGCharacter::JumpOrDodge()
{
	if (!bWantsBlock || !GetCharacterMovement()->IsMovingOnGround())
	{
		Jump();
		return;
	}
	// In Laufrichtung, im Stand nach hinten
	const FVector Wanted = GetLastMovementInputVector().GetSafeNormal2D();
	const FVector Direction = Wanted.IsNearlyZero() ? GetActorForwardVector() * -1.0 : Wanted;
	if (!HasAuthority())
	{
		Roll(Direction); // sofort zeigen, der Server macht dasselbe und entscheidet, ob es zaehlt
	}
	ServerDodge(Direction);
}

void AOWGCharacter::Roll(const FVector& Direction)
{
	constexpr double RollSpeed = 900.0;
	LaunchCharacter(Direction.GetSafeNormal2D() * RollSpeed + FVector(0.0, 0.0, 120.0), true, true);
}

void AOWGCharacter::CommandPets()
{
	ServerCommandPets();
}

bool AOWGCharacter::AimAtTerrain(FVector& OutPoint) const
{
	const APlayerController* Player = GetController<APlayerController>();
	if (!Player)
	{
		return false;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const double Reach = OWGSettings::Get(TEXT("DigReach")) + FVector::Dist(ViewLocation, GetActorLocation());
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByObjectType(Hit, ViewLocation, ViewLocation + ViewRotation.Vector() * Reach,
		FCollisionObjectQueryParams(ECC_WorldStatic), Params) || !AOWGTerrainChunk::IsTerrain(Hit.GetActor()))
	{
		return false;
	}
	OutPoint = Hit.ImpactPoint;
	return true;
}


void AOWGCharacter::Dismount()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->ServerDismount();
	}
}

void AOWGCharacter::StartSprinting()
{
	ServerSetSprinting(true);
}

void AOWGCharacter::StopSprinting()
{
	ServerSetSprinting(false);
}

void AOWGCharacter::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	bSprinting = bNewSprinting;
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->UpdateMoveSpeed(this);
}

void AOWGCharacter::StartSneaking()
{
	Crouch();
}

void AOWGCharacter::StopSneaking()
{
	UnCrouch();
}

void AOWGCharacter::TurnPreview(int32 Steps)
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		constexpr int32 Full = FOWGPlacement::RotationSteps;
		Player->PendingRotation = uint8((Player->PendingRotation + Steps + Full) % Full);
	}
}

void AOWGCharacter::RotatePreview()
{
	TurnPreview(FOWGPlacement::RotationSteps / 4); // 90 Grad
}

void AOWGCharacter::CancelPreview()
{
	if (AOWGPlayerController* Player = GetController<AOWGPlayerController>())
	{
		Player->PendingBuildable = FName();
	}
}

void AOWGCharacter::UpdatePreview()
{
	const AOWGPlayerController* Player = GetController<AOWGPlayerController>();
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	const FOWGBuildableRow* Row = Player ? Data.Find<FOWGBuildableRow>(Data.Buildables, Player->PendingBuildable) : nullptr;
	const TArray<FTransform> Pieces = Row ? AOWGBuilding::GetPieces(*Row) : TArray<FTransform>();
	PreviewMesh->SetVisibility(Row != nullptr && Pieces.IsEmpty());
	for (int32 Index = Pieces.Num(); Index < PreviewPieces.Num(); ++Index)
	{
		PreviewPieces[Index]->SetVisibility(false);
	}
	if (!Row)
	{
		return;
	}

	const FOWGPlacement Placement = FOWGPlacement::Aim(*this, *Row, Player->PendingRotation, Player->bSnapping);
	const FLinearColor Color = !Placement.Problem.IsEmpty() ? FLinearColor(0.9f, 0.1f, 0.1f)
		: Placement.bSnapped ? FLinearColor(0.1f, 0.5f, 0.9f) : FLinearColor(0.1f, 0.8f, 0.2f);
	const FRotator Turn(0.0, Placement.Yaw, 0.0);
	PreviewMesh->SetWorldLocationAndRotation(Placement.Location + FVector(0.0, 0.0, Row->SizeZ * 50.0 + 1.0), Turn);
	PreviewMesh->SetWorldScale3D(FVector(Row->SizeX, Row->SizeY, Row->SizeZ));
	OWGSurface::SetColor(*PreviewMesh, Color);

	// Treppe, Schraege, Leiter: Man muss sehen, wohin es hinaufgeht.
	const FTransform Place(Turn, Placement.Location + FVector(0.0, 0.0, 1.0));
	for (int32 Index = 0; Index < Pieces.Num(); ++Index)
	{
		if (!PreviewPieces.IsValidIndex(Index))
		{
			UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
			Piece->SetupAttachment(RootComponent);
			Piece->SetUsingAbsoluteLocation(true);
			Piece->SetUsingAbsoluteRotation(true);
			Piece->SetUsingAbsoluteScale(true);
			Piece->SetStaticMesh(PreviewMesh->GetStaticMesh());
			Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Piece->SetCastShadow(false);
			Piece->RegisterComponent();
			PreviewPieces.Add(Piece);
		}
		PreviewPieces[Index]->SetVisibility(true);
		PreviewPieces[Index]->SetWorldTransform(Pieces[Index] * Place);
		OWGSurface::SetColor(*PreviewPieces[Index], Color);
	}
}

void AOWGCharacter::ServerInteract_Implementation(FName SelectedItem)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Interact(this, SelectedItem);
}

void AOWGCharacter::ServerAttack_Implementation(bool bHeavy)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Attack(this, bHeavy);
}

void AOWGCharacter::ServerStartDraw_Implementation()
{
	DrawStart = GetWorld()->GetTimeSeconds();
}

void AOWGCharacter::ServerShoot_Implementation(FVector Direction)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Shoot(this, Direction);
}

void AOWGCharacter::ServerSetBlocking_Implementation(bool bNewBlocking)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->SetBlocking(this, bNewBlocking);
}

void AOWGCharacter::ServerDodge_Implementation(FVector Direction)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Dodge(this, Direction);
}

void AOWGCharacter::ServerCommandPets_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->CommandPets(this);
}

void AOWGCharacter::ServerDig_Implementation(FVector Point, bool bFill)
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Dig(this, Point, bFill);
}

float AOWGCharacter::TakeDamage(float Damage, const FDamageEvent&, AController*, AActor*)
{
	// Absichtlich ohne Super: Leben und Ruestung verwaltet der GameMode.
	if (AOWGGameMode* GameMode = GetWorld()->GetAuthGameMode<AOWGGameMode>())
	{
		GameMode->DamagePlayer(this, Damage);
	}
	return Damage;
}
