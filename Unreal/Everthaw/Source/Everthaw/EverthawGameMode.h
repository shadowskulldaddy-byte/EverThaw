#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Math/Color.h"
#include "EverthawGameMode.generated.h"

class AStaticMeshActor;
class APlayerController;

// Sets the pawn / controller / HUD classes and builds the Meltwater
// Shallows opening at runtime from stock engine basic shapes.
//
// The project ships no .umap at all: the default map is the stock empty
// /Engine/Maps/Entry, and everything the player sees is spawned here in
// BeginPlay. That is a deliberate first-build choice, not the long-term
// plan - real zones should become authored levels once this slice compiles
// and plays, and this builder then shrinks to a fallback.
UCLASS()
class AEverthawGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AEverthawGameMode();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// The stock empty map has no PlayerStart, so spawn at the authored
	// Meltwater Shallows start instead of the origin.
	virtual void RestartPlayer(AController* NewPlayer) override;

	// Recolours lantern flames from quest state. Called by the player
	// controller after loading, creating, or lighting a lantern.
	void RefreshQuestVisuals();

private:
	void BuildWorld();
	void BuildLighting();
	void BuildShallows();
	void BuildVillage();
	void BuildLanternsAndPippa();

	// Spawns one tinted basic shape. Scale is in shape units (1 = 100 cm).
	// Returns nullptr if engine content is unavailable.
	AStaticMeshActor* SpawnShape(
		const TCHAR* ShapeName,
		const FVector& Location,
		const FVector& Scale,
		const FLinearColor& Color,
		bool bCollide = true,
		const FRotator& Rotation = FRotator::ZeroRotator);

	void SpawnHouse(const FVector& Base, const FLinearColor& Wall, const FLinearColor& Roof);
	void SpawnTree(const FVector& Base, float Height);
	void SpawnLanternPost(const FVector& Base);

	bool bWorldBuilt = false;

	UPROPERTY()
	TArray<TObjectPtr<AStaticMeshActor>> LanternFlames;

	UPROPERTY()
	TObjectPtr<AStaticMeshActor> ObjectiveMarker;

	float MarkerTime = 0.0f;
};
