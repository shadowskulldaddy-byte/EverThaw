#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EverthawGameDataAsset.generated.h"

// Blueprint-facing mirror of the EverthawData tables, for the editor
// Blueprint generator and for designers who would rather read an asset than
// a .cpp. The constructor fills every array from the same C++ tables the
// runtime plays from, so a freshly created asset is already correct.
//
// Honest scope: the runtime does NOT read this asset back. Gameplay stays
// on EverthawData.cpp / Content/Data/EverthawData.json so the game can never
// fail to start because an asset is missing, uncooked, or half-edited.
// Editing this asset changes documentation, not gameplay - yet.
USTRUCT(BlueprintType)
struct FEverthawZoneSummary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 MinLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 MaxLevel = 60;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Landmark;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Blurb;
};

USTRUCT(BlueprintType)
struct FEverthawContractSummary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 Act = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString ZoneId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString GiverNpcId;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 RecommendedLevel = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Objective;
};

USTRUCT(BlueprintType)
struct FEverthawClassSummary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	FString Role;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 BaseHealth = 100;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	int32 BasePower = 10;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Everthaw")
	TArray<FString> AbilityNames;
};

UCLASS(Blueprintable)
class UEverthawGameDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UEverthawGameDataAsset();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Everthaw")
	int32 DataVersion = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TArray<FEverthawZoneSummary> Zones;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TArray<FEverthawContractSummary> Contracts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TArray<FEverthawClassSummary> Classes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TArray<FString> FactionNames;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Everthaw")
	TArray<FString> EndingNames;

	UFUNCTION(BlueprintPure, Category = "Everthaw")
	int32 GetZoneCount() const { return Zones.Num(); }

	UFUNCTION(BlueprintPure, Category = "Everthaw")
	int32 GetContractCount() const { return Contracts.Num(); }
};
