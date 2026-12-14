#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "EverthawSaveGame.generated.h"

// One offline character, stored with UGameplayStatics::SaveGameToSlot.
// Plain reflected fields only: no custom serialization, so an older or
// newer build reading this slot degrades to default values instead of
// failing.
UCLASS(Blueprintable)
class UEverthawSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 SaveVersion = 2;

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

	// ---- v0.2 (SaveVersion 2). A v0.1 slot loads with these at their
	// defaults and AEverthawPlayerController migrates it: a finished
	// Lantern Law resumes at contract 2, an unfinished one in place.
	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 ContractIndex = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 ContractStage = 0; // EEverthawContractStage

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 ObjectiveCount = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 ObjectiveMask = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	bool bCampaignComplete = false;

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 EndingIndex = -1; // pay / renegotiate / tear up, -1 = unchosen

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 CurrentZoneIndex = 1;

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 Health = 0; // 0 = wake at full health

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	int32 Shield = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Everthaw")
	TMap<FString, int32> Inventory; // item id -> count
};
