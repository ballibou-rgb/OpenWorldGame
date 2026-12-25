#include "OWGCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/LocalPlayer.h"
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
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGGameMode.h"
#include "OWGInventoryComponent.h"
#include "OWGTypes.h"
#include "UObject/ConstructorHelpers.h"

AOWGCharacter::AOWGCharacter()
{
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	GetCapsuleComponent()->InitCapsuleSize(40.f, 90.f);
	Inventory = CreateDefaultSubobject<UOWGInventoryComponent>(TEXT("Inventory"));

	// Die Figur dreht sich in Laufrichtung, die Kamera folgt der Maus.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 540.f, 0.f);
	Movement->MaxWalkSpeed = 450.f;
	Movement->JumpZVelocity = 450.f;

	USpringArmComponent* CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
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

	UStaticMeshComponent* Face = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Face"));
	Face->SetupAttachment(RootComponent);
	Face->SetStaticMesh(Cube.Object);
	Face->SetRelativeLocation(FVector(35.f, 0.f, 60.f));
	Face->SetRelativeScale3D(FVector(0.2f, 0.4f, 0.15f));
	Face->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AOWGCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGCharacter, Epoch);
	DOREPLIFETIME(AOWGCharacter, bFemale);
}

void AOWGCharacter::SetIdentity(const FOWGCharacterSummary& Summary)
{
	Epoch = Summary.Epoch;
	bFemale = Summary.bFemale;
	OnRep_Appearance();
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
	if (UMaterialInstanceDynamic* Material = Body->CreateAndSetMaterialInstanceDynamic(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Row->Color)));
	}
}

void AOWGCharacter::CreateInput()
{
	MoveAction = NewObject<UInputAction>(this);
	MoveAction->ValueType = EInputActionValueType::Axis2D;
	LookAction = NewObject<UInputAction>(this);
	LookAction->ValueType = EInputActionValueType::Axis2D;
	JumpAction = NewObject<UInputAction>(this);
	JumpAction->ValueType = EInputActionValueType::Boolean;
	InteractAction = NewObject<UInputAction>(this);
	InteractAction->ValueType = EInputActionValueType::Boolean;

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
	InputMapping->MapKey(InteractAction, EKeys::LeftMouseButton);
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
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AOWGCharacter::Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(InteractAction, ETriggerEvent::Started, this, &AOWGCharacter::RequestInteract);
}

void AOWGCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Direction = Value.Get<FVector2D>();
	const FRotationMatrix CameraYaw(FRotator(0.f, GetControlRotation().Yaw, 0.f));
	AddMovementInput(CameraYaw.GetUnitAxis(EAxis::X), Direction.Y);
	AddMovementInput(CameraYaw.GetUnitAxis(EAxis::Y), Direction.X);
}

void AOWGCharacter::Look(const FInputActionValue& Value)
{
	// Pitch umkehren: Maus nach oben = Blick nach oben.
	const FVector2D Delta = Value.Get<FVector2D>();
	AddControllerYawInput(Delta.X);
	AddControllerPitchInput(-Delta.Y);
}

void AOWGCharacter::RequestInteract()
{
	ServerInteract();
}

void AOWGCharacter::ServerInteract_Implementation()
{
	GetWorld()->GetAuthGameMode<AOWGGameMode>()->Interact(this);
}
