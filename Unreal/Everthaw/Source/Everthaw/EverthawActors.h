#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Math/Color.h"
#include "EverthawActors.generated.h"

class USceneComponent;
class UStaticMeshComponent;

// Runtime actors for everything that is not the player: NPCs, enemies, the
// companion, loot pickups, and contract objective actors.
//
// Deliberately plain AActors, not ACharacters: no navigation mesh, no
// behaviour tree, no skeletal mesh, no animation blueprint. Bodies are
// stock engine basic shapes (see EverthawVisuals), movement is a capped
// step toward a target in Tick, and collision is off so placeholder
// geometry can never trap or launch the player. That keeps the whole game
// buildable with zero binary content, and every class here is Blueprintable
// so the editor Blueprint generator (and a human with real meshes) can
// subclass them without touching gameplay code.
//
// AEverthawGameMode spawns and registers these from EverthawData tables;
// AEverthawPlayerController owns campaign/combat state and is asked before
// anything ticks, so menus and overlays freeze the world safely.
UCLASS(Abstract, Blueprintable)
class AEverthawActorBase : public AActor
{
	GENERATED_BODY()

public:
	AEverthawActorBase();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString DataId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 ZoneIndex = 1;

protected:
	// Cone/sphere/cube figure tinted in one call. Safe before or after
	// BeginPlay; the GameMode calls Initialize* right after spawning.
	void BuildFigure(const FLinearColor& BodyColor, const FLinearColor& AccentColor, float Scale);
	void BuildProp(const TCHAR* ShapeName, const FLinearColor& Color, const FVector& Scale, double HeightCm);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TObjectPtr<UStaticMeshComponent> AccentMesh;
};

UCLASS(Blueprintable)
class AEverthawNPC : public AEverthawActorBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void InitializeNpc(int32 InNpcIndex);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 NpcIndex = 0;
};

UCLASS(Blueprintable)
class AEverthawEnemy : public AEverthawActorBase
{
	GENERATED_BODY()

public:
	AEverthawEnemy();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void InitializeEnemy(int32 InEnemyIndex, const FVector& InHomeLocation);

	// Returns true if this hit killed it. The controller is notified here so
	// loot, XP, and contract progress have exactly one owner.
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	bool ApplyEverthawDamage(int32 Amount);

	UFUNCTION(BlueprintPure, Category = "Everthaw")
	bool IsAlive() const { return bAlive; }

	UFUNCTION(BlueprintPure, Category = "Everthaw")
	bool IsEngaged() const { return bAlive && bEngaged; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 EnemyIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Everthaw")
	int32 Health = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Everthaw")
	int32 MaxHealth = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FVector HomeLocation = FVector::ZeroVector;

private:
	bool bAlive = true;
	bool bEngaged = false;
	float AttackTimer = 0.0f;
	float RespawnTimer = 0.0f;
};

// Tally, the ledger-moth: follows the Thawwarden and zaps foes that are
// already engaged, so the companion helps without pulling the whole zone.
UCLASS(Blueprintable)
class AEverthawCompanion : public AEverthawActorBase
{
	GENERATED_BODY()

public:
	AEverthawCompanion();

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void SnapToPlayer();

private:
	float AttackTimer = 0.0f;
	float BobTime = 0.0f;
};

// A loot cache in the world. Collected with E, back after a minute.
UCLASS(Blueprintable)
class AEverthawPickup : public AEverthawActorBase
{
	GENERATED_BODY()

public:
	AEverthawPickup();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void InitializePickup(int32 InZoneIndex, int32 InSlotIndex, const FString& InItemId);

	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void MarkCollected();

	UFUNCTION(BlueprintPure, Category = "Everthaw")
	bool IsAvailable() const { return bAvailable; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 SlotIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString ItemId;

private:
	bool bAvailable = true;
	float RespawnTimer = 0.0f;
};

// One of four contract objective slots per zone: sap vials, ceasefire
// banners, drowned pages, valves, seals. Visible only while the active
// contract needs it; the GameMode refreshes visibility from controller state.
UCLASS(Blueprintable)
class AEverthawQuestActor : public AEverthawActorBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void InitializeQuestActor(int32 InZoneIndex, int32 InSlotIndex);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 SlotIndex = 0;
};
