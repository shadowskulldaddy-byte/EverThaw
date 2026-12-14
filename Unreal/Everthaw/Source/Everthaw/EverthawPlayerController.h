#pragma once

#include "CoreMinimal.h"
#include "EverthawServerLink.h"
#include "GameFramework/PlayerController.h"
#include "EverthawPlayerController.generated.h"

// Screen flow for the whole slice. One state machine, owned here, drawn by
// AEverthawHUD. No UMG widgets and no level travel: the world is built once
// at startup and the opaque menu screens simply cover it, which removes
// every map-loading and widget-asset failure mode from the first build.
enum class EEverthawScreen : uint8
{
	Boot,
	Title,
	HowToPlay,
	CreateCharacter,
	Loading,
	Playing,
	Dialogue,
	Paused
};

// "Lantern Law", the opening quest. Stored in the save slot as an int.
enum class EEverthawQuestStage : uint8
{
	TalkToPippa = 0,
	LightLanterns = 1,
	ReturnToPippa = 2,
	Complete = 3
};

UCLASS()
class AEverthawPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AEverthawPlayerController();

	virtual void BeginPlay() override;
	virtual void PlayerTick(float DeltaTime) override;

	// ---- State read by the HUD (and the objective marker) ----
	EEverthawScreen GetScreen() const { return Screen; }
	float GetScreenTime() const { return ScreenTime; }
	int32 GetMenuIndex() const { return MenuIndex; }
	bool HasSave() const { return bHasSave; }

	int32 GetNameIndex() const { return NameIndex; }
	int32 GetClassIndex() const { return ClassIndex; }
	int32 GetOriginIndex() const { return OriginIndex; }
	int32 GetCloakIndex() const { return CloakIndex; }

	EEverthawQuestStage GetQuestStage() const { return QuestStage; }
	bool IsLanternLit(int32 Index) const;
	int32 GetLitLanternCount() const;
	int32 GetExperience() const { return Experience; }
	int32 GetThawmarks() const { return Thawmarks; }
	int32 GetHealth() const { return 100; }
	int32 GetMaxHealth() const { return 100; }
	int32 GetLevel() const { return 1; }

	const FString& GetDialogueSpeaker() const { return DialogueSpeaker; }
	const TArray<FString>& GetDialogueLines() const { return DialogueLines; }
	const FString& GetToast() const { return Toast; }
	bool IsToastVisible() const { return ToastTime > 0.0f && !Toast.IsEmpty(); }
	FString DescribeSession() const { return ServerLink.DescribeSession(); }

	// Menu labels for the current screen, so the HUD never re-derives them.
	TArray<FString> GetTitleMenuItems() const;
	TArray<FString> GetPauseMenuItems() const;

	// What E would do right now, or an empty string. Also used for prompts.
	FString GetInteractionPrompt() const;

	// Where the floating objective marker should hover, if anywhere.
	bool GetObjectiveLocation(FVector& OutLocation) const;

	FString GetQuestTrackerText() const;

private:
	void SetScreen(EEverthawScreen NewScreen);
	void TickBoot();
	void TickTitle();
	void TickHowToPlay();
	void TickCreateCharacter();
	void TickLoading();
	void TickPlaying(float DeltaTime);
	void TickDialogue();
	void TickPaused();

	// Shared menu keys: Up/Down (or W/S) move, returns true on Enter/Space.
	bool UpdateMenuSelection(int32 ItemCount);
	bool PressedBack() const;

	void StartNewCharacter();
	void ContinueSavedCharacter();
	void EnterWorld();
	void Interact();
	void OpenPippaDialogue();
	void CloseDialogue();
	void ShowToast(const FString& Text);
	void SaveCharacter(bool bAnnounce);
	void RefreshSavePresence();
	void ApplyCloakColor();
	void RefreshQuestVisuals();

	int32 NearestLantern(float MaxDistance) const;
	float DistanceTo2D(const FVector& Location) const;

	EEverthawScreen Screen = EEverthawScreen::Boot;
	float ScreenTime = 0.0f;
	int32 MenuIndex = 0;
	bool bHasSave = false;

	int32 NameIndex = 0;
	int32 ClassIndex = 0;
	int32 OriginIndex = 0;
	int32 CloakIndex = 0;

	EEverthawQuestStage QuestStage = EEverthawQuestStage::TalkToPippa;
	int32 LanternsLitMask = 0;
	int32 Experience = 0;
	int32 Thawmarks = 0;
	bool bRewardPaid = false;

	// Where EnterWorld should put the player (spawn, or the saved spot).
	FVector PendingLocation = FVector::ZeroVector;
	float PendingYaw = 0.0f;
	bool bPendingLocationSet = false;

	FString DialogueSpeaker;
	TArray<FString> DialogueLines;
	// Quest change waiting for the dialogue panel to close: -1 = none,
	// otherwise an EEverthawQuestStage value.
	int32 PendingQuestStage = -1;

	FString Toast;
	float ToastTime = 0.0f;

	FEverthawServerLink ServerLink;
};
