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
	Paused,
	WaitingRoom, // resurrection has a waiting room
	FinalChoice, // pay, renegotiate, or tear up the contract
	Ending
};

// In-world panels over the Playing screen. The world freezes while one is
// open (actors ask IsWorldActive), so reading the journal is never fatal.
enum class EEverthawOverlay : uint8
{
	None,
	Journal,
	Inventory,
	WorldMap,
	Character,
	Chat
};

// One contract's progress. Contract 1 (Lantern Law) keeps its original
// EEverthawQuestStage flow; contracts 2-13 use this.
enum class EEverthawContractStage : uint8
{
	TalkToGiver = 0,
	Objective = 1,
	ReturnToGiver = 2
};

class AEverthawEnemy;
class AEverthawNPC;
class AEverthawGameMode;

// "Lantern Law", the opening quest. Stored in the save slot as an int.
enum class EEverthawQuestStage : uint8
{
	TalkToPippa = 0,
	LightLanterns = 1,
	ReturnToPippa = 2,
	Complete = 3
};

UCLASS(Blueprintable)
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
	int32 GetHealth() const;
	int32 GetMaxHealth() const;
	int32 GetLevel() const;
	int32 GetPower() const;
	int32 GetArmor() const;
	int32 GetShield() const { return Shield; }
	float GetResource() const { return Resource; }
	float GetAbilityCooldown(int32 Index) const;
	EEverthawOverlay GetOverlay() const { return Overlay; }
	bool IsWorldActive() const
	{
		return Screen == EEverthawScreen::Playing && Overlay == EEverthawOverlay::None;
	}

	UFUNCTION(BlueprintPure, Category = "Everthaw")
	int32 GetCurrentZoneIndex() const { return CurrentZoneIndex; }
	int32 GetContractIndex() const { return ContractIndex; }
	EEverthawContractStage GetContractStage() const { return ContractStage; }
	int32 GetObjectiveCount() const { return ObjectiveCount; }
	bool IsCampaignComplete() const { return bCampaignComplete; }
	int32 GetEndingIndex() const { return EndingIndex; }
	int32 GetMapSelection() const { return MapSelection; }
	bool IsZoneUnlocked(int32 ZoneIndex) const;
	bool IsObjectiveSlotActive(int32 ZoneIndex, int32 Slot) const;
	const TMap<FString, int32>& GetInventory() const { return Inventory; }
	int32 GetItemCount(const FString& ItemId) const;
	const TArray<FString>& GetChatLines() const { return ChatLines; }
	FString GetContractTitle() const;
	FString GetDeathText() const { return DeathText; }

	// Combat / world entry points, also used by the runtime actors.
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void ApplyPlayerDamage(int32 Amount, const FString& SourceName);
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void UseAbility(int32 AbilityIndex);
	UFUNCTION(BlueprintCallable, Category = "Everthaw")
	void TravelToZone(int32 ZoneIndex);
	void OnEnemyDefeated(AEverthawEnemy* Enemy);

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
	void TickOverlay();
	void TickWaitingRoom();
	void TickFinalChoice();
	void TickEnding();
	void TickRegeneration(float DeltaTime);

	void AddChat(const FString& Line);
	void GainExperience(int32 Amount);
	void AddItem(const FString& ItemId, int32 Count, bool bAnnounce);
	void UseTonic();
	int32 BestGearBonus(bool bPower) const;
	void OpenNpcDialogue(AEverthawNPC* Npc);
	void CompleteCurrentContract();
	void AdvanceObjective(int32 Amount);
	AEverthawNPC* NearestNpc(float MaxDistance) const;
	AEverthawGameMode* GameMode() const;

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
	// Same idea for contracts 2-13: 0 none, 1 accept, 2 complete,
	// 3 complete-then-final-choice.
	int32 PendingContractAction = 0;

	int32 ContractIndex = 0;
	EEverthawContractStage ContractStage = EEverthawContractStage::TalkToGiver;
	int32 ObjectiveCount = 0;
	int32 ObjectiveMask = 0;
	bool bCampaignComplete = false;
	int32 EndingIndex = -1;
	int32 CurrentZoneIndex = 1; // the Shallows
	int32 MapSelection = 1;
	EEverthawOverlay Overlay = EEverthawOverlay::None;

	float Health = 0.0f;        // 0 until a character exists; see GetHealth
	float Resource = 100.0f;
	int32 Shield = 0;
	float Cooldowns[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float SecondsSinceDamage = 99.0f;
	FString DeathText;
	TMap<FString, int32> Inventory;
	TArray<FString> ChatLines;

	FString Toast;
	float ToastTime = 0.0f;

	FEverthawServerLink ServerLink;
};
