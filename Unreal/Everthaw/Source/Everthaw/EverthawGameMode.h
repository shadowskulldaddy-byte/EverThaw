#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Math/Color.h"
#include "EverthawGameMode.generated.h"

class AStaticMeshActor;
class APlayerController;
class AEverthawNPC;
class AEverthawEnemy;
class AEverthawCompanion;
class AEverthawPickup;
class AEverthawQuestActor;

// Sets the pawn / controller / HUD classes and builds all ten zones at
// runtime from stock engine basic shapes: the authored Meltwater Shallows
// opening on the origin, plus nine data-driven themed islands 240 m apart
// (EverthawData::GetZone), with their NPCs, enemies, loot caches, contract
// objective actors, and the companion registered here for the controller.
//
// The project ships no .umap at all: the default map is the stock empty
// /Engine/Maps/Entry, and everything the player sees is spawned here in
// BeginPlay. That is a deliberate first-build choice, not the long-term
// plan - real zones should become authored levels once this slice compiles
// and plays, and this builder then shrinks to a fallback.
UCLASS(Blueprintable)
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
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void RefreshQuestVisuals();

	const TArray<TObjectPtr<AEverthawNPC>>& GetNpcs() const { return Npcs; }
	const TArray<TObjectPtr<AEverthawEnemy>>& GetEnemies() const { return Enemies; }
	const TArray<TObjectPtr<AEverthawPickup>>& GetPickups() const { return Pickups; }
	const TArray<TObjectPtr<AEverthawQuestActor>>& GetQuestActors() const { return QuestActors; }
	AEverthawCompanion* GetCompanion() const { return Companion; }

private:
	void BuildWorld();
	void BuildLighting();
	void BuildShallows();
	void BuildVillage();
	void BuildLanternsAndPippa();
	void BuildZone(int32 ZoneIndex);      // every zone except the Shallows
	void SpawnZoneProp(int32 ZoneIndex, const FVector& Base, int32 Variant);
	void SpawnActors();                   // NPCs/enemies/pickups/objectives/Tally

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

	UPROPERTY()
	TArray<TObjectPtr<AEverthawNPC>> Npcs;

	UPROPERTY()
	TArray<TObjectPtr<AEverthawEnemy>> Enemies;

	UPROPERTY()
	TArray<TObjectPtr<AEverthawPickup>> Pickups;

	UPROPERTY()
	TArray<TObjectPtr<AEverthawQuestActor>> QuestActors;

	UPROPERTY()
	TObjectPtr<AEverthawCompanion> Companion;

	float MarkerTime = 0.0f;
};
