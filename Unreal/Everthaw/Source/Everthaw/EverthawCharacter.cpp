#include "EverthawCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "EverthawVisuals.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

AEverthawCharacter::AEverthawCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	// Capsule: 42 cm radius, 96 cm half height (a 1.92 m Thawwarden).
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	// The camera orbits freely; the body turns toward where it walks.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		Movement->bOrientRotationToMovement = true;
		Movement->RotationRate = FRotator(0.0, 540.0, 0.0);
		Movement->MaxWalkSpeed = 520.0f;
		Movement->JumpZVelocity = 700.0f;
		Movement->AirControl = 0.35f;
	}

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 520.0f;
	CameraBoom->TargetOffset = FVector(0.0, 0.0, 80.0);
	CameraBoom->bUsePawnControlRotation = true;
	// No camera collision probe: the opening is open docks and shallows,
	// and a probe that snags on runtime geometry is worse than a rare clip
	// through a rooftop.
	CameraBoom->bDoCollisionTest = false;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->FieldOfView = 80.0f;

	// Placeholder body, given meshes in BeginPlay. Visual only: the capsule
	// does all collision, so these can never block or push the player.
	CloakMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CloakMesh"));
	CloakMesh->SetupAttachment(RootComponent);
	CloakMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(RootComponent);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ScarfMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ScarfMesh"));
	ScarfMesh->SetupAttachment(RootComponent);
	ScarfMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEverthawCharacter::BeginPlay()
{
	Super::BeginPlay();

	// Basic shapes are 100 cm and centred; the capsule centre is the actor
	// origin, 96 cm above the feet.
	if (CloakMesh)
	{
		CloakMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Cone")));
		CloakMesh->SetRelativeLocation(FVector(0.0, 0.0, -10.0));
		CloakMesh->SetRelativeScale3D(FVector(0.85, 0.85, 1.7));
	}
	if (HeadMesh)
	{
		HeadMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Sphere")));
		HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 82.0));
		HeadMesh->SetRelativeScale3D(FVector(0.34, 0.34, 0.38));
		EverthawVisuals::ApplyColor(HeadMesh, FLinearColor(0.72f, 0.52f, 0.38f));
	}
	if (ScarfMesh)
	{
		// A festival scarf, so the player reads at a distance and the front
		// of the character is obvious.
		ScarfMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Cube")));
		ScarfMesh->SetRelativeLocation(FVector(26.0, 0.0, 55.0));
		ScarfMesh->SetRelativeScale3D(FVector(0.12, 0.55, 0.18));
		EverthawVisuals::ApplyColor(ScarfMesh, FLinearColor(0.95f, 0.62f, 0.10f));
	}

	bVisualsBuilt = true;
	SetCloakColor(PendingCloakColor);
}

void AEverthawCharacter::SetCloakColor(const FLinearColor& Color)
{
	PendingCloakColor = Color;
	if (bVisualsBuilt && CloakMesh)
	{
		EverthawVisuals::ApplyColor(CloakMesh, Color);
	}
}
