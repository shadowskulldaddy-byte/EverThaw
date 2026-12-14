#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Math/Color.h"
#include "EverthawCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UStaticMeshComponent;

// The Thawwarden. A stock ACharacter (capsule + CharacterMovement) with a
// third-person spring-arm camera and a simple cloaked figure assembled from
// engine basic shapes in BeginPlay. All input is fed in by
// AEverthawPlayerController, so this class binds nothing itself.
UCLASS(Blueprintable)
class AEverthawCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AEverthawCharacter();

	virtual void BeginPlay() override;

	// Retints the cloak; called when a character is created or loaded.
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void SetCloakColor(const FLinearColor& Color);

private:
	UPROPERTY()
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY()
	TObjectPtr<UCameraComponent> FollowCamera;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CloakMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ScarfMesh;

	FLinearColor PendingCloakColor = FLinearColor(0.02f, 0.35f, 0.38f);
	bool bVisualsBuilt = false;
};
