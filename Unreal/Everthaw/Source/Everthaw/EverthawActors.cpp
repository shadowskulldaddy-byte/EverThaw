#include "EverthawActors.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "EverthawData.h"
#include "EverthawGameMode.h"
#include "EverthawPlayerController.h"
#include "EverthawVisuals.h"
#include "GameFramework/Pawn.h"

namespace
{
	AEverthawPlayerController* ControllerOf(const AActor* Actor)
	{
		return (Actor && Actor->GetWorld())
			? Actor->GetWorld()->GetFirstPlayerController<AEverthawPlayerController>()
			: nullptr;
	}

	// Flat capped step; zones are flat by design, so nobody needs a navmesh.
	void StepToward(AActor* Actor, const FVector& Target, float Speed, float DeltaSeconds, double KeepZ)
	{
		FVector To = Target - Actor->GetActorLocation();
		To.Z = 0.0;
		const double Distance = To.Size();
		if (Distance < 1.0)
		{
			return;
		}
		const double Step = FMath::Min(Distance, static_cast<double>(Speed * DeltaSeconds));
		FVector Next = Actor->GetActorLocation() + To.GetSafeNormal() * Step;
		Next.Z = KeepZ;
		Actor->SetActorLocation(Next);
		Actor->SetActorRotation(FRotator(0.0, To.Rotation().Yaw, 0.0));
	}
}

AEverthawActorBase::AEverthawActorBase()
{
	PrimaryActorTick.bCanEverTick = false;
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(SceneRoot);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(SceneRoot);
	HeadMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AccentMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AccentMesh"));
	AccentMesh->SetupAttachment(SceneRoot);
	AccentMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AEverthawActorBase::BuildFigure(
	const FLinearColor& BodyColor, const FLinearColor& AccentColor, float Scale)
{
	// Actor origin is the ground under the figure; basic shapes are 100 cm.
	BodyMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Cone")));
	BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, 86.0 * Scale));
	BodyMesh->SetRelativeScale3D(FVector(0.88 * Scale, 0.88 * Scale, 1.72 * Scale));
	EverthawVisuals::ApplyColor(BodyMesh, BodyColor);

	HeadMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Sphere")));
	HeadMesh->SetRelativeLocation(FVector(0.0, 0.0, 186.0 * Scale));
	HeadMesh->SetRelativeScale3D(FVector(0.36 * Scale, 0.36 * Scale, 0.40 * Scale));
	EverthawVisuals::ApplyColor(HeadMesh, FLinearColor(0.72f, 0.55f, 0.42f));

	AccentMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Cube")));
	AccentMesh->SetRelativeLocation(FVector(30.0 * Scale, 0.0, 128.0 * Scale));
	AccentMesh->SetRelativeScale3D(FVector(0.12 * Scale, 0.58 * Scale, 0.20 * Scale));
	EverthawVisuals::ApplyColor(AccentMesh, AccentColor);
}

void AEverthawActorBase::BuildProp(
	const TCHAR* ShapeName, const FLinearColor& Color, const FVector& Scale, double HeightCm)
{
	BodyMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(ShapeName));
	BodyMesh->SetRelativeLocation(FVector(0.0, 0.0, HeightCm));
	BodyMesh->SetRelativeScale3D(Scale);
	EverthawVisuals::ApplyColor(BodyMesh, Color);
}

void AEverthawNPC::InitializeNpc(int32 InNpcIndex)
{
	NpcIndex = InNpcIndex;
	const EverthawData::FNpcInfo Info = EverthawData::GetNpc(NpcIndex);
	DataId = Info.Id;
	DisplayName = Info.Name;
	ZoneIndex = Info.ZoneIndex;
	BuildFigure(Info.Color, FLinearColor(1.0f, 0.62f, 0.10f), 1.0f);
}

AEverthawEnemy::AEverthawEnemy()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AEverthawEnemy::InitializeEnemy(int32 InEnemyIndex, const FVector& InHomeLocation)
{
	EnemyIndex = InEnemyIndex;
	HomeLocation = InHomeLocation;
	const EverthawData::FEnemyInfo Info = EverthawData::GetEnemy(EnemyIndex);
	DataId = Info.Id;
	DisplayName = Info.Name;
	ZoneIndex = Info.ZoneIndex;
	MaxHealth = Info.Health;
	Health = Info.Health;
	bAlive = true;
	bEngaged = false;
	BuildFigure(Info.Color, FLinearColor(0.65f, 0.06f, 0.05f), Info.Scale);
}

bool AEverthawEnemy::ApplyEverthawDamage(int32 Amount)
{
	if (!bAlive || Amount <= 0)
	{
		return false;
	}
	bEngaged = true;
	Health -= Amount;
	if (Health > 0)
	{
		return false;
	}
	bAlive = false;
	bEngaged = false;
	RespawnTimer = 25.0f;
	SetActorHiddenInGame(true);
	if (AEverthawPlayerController* Controller = ControllerOf(this))
	{
		Controller->OnEnemyDefeated(this);
	}
	return true;
}

void AEverthawEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AEverthawPlayerController* Controller = ControllerOf(this);
	// Menus, dialogue, overlays, and the waiting room freeze the world;
	// only the player's zone is simulated at all.
	if (!Controller || !Controller->IsWorldActive() || Controller->GetCurrentZoneIndex() != ZoneIndex)
	{
		return;
	}
	if (!bAlive)
	{
		RespawnTimer -= DeltaSeconds;
		if (RespawnTimer <= 0.0f)
		{
			bAlive = true;
			Health = MaxHealth;
			SetActorLocation(HomeLocation);
			SetActorHiddenInGame(false);
		}
		return;
	}
	const APawn* Player = Controller->GetPawn();
	if (!Player)
	{
		return;
	}
	const FVector PlayerLocation = Player->GetActorLocation();
	const double Distance = FVector::Dist2D(GetActorLocation(), PlayerLocation);
	if (Distance <= 1150.0)
	{
		bEngaged = true;
	}
	if (!bEngaged || Distance > 2400.0)
	{
		bEngaged = false;
		Health = MaxHealth; // leashed foes reset, so kiting across a zone is not a strategy
		StepToward(this, HomeLocation, 300.0f, DeltaSeconds, 0.0);
		return;
	}
	if (Distance > 260.0)
	{
		StepToward(this, PlayerLocation, 350.0f, DeltaSeconds, 0.0);
		return;
	}
	AttackTimer -= DeltaSeconds;
	if (AttackTimer <= 0.0f)
	{
		AttackTimer = 1.6f;
		Controller->ApplyPlayerDamage(EverthawData::GetEnemy(EnemyIndex).Damage, DisplayName);
	}
}

AEverthawCompanion::AEverthawCompanion()
{
	PrimaryActorTick.bCanEverTick = true;
	DataId = TEXT("tally");
	DisplayName = TEXT("Tally, the ledger-moth");
}

void AEverthawCompanion::BeginPlay()
{
	Super::BeginPlay();
	// A moth the size of a tax code: amber body, pale wings, teal seal.
	BuildProp(TEXT("Sphere"), FLinearColor(0.90f, 0.62f, 0.18f), FVector(0.55, 0.40, 0.40), 0.0);
	HeadMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Cube")));
	HeadMesh->SetRelativeLocation(FVector(-10.0, 0.0, 26.0));
	HeadMesh->SetRelativeScale3D(FVector(0.70, 1.70, 0.06));
	EverthawVisuals::ApplyColor(HeadMesh, FLinearColor(0.88f, 0.84f, 0.70f));
	AccentMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Sphere")));
	AccentMesh->SetRelativeLocation(FVector(30.0, 0.0, -16.0));
	AccentMesh->SetRelativeScale3D(FVector(0.22, 0.22, 0.22));
	EverthawVisuals::ApplyColor(AccentMesh, FLinearColor(0.05f, 0.45f, 0.48f));
}

void AEverthawCompanion::SnapToPlayer()
{
	if (AEverthawPlayerController* Controller = ControllerOf(this))
	{
		ZoneIndex = Controller->GetCurrentZoneIndex();
		if (const APawn* Player = Controller->GetPawn())
		{
			SetActorLocation(Player->GetActorLocation() + FVector(-220.0, 180.0, 160.0));
		}
	}
}

void AEverthawCompanion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AEverthawPlayerController* Controller = ControllerOf(this);
	if (!Controller || !Controller->IsWorldActive() || !Controller->GetPawn())
	{
		return;
	}
	ZoneIndex = Controller->GetCurrentZoneIndex();
	BobTime += DeltaSeconds;
	const APawn* Player = Controller->GetPawn();
	const FRotator Facing(0.0, Player->GetActorRotation().Yaw, 0.0);
	const FVector Desired = Player->GetActorLocation()
		- Facing.Vector() * 260.0
		+ FVector(-Facing.Vector().Y, Facing.Vector().X, 0.0) * 190.0;
	// Lost Tally (a zone teleport, a fall) simply re-files itself beside you.
	if (FVector::Dist2D(GetActorLocation(), Desired) > 4000.0)
	{
		SnapToPlayer();
	}
	else
	{
		StepToward(this, Desired, 950.0f, DeltaSeconds,
			300.0 + 35.0 * FMath::Sin(BobTime * 3.0f));
	}

	AttackTimer -= DeltaSeconds;
	if (AttackTimer > 0.0f || !GetWorld())
	{
		return;
	}
	AEverthawGameMode* GameMode = GetWorld()->GetAuthGameMode<AEverthawGameMode>();
	if (!GameMode)
	{
		return;
	}
	AEverthawEnemy* Best = nullptr;
	double BestDistance = 1500.0;
	for (AEverthawEnemy* Enemy : GameMode->GetEnemies())
	{
		if (!Enemy || !Enemy->IsEngaged() || Enemy->ZoneIndex != ZoneIndex)
		{
			continue;
		}
		const double Distance = FVector::Dist2D(GetActorLocation(), Enemy->GetActorLocation());
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Enemy;
		}
	}
	if (Best)
	{
		AttackTimer = 2.4f;
		Best->ApplyEverthawDamage(5 + Controller->GetLevel() * 2);
	}
}

AEverthawPickup::AEverthawPickup()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AEverthawPickup::InitializePickup(int32 InZoneIndex, int32 InSlotIndex, const FString& InItemId)
{
	ZoneIndex = InZoneIndex;
	SlotIndex = InSlotIndex;
	ItemId = InItemId;
	DataId = InItemId;
	const int32 ItemIndex = EverthawData::FindItemIndex(InItemId);
	DisplayName = ItemIndex >= 0 ? EverthawData::GetItem(ItemIndex).Name : InItemId;
	BuildProp(TEXT("Cube"), FLinearColor(0.45f, 0.28f, 0.10f), FVector(0.9, 0.9, 0.7), 45.0);
	AccentMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Sphere")));
	AccentMesh->SetRelativeLocation(FVector(0.0, 0.0, 120.0));
	AccentMesh->SetRelativeScale3D(FVector(0.35, 0.35, 0.35));
	EverthawVisuals::ApplyColor(AccentMesh, FLinearColor(1.0f, 0.70f, 0.22f));
}

void AEverthawPickup::MarkCollected()
{
	bAvailable = false;
	RespawnTimer = 60.0f;
	SetActorHiddenInGame(true);
}

void AEverthawPickup::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bAvailable)
	{
		return;
	}
	AEverthawPlayerController* Controller = ControllerOf(this);
	if (!Controller || !Controller->IsWorldActive())
	{
		return;
	}
	RespawnTimer -= DeltaSeconds;
	if (RespawnTimer <= 0.0f)
	{
		bAvailable = true;
		SetActorHiddenInGame(false);
	}
}

void AEverthawQuestActor::InitializeQuestActor(int32 InZoneIndex, int32 InSlotIndex)
{
	ZoneIndex = InZoneIndex;
	SlotIndex = InSlotIndex;
	DataId = FString::Printf(TEXT("objective_%d_%d"), InZoneIndex, InSlotIndex);
	DisplayName = TEXT("Contract objective");
	const FLinearColor Accent = EverthawData::GetZone(InZoneIndex).AccentColor;
	BuildProp(TEXT("Cylinder"), FLinearColor(0.16f, 0.12f, 0.09f), FVector(0.16, 0.16, 2.6), 130.0);
	AccentMesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(TEXT("Sphere")));
	AccentMesh->SetRelativeLocation(FVector(0.0, 0.0, 300.0));
	AccentMesh->SetRelativeScale3D(FVector(0.65, 0.65, 0.80));
	EverthawVisuals::ApplyColor(AccentMesh, Accent);
	SetActorHiddenInGame(true); // the GameMode shows it when a contract needs it
}
