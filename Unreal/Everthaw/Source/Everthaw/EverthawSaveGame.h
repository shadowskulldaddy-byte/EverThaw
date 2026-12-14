#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "EverthawSaveGame.generated.h"

// One offline character, stored with UGameplayStatics::SaveGameToSlot.
// Plain reflected fields only: no custom serialization, so an older or
// newer build reading this slot degrades to default values instead of
// failing.
UCLASS()
class UEverthawSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 SaveVersion = 1;

	UPROPERTY()
	int32 NameIndex = 0;

	UPROPERTY()
	int32 ClassIndex = 0;

	UPROPERTY()
	int32 OriginIndex = 0;

	UPROPERTY()
	int32 CloakIndex = 0;

	// EEverthawQuestStage, stored as an int so this header stays independent
	// of the player controller. See EverthawPlayerController.h.
	UPROPERTY()
	int32 QuestStage = 0;

	// Bit i is set once tide lantern i has been lit.
	UPROPERTY()
	int32 LanternsLitMask = 0;

	UPROPERTY()
	int32 Experience = 0;

	UPROPERTY()
	int32 Thawmarks = 0;

	UPROPERTY()
	FVector PlayerLocation = FVector::ZeroVector;

	UPROPERTY()
	float PlayerYaw = 0.0f;
};
