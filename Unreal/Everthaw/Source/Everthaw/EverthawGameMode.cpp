#include "EverthawGameMode.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/EngineTypes.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EverthawActors.h"
#include "EverthawCharacter.h"
#include "EverthawData.h"
#include "EverthawHUD.h"
#include "EverthawPlayerController.h"
#include "EverthawVisuals.h"

namespace
{
	// Meltwater palette: purchased-spring teal water, sun-bleached sand,
	// festival amber, and one suspiciously white patch of contraband snow.
	const FLinearColor WaterColor(0.015f, 0.22f, 0.30f);
	const FLinearColor ShallowColor(0.05f, 0.42f, 0.45f);
	const FLinearColor SandColor(0.62f, 0.50f, 0.30f);
	const FLinearColor DockColor(0.30f, 0.18f, 0.09f);
	const FLinearColor DarkWood(0.16f, 0.10f, 0.06f);
	const FLinearColor SnowColor(0.90f, 0.94f, 1.00f);
	const FLinearColor LeafColor(0.05f, 0.32f, 0.12f);
	const FLinearColor AmberColor(1.00f, 0.62f, 0.10f);
	const FLinearColor UnlitColor(0.10f, 0.12f, 0.16f);
}

AEverthawGameMode::AEverthawGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = AEverthawCharacter::StaticClass();
	PlayerControllerClass = AEverthawPlayerController::StaticClass();
	HUDClass = AEverthawHUD::StaticClass();
}

void AEverthawGameMode::BeginPlay()
{
	Super::BeginPlay();
	BuildWorld();
}

void AEverthawGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer)
	{
		return;
	}
	// Build first: the player must never spawn over a void, even for a frame.
	BuildWorld();
	const FTransform SpawnTransform(
		FRotator(0.0, 0.0, 0.0), EverthawData::SpawnLocation());
	RestartPlayerAtTransform(NewPlayer, SpawnTransform);
}

void AEverthawGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	MarkerTime += DeltaSeconds;

	if (!GetWorld())
	{
		return;
	}
	AEverthawPlayerController* Controller =
		GetWorld()->GetFirstPlayerController<AEverthawPlayerController>();
	for (AEverthawQuestActor* QuestActor : QuestActors)
	{
		if (QuestActor)
		{
			QuestActor->SetActorHiddenInGame(!Controller ||
				!Controller->IsObjectiveSlotActive(QuestActor->ZoneIndex, QuestActor->SlotIndex));
		}
	}
	if (!ObjectiveMarker)
	{
		return;
	}
	FVector Objective = FVector::ZeroVector;
	const bool bShow = Controller &&
		Controller->GetScreen() == EEverthawScreen::Playing &&
		Controller->GetObjectiveLocation(Objective);

	ObjectiveMarker->SetActorHiddenInGame(!bShow);
	if (bShow)
	{
		const float Bob = 40.0f * FMath::Sin(MarkerTime * 2.4f);
		ObjectiveMarker->SetActorLocation(
			FVector(Objective.X, Objective.Y, 460.0 + Bob));
		ObjectiveMarker->SetActorRotation(
			FRotator(180.0, MarkerTime * 70.0, 0.0));
	}
}

void AEverthawGameMode::BuildWorld()
{
	if (bWorldBuilt || !GetWorld())
	{
		return;
	}
	bWorldBuilt = true;

	BuildLighting();
	BuildShallows();
	BuildVillage();
	BuildLanternsAndPippa();
	for (int32 ZoneIndex = 0; ZoneIndex < EverthawData::ZoneCount(); ++ZoneIndex)
	{
		if (ZoneIndex != 1) // the Shallows are authored above
		{
			BuildZone(ZoneIndex);
		}
	}
	SpawnActors();

	ObjectiveMarker = SpawnShape(TEXT("Cone"),
		FVector(0.0, 0.0, 460.0), FVector(0.7, 0.7, 1.2),
		AmberColor, false, FRotator(180.0, 0.0, 0.0));
	if (ObjectiveMarker)
	{
		ObjectiveMarker->SetActorHiddenInGame(true);
	}
}

AStaticMeshActor* AEverthawGameMode::SpawnShape(
	const TCHAR* ShapeName,
	const FVector& Location,
	const FVector& Scale,
	const FLinearColor& Color,
	bool bCollide,
	const FRotator& Rotation)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	AStaticMeshActor* Actor = World->SpawnActor<AStaticMeshActor>(Location, Rotation);
	if (!Actor)
	{
		return nullptr;
	}
	if (UStaticMeshComponent* Mesh = Actor->GetStaticMeshComponent())
	{
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(EverthawVisuals::LoadBasicShape(ShapeName));
		Mesh->SetCollisionEnabled(
			bCollide ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		EverthawVisuals::ApplyColor(Mesh, Color);
	}
	Actor->SetActorScale3D(Scale);
	return Actor;
}

void AEverthawGameMode::BuildLighting()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Eternal spring, late afternoon, slightly too warm for the season.
	if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(
		FVector(0.0, 0.0, 3000.0), FRotator(-42.0, -35.0, 0.0)))
	{
		if (UDirectionalLightComponent* Light = Sun->GetComponent())
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetAtmosphereSunLight(true);
			Light->SetLightColor(FLinearColor(1.0f, 0.90f, 0.78f));
		}
	}

	World->SpawnActor<ASkyAtmosphere>(FVector::ZeroVector, FRotator::ZeroRotator);

	if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(
		FVector(0.0, 0.0, 1000.0), FRotator::ZeroRotator))
	{
		if (USkyLightComponent* Light = Sky->GetLightComponent())
		{
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetRealTimeCapture(true);
		}
	}

	if (AExponentialHeightFog* Fog = World->SpawnActor<AExponentialHeightFog>(
		FVector(0.0, 0.0, 0.0), FRotator::ZeroRotator))
	{
		if (UExponentialHeightFogComponent* Component = Fog->GetComponent())
		{
			Component->SetFogDensity(0.0015f);
		}
	}
}

void AEverthawGameMode::BuildShallows()
{
	// Everything here is flat and walkable on purpose. The opening teaches
	// movement and interaction, so there is no platforming, no swimming,
	// and no way to get stuck: the shallows are shallow.
	SpawnShape(TEXT("Cube"), FVector(0.0, 0.0, -70.0),
		FVector(400.0, 400.0, 1.0), WaterColor);                 // open water, top at -20
	SpawnShape(TEXT("Cube"), FVector(200.0, 0.0, -58.0),
		FVector(96.0, 64.0, 1.0), ShallowColor);                 // pale shallows, top at -8
	SpawnShape(TEXT("Cube"), FVector(200.0, 0.0, -50.0),
		FVector(66.0, 38.0, 1.0), SandColor);                    // sandbar village, top at 0

	// Dock from the landing, past Pippa, toward the festival ground.
	SpawnShape(TEXT("Cube"), FVector(-1400.0, 120.0, 9.0),
		FVector(26.0, 4.2, 0.18), DockColor);
	SpawnShape(TEXT("Cube"), FVector(500.0, -500.0, 9.0),
		FVector(20.0, 3.2, 0.18), DockColor);
	SpawnShape(TEXT("Cube"), FVector(1800.0, 250.0, 9.0),
		FVector(18.0, 3.2, 0.18), DockColor);

	// Dock piles and mooring posts.
	for (int32 Index = 0; Index < 9; ++Index)
	{
		const double X = -2500.0 + Index * 300.0;
		SpawnShape(TEXT("Cylinder"), FVector(X, -110.0, 60.0),
			FVector(0.22, 0.22, 1.6), DarkWood);
		SpawnShape(TEXT("Cylinder"), FVector(X, 350.0, 60.0),
			FVector(0.22, 0.22, 1.6), DarkWood);
	}

	// Boats that travel between rooftops when the tide feels like it.
	const FVector Boats[] =
	{
		FVector(-1600.0, -2600.0, 0.0), FVector(900.0, 2700.0, 0.0),
		FVector(2800.0, -2400.0, 0.0)
	};
	for (const FVector& Boat : Boats)
	{
		SpawnShape(TEXT("Cube"), Boat + FVector(0.0, 0.0, 35.0),
			FVector(5.5, 1.8, 0.7), DarkWood);
		SpawnShape(TEXT("Cylinder"), Boat + FVector(0.0, 0.0, 300.0),
			FVector(0.14, 0.14, 5.2), DarkWood);
		SpawnShape(TEXT("Cube"), Boat + FVector(70.0, 0.0, 340.0),
			FVector(1.6, 0.06, 3.2), FLinearColor(0.85f, 0.80f, 0.66f), false);
	}

	// Contraband snow, melting in purchased spring. Nobody saw anything.
	SpawnShape(TEXT("Cylinder"), FVector(2650.0, 1450.0, 6.0),
		FVector(6.0, 6.0, 0.12), SnowColor, false);
	SpawnShape(TEXT("Sphere"), FVector(2550.0, 1380.0, 45.0),
		FVector(1.1, 1.1, 0.8), SnowColor);
	SpawnShape(TEXT("Sphere"), FVector(2780.0, 1520.0, 35.0),
		FVector(0.8, 0.8, 0.6), SnowColor);
}

void AEverthawGameMode::SpawnHouse(
	const FVector& Base, const FLinearColor& Wall, const FLinearColor& Roof)
{
	// A flood-farmer house on stilts, roof first in every sense.
	const double StiltX[] = { -260.0, 260.0 };
	const double StiltY[] = { -210.0, 210.0 };
	for (double X : StiltX)
	{
		for (double Y : StiltY)
		{
			SpawnShape(TEXT("Cylinder"), Base + FVector(X, Y, 90.0),
				FVector(0.24, 0.24, 1.8), DarkWood);
		}
	}
	SpawnShape(TEXT("Cube"), Base + FVector(0.0, 0.0, 185.0),
		FVector(6.6, 5.4, 0.2), DockColor);
	SpawnShape(TEXT("Cube"), Base + FVector(0.0, 0.0, 360.0),
		FVector(6.0, 5.0, 3.3), Wall);
	SpawnShape(TEXT("Cone"), Base + FVector(0.0, 0.0, 650.0),
		FVector(7.6, 6.6, 2.6), Roof);
	SpawnShape(TEXT("Cube"), Base + FVector(-305.0, 0.0, 320.0),
		FVector(0.12, 1.0, 2.2), DarkWood, false);
	SpawnShape(TEXT("Cube"), Base + FVector(-305.0, 160.0, 420.0),
		FVector(0.12, 0.8, 0.8), AmberColor, false);
	SpawnShape(TEXT("Cube"), Base + FVector(-305.0, -160.0, 420.0),
		FVector(0.12, 0.8, 0.8), AmberColor, false);
}

void AEverthawGameMode::SpawnTree(const FVector& Base, float Height)
{
	SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, Height * 0.5),
		FVector(0.35, 0.35, Height / 100.0), DarkWood);
	SpawnShape(TEXT("Sphere"), Base + FVector(0.0, 0.0, Height + 170.0),
		FVector(3.2, 3.2, 2.8), LeafColor, false);
	SpawnShape(TEXT("Sphere"), Base + FVector(150.0, 90.0, Height + 40.0),
		FVector(2.0, 2.0, 1.8), LeafColor, false);
}

void AEverthawGameMode::BuildVillage()
{
	SpawnHouse(FVector(-700.0, 1350.0, 0.0),
		FLinearColor(0.72f, 0.62f, 0.44f), FLinearColor(0.45f, 0.14f, 0.08f));
	SpawnHouse(FVector(700.0, 1450.0, 0.0),
		FLinearColor(0.55f, 0.68f, 0.66f), FLinearColor(0.10f, 0.30f, 0.34f));
	SpawnHouse(FVector(1950.0, 1300.0, 0.0),
		FLinearColor(0.78f, 0.66f, 0.40f), FLinearColor(0.60f, 0.30f, 0.06f));
	SpawnHouse(FVector(-300.0, -1500.0, 0.0),
		FLinearColor(0.68f, 0.58f, 0.48f), FLinearColor(0.12f, 0.34f, 0.30f));
	SpawnHouse(FVector(1650.0, -1450.0, 0.0),
		FLinearColor(0.74f, 0.60f, 0.38f), FLinearColor(0.50f, 0.16f, 0.10f));
	SpawnHouse(FVector(2950.0, 750.0, 0.0),
		FLinearColor(0.60f, 0.70f, 0.68f), FLinearColor(0.42f, 0.18f, 0.08f));

	const FVector Trees[] =
	{
		FVector(-2400.0, 1200.0, 0.0), FVector(-1700.0, -1300.0, 0.0),
		FVector(100.0, 1500.0, 0.0),   FVector(1200.0, -1550.0, 0.0),
		FVector(2450.0, -1250.0, 0.0), FVector(-2600.0, -600.0, 0.0),
		FVector(3100.0, -500.0, 0.0)
	};
	for (int32 Index = 0; Index < 7; ++Index)
	{
		SpawnTree(Trees[Index], 380.0f + (Index % 3) * 90.0f);
	}

	// Festival crates, barrels, and bunting poles near the dock.
	const FVector Crates[] =
	{
		FVector(-1750.0, 650.0, 0.0), FVector(-1600.0, 700.0, 0.0),
		FVector(950.0, -250.0, 0.0),  FVector(2050.0, 650.0, 0.0)
	};
	for (const FVector& Crate : Crates)
	{
		SpawnShape(TEXT("Cube"), Crate + FVector(0.0, 0.0, 55.0),
			FVector(1.1, 1.1, 1.1), DockColor);
		SpawnShape(TEXT("Cylinder"), Crate + FVector(170.0, 40.0, 55.0),
			FVector(0.75, 0.75, 1.1), DarkWood);
	}

	const FLinearColor Bunting[] =
	{
		AmberColor, FLinearColor(0.05f, 0.45f, 0.48f),
		FLinearColor(0.70f, 0.14f, 0.20f), FLinearColor(0.35f, 0.16f, 0.60f)
	};
	for (int32 Pole = 0; Pole < 5; ++Pole)
	{
		const double X = -400.0 + Pole * 650.0;
		SpawnShape(TEXT("Cylinder"), FVector(X, 520.0, 220.0),
			FVector(0.12, 0.12, 4.4), DarkWood);
		for (int32 Flag = 0; Flag < 4; ++Flag)
		{
			SpawnShape(TEXT("Cone"),
				FVector(X + 110.0 + Flag * 140.0, 520.0, 410.0 - (Flag % 2) * 35.0),
				FVector(0.45, 0.08, 0.7), Bunting[(Pole + Flag) % 4],
				false, FRotator(180.0, 0.0, 0.0));
		}
	}

	// The road sign to a city that is not in this slice yet.
	SpawnShape(TEXT("Cylinder"), FVector(2750.0, 150.0, 150.0),
		FVector(0.14, 0.14, 3.0), DarkWood);
	SpawnShape(TEXT("Cube"), FVector(2750.0, 150.0, 300.0),
		FVector(2.4, 0.12, 0.55), DockColor, false);
}

void AEverthawGameMode::SpawnLanternPost(const FVector& Base)
{
	SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, 30.0),
		FVector(1.5, 1.5, 0.6), FLinearColor(0.32f, 0.34f, 0.36f));
	SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, 190.0),
		FVector(0.16, 0.16, 3.8), DarkWood);
	SpawnShape(TEXT("Cone"), Base + FVector(0.0, 0.0, 445.0),
		FVector(1.0, 1.0, 0.7), FLinearColor(0.10f, 0.30f, 0.34f), false);

	AStaticMeshActor* Flame = SpawnShape(TEXT("Sphere"),
		Base + FVector(0.0, 0.0, 375.0), FVector(0.62, 0.62, 0.78),
		UnlitColor, false);
	LanternFlames.Add(Flame);

	if (UWorld* World = GetWorld())
	{
		if (APointLight* Glow = World->SpawnActor<APointLight>(
			Base + FVector(0.0, 0.0, 390.0), FRotator::ZeroRotator))
		{
			if (UPointLightComponent* Light = Glow->PointLightComponent)
			{
				Light->SetMobility(EComponentMobility::Movable);
				Light->SetUseInverseSquaredFalloff(false);
				Light->SetIntensity(1.6f);
				Light->SetAttenuationRadius(900.0f);
				Light->SetLightColor(AmberColor);
			}
		}
	}
}

void AEverthawGameMode::BuildLanternsAndPippa()
{
	for (int32 Index = 0; Index < EverthawData::LanternCount(); ++Index)
	{
		SpawnLanternPost(EverthawData::LanternLocation(Index));
	}

	// Pippa herself is an AEverthawNPC (SpawnActors); this is her stamp desk.
	const FVector Pippa = EverthawData::PippaLocation();
	SpawnShape(TEXT("Cube"), Pippa + FVector(120.0, 160.0, 55.0),
		FVector(1.6, 0.8, 1.1), DockColor);
	SpawnShape(TEXT("Cube"), Pippa + FVector(120.0, 160.0, 118.0),
		FVector(0.7, 0.5, 0.08), FLinearColor(0.88f, 0.84f, 0.70f), false);
}

void AEverthawGameMode::RefreshQuestVisuals()
{
	AEverthawPlayerController* Controller = GetWorld()
		? GetWorld()->GetFirstPlayerController<AEverthawPlayerController>()
		: nullptr;

	for (int32 Index = 0; Index < LanternFlames.Num(); ++Index)
	{
		if (AStaticMeshActor* Flame = LanternFlames[Index])
		{
			const bool bLit = Controller && Controller->IsLanternLit(Index);
			EverthawVisuals::ApplyColor(
				Flame->GetStaticMeshComponent(), bLit ? AmberColor : UnlitColor);
		}
	}
}

void AEverthawGameMode::BuildZone(int32 ZoneIndex)
{
	// One flat, walkable, themed island per zone. Flat on purpose, like the
	// Shallows: no navmesh, no swimming, no way to get stuck, and the manual
	// enemy/companion movement in EverthawActors.cpp is always valid.
	const EverthawData::FZoneInfo Zone = EverthawData::GetZone(ZoneIndex);
	const FVector C = EverthawData::ZoneCenter(ZoneIndex);

	SpawnShape(TEXT("Cube"), C + FVector(0.0, 0.0, -60.0),
		FVector(76.0, 58.0, 1.2), Zone.GroundColor);            // top at 0
	SpawnShape(TEXT("Cube"), C + FVector(0.0, 0.0, 4.0),
		FVector(68.0, 3.4, 0.08), Zone.PropColor, false);       // main road
	SpawnShape(TEXT("Cylinder"), C + FVector(-2400.0, 0.0, 6.0),
		FVector(5.0, 5.0, 0.12), Zone.AccentColor, false);      // landing pad

	// Perimeter the player cannot jump: hedges, rubble, ice, or market rails
	// depending only on the palette. The fall rescue stays as a backstop.
	SpawnShape(TEXT("Cube"), C + FVector(3400.0, 0.0, 170.0), FVector(1.2, 52.0, 3.4), Zone.AccentColor);
	SpawnShape(TEXT("Cube"), C + FVector(-3400.0, 0.0, 170.0), FVector(1.2, 52.0, 3.4), Zone.AccentColor);
	SpawnShape(TEXT("Cube"), C + FVector(0.0, 2600.0, 170.0), FVector(69.0, 1.2, 3.4), Zone.AccentColor);
	SpawnShape(TEXT("Cube"), C + FVector(0.0, -2600.0, 170.0), FVector(69.0, 1.2, 3.4), Zone.AccentColor);

	// The landmark, north of the road, big enough to navigate by.
	const FVector Landmark = C + FVector(-400.0, 2050.0, 0.0);
	SpawnShape(TEXT("Cylinder"), Landmark + FVector(0.0, 0.0, 650.0),
		FVector(2.2, 2.2, 13.0), Zone.PropColor);
	SpawnShape(TEXT("Cone"), Landmark + FVector(0.0, 0.0, 1550.0),
		FVector(4.2, 4.2, 5.0), Zone.AccentColor, false);
	SpawnShape(TEXT("Sphere"), Landmark + FVector(0.0, 0.0, 1950.0),
		FVector(1.1, 1.1, 1.1), AmberColor, false);

	// Deterministic dressing, kept off the road and the landing.
	static const FVector Spots[] =
	{
		FVector(-2600.0, 1500.0, 0.0), FVector(-1800.0, -1700.0, 0.0),
		FVector(-900.0, 1200.0, 0.0),  FVector(-500.0, -2100.0, 0.0),
		FVector(400.0, 2100.0, 0.0),   FVector(700.0, -700.0, 0.0),
		FVector(1300.0, 1900.0, 0.0),  FVector(1700.0, -1900.0, 0.0),
		FVector(2200.0, 1100.0, 0.0),  FVector(2700.0, -900.0, 0.0),
		FVector(3000.0, 1900.0, 0.0),  FVector(-2900.0, -600.0, 0.0)
	};
	for (int32 Index = 0; Index < 12; ++Index)
	{
		SpawnZoneProp(ZoneIndex, C + Spots[Index], Index);
	}

	// Zone sign at the landing, like the Shallows road sign.
	SpawnShape(TEXT("Cylinder"), C + FVector(-2150.0, 420.0, 150.0),
		FVector(0.14, 0.14, 3.0), DarkWood);
	SpawnShape(TEXT("Cube"), C + FVector(-2150.0, 420.0, 300.0),
		FVector(2.6, 0.12, 0.6), Zone.PropColor, false);
}

void AEverthawGameMode::SpawnZoneProp(int32 ZoneIndex, const FVector& Base, int32 Variant)
{
	const EverthawData::FZoneInfo Zone = EverthawData::GetZone(ZoneIndex);
	const double Tall = 420.0 + (Variant % 3) * 130.0;
	switch (Zone.Motif)
	{
	case 0: // Solmere: purchased-spring houses and blossom trees
		if (Variant % 2 == 0) { SpawnHouse(Base, Zone.PropColor, Zone.AccentColor); }
		else { SpawnTree(Base, static_cast<float>(Tall)); }
		break;
	case 2: // Glasswood: stained-glass trunks, prism canopies
		SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, Tall * 0.5),
			FVector(0.4, 0.4, Tall / 100.0), Zone.PropColor);
		SpawnShape(TEXT("Cone"), Base + FVector(0.0, 0.0, Tall + 260.0),
			FVector(2.6, 2.6, 5.2), (Variant % 2) ? Zone.AccentColor : AmberColor, false);
		break;
	case 3: // Paused wars: gravestones and still banners
		SpawnShape(TEXT("Cube"), Base + FVector(0.0, 0.0, 90.0),
			FVector(0.9, 0.18, 1.8), Zone.PropColor);
		SpawnShape(TEXT("Cylinder"), Base + FVector(160.0, 0.0, 240.0),
			FVector(0.1, 0.1, 4.8), DarkWood);
		SpawnShape(TEXT("Cube"), Base + FVector(300.0, 0.0, 400.0),
			FVector(2.6, 0.06, 1.2), Zone.AccentColor, false);
		break;
	case 4: // Counting-house: drowned pillars and ledger stacks
		SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, Tall * 0.5),
			FVector(0.9, 0.9, Tall / 100.0), Zone.PropColor);
		SpawnShape(TEXT("Cube"), Base + FVector(220.0, 80.0, 60.0),
			FVector(1.4, 1.0, 1.2), Zone.AccentColor);
		break;
	case 5: // Cinderfall: furnace stacks and coal-hearts
		SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, Tall * 0.5),
			FVector(1.3, 1.3, Tall / 100.0), Zone.PropColor);
		SpawnShape(TEXT("Sphere"), Base + FVector(0.0, 0.0, Tall + 90.0),
			FVector(0.9, 0.9, 0.9), Zone.AccentColor, false);
		break;
	case 6: // Tollway: memory toll posts, hung with bottles
		SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, 260.0),
			FVector(0.14, 0.14, 5.2), DarkWood);
		SpawnShape(TEXT("Cube"), Base + FVector(0.0, 0.0, 520.0),
			FVector(2.2, 0.1, 0.14), DarkWood, false);
		SpawnShape(TEXT("Sphere"), Base + FVector(-80.0, 0.0, 430.0),
			FVector(0.32, 0.32, 0.45), Zone.AccentColor, false);
		SpawnShape(TEXT("Sphere"), Base + FVector(80.0, 0.0, 400.0),
			FVector(0.32, 0.32, 0.45), AmberColor, false);
		break;
	case 7: // Upside-Down Market: floating isles overhead, stalls below
		SpawnShape(TEXT("Cone"), Base + FVector(0.0, 0.0, 1150.0),
			FVector(4.5, 4.5, 3.2), Zone.PropColor, false, FRotator(180.0, 0.0, 0.0));
		SpawnShape(TEXT("Cube"), Base + FVector(0.0, 0.0, 130.0),
			FVector(2.4, 1.4, 2.6), DarkWood);
		SpawnShape(TEXT("Cone"), Base + FVector(0.0, 0.0, 330.0),
			FVector(3.0, 2.0, 1.0), (Variant % 2) ? Zone.AccentColor : AmberColor, false);
		break;
	case 8: // Salt Cathedral: leviathan ribs
		SpawnShape(TEXT("Cylinder"), Base + FVector(0.0, 0.0, 420.0),
			FVector(0.28, 0.28, 9.5), Zone.PropColor, true,
			FRotator((Variant % 2) ? 32.0 : -32.0, 0.0, 0.0));
		break;
	case 9: // Frostline: ice teeth and customs crates
		SpawnShape(TEXT("Cone"), Base + FVector(0.0, 0.0, Tall * 0.6),
			FVector(1.8, 1.8, Tall / 55.0), Zone.PropColor);
		SpawnShape(TEXT("Cube"), Base + FVector(240.0, 60.0, 55.0),
			FVector(1.1, 1.1, 1.1), DarkWood);
		break;
	default:
		SpawnTree(Base, static_cast<float>(Tall));
		break;
	}
}

void AEverthawGameMode::SpawnActors()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	for (int32 Index = 0; Index < EverthawData::NpcCount(); ++Index)
	{
		const EverthawData::FNpcInfo Info = EverthawData::GetNpc(Index);
		const FVector Location = EverthawData::ZoneCenter(Info.ZoneIndex)
			+ FVector(Info.OffsetX, Info.OffsetY, 0.0);
		if (AEverthawNPC* Npc = World->SpawnActor<AEverthawNPC>(Location, FRotator(0.0, 180.0, 0.0)))
		{
			Npc->InitializeNpc(Index);
			Npcs.Add(Npc);
		}
	}

	for (int32 ZoneIndex = 0; ZoneIndex < EverthawData::ZoneCount(); ++ZoneIndex)
	{
		// The zone's enemy definitions, in table order.
		TArray<int32> Types;
		for (int32 Index = 0; Index < EverthawData::EnemyCount(); ++Index)
		{
			if (EverthawData::GetEnemy(Index).ZoneIndex == ZoneIndex)
			{
				Types.Add(Index);
			}
		}
		for (int32 Slot = 0; Slot < 6 && Types.Num() > 0; ++Slot)
		{
			const FVector Home = EverthawData::EnemyHome(ZoneIndex, Slot);
			if (AEverthawEnemy* Enemy = World->SpawnActor<AEverthawEnemy>(Home, FRotator(0.0, 180.0, 0.0)))
			{
				Enemy->InitializeEnemy(Types[Slot % Types.Num()], Home);
				Enemies.Add(Enemy);
			}
		}
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			// Zone material caches, plus a tonic where a fight just happened.
			const FString ItemId = (Slot == 2 || Types.Num() == 0)
				? FString(TEXT("thaw_tonic"))
				: FString(EverthawData::GetEnemy(Types[0]).LootItemId);
			if (AEverthawPickup* Pickup = World->SpawnActor<AEverthawPickup>(
				EverthawData::PickupLocation(ZoneIndex, Slot), FRotator::ZeroRotator))
			{
				Pickup->InitializePickup(ZoneIndex, Slot, ItemId);
				Pickups.Add(Pickup);
			}
		}
		for (int32 Slot = 0; Slot < 4; ++Slot)
		{
			if (AEverthawQuestActor* QuestActor = World->SpawnActor<AEverthawQuestActor>(
				EverthawData::ObjectiveLocation(ZoneIndex, Slot), FRotator::ZeroRotator))
			{
				QuestActor->InitializeQuestActor(ZoneIndex, Slot);
				QuestActors.Add(QuestActor);
			}
		}
	}

	Companion = World->SpawnActor<AEverthawCompanion>(
		EverthawData::SpawnLocation() + FVector(-220.0, 180.0, 160.0), FRotator::ZeroRotator);
}
