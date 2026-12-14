#include "EverthawPlayerController.h"

#include "Engine/EngineTypes.h"
#include "Engine/World.h"
#include "EverthawActors.h"
#include "EverthawCharacter.h"
#include "EverthawData.h"
#include "EverthawGameMode.h"
#include "EverthawSaveGame.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"

namespace
{
	const TCHAR* SaveSlotName = TEXT("EverthawCharacter");
	constexpr int32 SaveUserIndex = 0;
	constexpr float InteractDistance = 420.0f;
	constexpr float BootSeconds = 2.2f;
	constexpr float LoadingSeconds = 1.6f;
}

AEverthawPlayerController::AEverthawPlayerController()
{
	bShowMouseCursor = true;
}

void AEverthawPlayerController::BeginPlay()
{
	Super::BeginPlay();
	RefreshSavePresence();
	SetScreen(EEverthawScreen::Boot);
}

void AEverthawPlayerController::SetScreen(EEverthawScreen NewScreen)
{
	Screen = NewScreen;
	ScreenTime = 0.0f;
	MenuIndex = 0;
	Overlay = EEverthawOverlay::None;
	// Keyboard-driven menus, but a visible cursor in menus keeps Play In
	// Editor friendly; in world the mouse belongs to the camera.
	bShowMouseCursor = (Screen != EEverthawScreen::Playing);
}

void AEverthawPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	ScreenTime += DeltaTime;
	if (ToastTime > 0.0f)
	{
		ToastTime -= DeltaTime;
	}

	switch (Screen)
	{
	case EEverthawScreen::Boot:            TickBoot(); break;
	case EEverthawScreen::Title:           TickTitle(); break;
	case EEverthawScreen::HowToPlay:       TickHowToPlay(); break;
	case EEverthawScreen::CreateCharacter: TickCreateCharacter(); break;
	case EEverthawScreen::Loading:         TickLoading(); break;
	case EEverthawScreen::Playing:         TickPlaying(DeltaTime); break;
	case EEverthawScreen::Dialogue:        TickDialogue(); break;
	case EEverthawScreen::Paused:          TickPaused(); break;
	case EEverthawScreen::WaitingRoom:     TickWaitingRoom(); break;
	case EEverthawScreen::FinalChoice:     TickFinalChoice(); break;
	case EEverthawScreen::Ending:          TickEnding(); break;
	}
}

// ---------------------------------------------------------------- menus

bool AEverthawPlayerController::UpdateMenuSelection(int32 ItemCount)
{
	if (ItemCount <= 0)
	{
		return false;
	}
	if (WasInputKeyJustPressed(EKeys::Up) || WasInputKeyJustPressed(EKeys::W))
	{
		MenuIndex = EverthawData::WrapIndex(MenuIndex - 1, ItemCount);
	}
	if (WasInputKeyJustPressed(EKeys::Down) || WasInputKeyJustPressed(EKeys::S))
	{
		MenuIndex = EverthawData::WrapIndex(MenuIndex + 1, ItemCount);
	}
	return WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar);
}

bool AEverthawPlayerController::PressedBack() const
{
	return WasInputKeyJustPressed(EKeys::Escape) || WasInputKeyJustPressed(EKeys::B);
}

void AEverthawPlayerController::TickBoot()
{
	const bool bSkip = ScreenTime > 0.4f &&
		(WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar));
	if (ScreenTime >= BootSeconds || bSkip)
	{
		RefreshSavePresence();
		SetScreen(EEverthawScreen::Title);
	}
}

TArray<FString> AEverthawPlayerController::GetTitleMenuItems() const
{
	TArray<FString> Items;
	if (bHasSave)
	{
		Items.Add(TEXT("Continue"));
	}
	Items.Add(TEXT("New Thawwarden"));
	Items.Add(TEXT("How to Play"));
	Items.Add(TEXT("Quit"));
	return Items;
}

TArray<FString> AEverthawPlayerController::GetPauseMenuItems() const
{
	TArray<FString> Items;
	Items.Add(TEXT("Resume"));
	Items.Add(TEXT("Save Character"));
	Items.Add(TEXT("Save and Return to Title"));
	Items.Add(TEXT("Quit Game"));
	return Items;
}

void AEverthawPlayerController::TickTitle()
{
	const TArray<FString> Items = GetTitleMenuItems();
	if (!UpdateMenuSelection(Items.Num()))
	{
		return;
	}

	const FString& Choice = Items[EverthawData::WrapIndex(MenuIndex, Items.Num())];
	if (Choice == TEXT("Continue"))
	{
		ContinueSavedCharacter();
	}
	else if (Choice == TEXT("New Thawwarden"))
	{
		SetScreen(EEverthawScreen::CreateCharacter);
	}
	else if (Choice == TEXT("How to Play"))
	{
		SetScreen(EEverthawScreen::HowToPlay);
	}
	else
	{
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

void AEverthawPlayerController::TickHowToPlay()
{
	if (PressedBack() || WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		SetScreen(EEverthawScreen::Title);
	}
}

void AEverthawPlayerController::TickCreateCharacter()
{
	// 1-9 jump straight to a class; Up/Down walk the list.
	const FKey NumberKeys[] =
	{
		EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five,
		EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine
	};
	for (int32 Index = 0; Index < EverthawData::ClassCount(); ++Index)
	{
		if (WasInputKeyJustPressed(NumberKeys[Index]))
		{
			ClassIndex = Index;
		}
	}

	if (WasInputKeyJustPressed(EKeys::Up) || WasInputKeyJustPressed(EKeys::W))
	{
		ClassIndex = EverthawData::WrapIndex(ClassIndex - 1, EverthawData::ClassCount());
	}
	if (WasInputKeyJustPressed(EKeys::Down) || WasInputKeyJustPressed(EKeys::S))
	{
		ClassIndex = EverthawData::WrapIndex(ClassIndex + 1, EverthawData::ClassCount());
	}
	if (WasInputKeyJustPressed(EKeys::Left) || WasInputKeyJustPressed(EKeys::A))
	{
		CloakIndex = EverthawData::WrapIndex(CloakIndex - 1, EverthawData::CloakCount());
		ApplyCloakColor();
	}
	if (WasInputKeyJustPressed(EKeys::Right) || WasInputKeyJustPressed(EKeys::D))
	{
		CloakIndex = EverthawData::WrapIndex(CloakIndex + 1, EverthawData::CloakCount());
		ApplyCloakColor();
	}
	if (WasInputKeyJustPressed(EKeys::N))
	{
		NameIndex = EverthawData::WrapIndex(NameIndex + 1, EverthawData::NameCount());
	}
	if (WasInputKeyJustPressed(EKeys::O))
	{
		OriginIndex = EverthawData::WrapIndex(OriginIndex + 1, EverthawData::OriginCount());
	}

	if (PressedBack())
	{
		SetScreen(EEverthawScreen::Title);
		return;
	}
	if (WasInputKeyJustPressed(EKeys::Enter))
	{
		StartNewCharacter();
	}
}

void AEverthawPlayerController::TickLoading()
{
	if (ScreenTime >= LoadingSeconds)
	{
		EnterWorld();
	}
}

void AEverthawPlayerController::TickPaused()
{
	if (WasInputKeyJustPressed(EKeys::P))
	{
		SetScreen(EEverthawScreen::Playing);
		return;
	}

	const TArray<FString> Items = GetPauseMenuItems();
	if (!UpdateMenuSelection(Items.Num()))
	{
		return;
	}

	const FString& Choice = Items[EverthawData::WrapIndex(MenuIndex, Items.Num())];
	if (Choice == TEXT("Resume"))
	{
		SetScreen(EEverthawScreen::Playing);
	}
	else if (Choice == TEXT("Save Character"))
	{
		SaveCharacter(true);
		SetScreen(EEverthawScreen::Playing);
	}
	else if (Choice == TEXT("Save and Return to Title"))
	{
		SaveCharacter(false);
		RefreshSavePresence();
		SetScreen(EEverthawScreen::Title);
	}
	else
	{
		SaveCharacter(false);
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

// ---------------------------------------------------------------- world

void AEverthawPlayerController::TickPlaying(float DeltaTime)
{
	AEverthawCharacter* ControlledCharacter = GetPawn<AEverthawCharacter>();
	if (!ControlledCharacter)
	{
		return;
	}
	if (Overlay != EEverthawOverlay::None)
	{
		TickOverlay();
		return;
	}
	TickRegeneration(DeltaTime);

	if (WasInputKeyJustPressed(EKeys::M)) { MapSelection = CurrentZoneIndex; Overlay = EEverthawOverlay::WorldMap; return; }
	if (WasInputKeyJustPressed(EKeys::J)) { Overlay = EEverthawOverlay::Journal; return; }
	if (WasInputKeyJustPressed(EKeys::I)) { Overlay = EEverthawOverlay::Inventory; return; }
	if (WasInputKeyJustPressed(EKeys::C)) { Overlay = EEverthawOverlay::Character; return; }
	if (WasInputKeyJustPressed(EKeys::Enter)) { Overlay = EEverthawOverlay::Chat; return; }
	if (WasInputKeyJustPressed(EKeys::H)) { UseTonic(); }
	if (WasInputKeyJustPressed(EKeys::One) || WasInputKeyJustPressed(EKeys::LeftMouseButton)) { UseAbility(0); }
	if (WasInputKeyJustPressed(EKeys::Two)) { UseAbility(1); }
	if (WasInputKeyJustPressed(EKeys::Three)) { UseAbility(2); }
	if (WasInputKeyJustPressed(EKeys::Four)) { UseAbility(3); }

	if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape))
	{
		SetScreen(EEverthawScreen::Paused);
		return;
	}

	// Zones are finite islands. Anyone who gets off the edge of the world
	// is politely returned to the landing instead of falling forever.
	if (ControlledCharacter->GetActorLocation().Z < -600.0)
	{
		ControlledCharacter->SetActorLocation(
			EverthawData::ZoneSpawn(CurrentZoneIndex), false, nullptr, ETeleportType::TeleportPhysics);
		ShowToast(TEXT("The season returns you to the landing."));
	}

	// Mouse camera: the same values a legacy BindAxis("MouseX") would have
	// delivered, read directly so no input mappings or assets are needed.
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	GetInputMouseDelta(MouseX, MouseY);
	ControlledCharacter->AddControllerYawInput(MouseX);
	ControlledCharacter->AddControllerPitchInput(MouseY);

	// Arrow keys turn the camera too, for trackpads and for Play In Editor
	// sessions where the mouse is not captured yet.
	float YawDelta = 0.0f;
	float PitchDelta = 0.0f;
	if (IsInputKeyDown(EKeys::Left))  { YawDelta -= 110.0f * DeltaTime; }
	if (IsInputKeyDown(EKeys::Right)) { YawDelta += 110.0f * DeltaTime; }
	if (IsInputKeyDown(EKeys::Up))    { PitchDelta += 70.0f * DeltaTime; }
	if (IsInputKeyDown(EKeys::Down))  { PitchDelta -= 70.0f * DeltaTime; }
	if (YawDelta != 0.0f || PitchDelta != 0.0f)
	{
		FRotator Rotation = GetControlRotation();
		Rotation.Yaw += YawDelta;
		Rotation.Pitch = FMath::Clamp(Rotation.Pitch + PitchDelta, -55.0, 45.0);
		Rotation.Roll = 0.0;
		SetControlRotation(Rotation);
	}

	// WASD relative to where the camera faces (yaw only, so looking down
	// never slows the player down).
	const FRotator YawOnly(0.0, GetControlRotation().Yaw, 0.0);
	const FVector Forward = YawOnly.Vector();
	const FVector Right = FVector(-Forward.Y, Forward.X, 0.0);

	FVector Move = FVector::ZeroVector;
	if (IsInputKeyDown(EKeys::W)) { Move += Forward; }
	if (IsInputKeyDown(EKeys::S)) { Move -= Forward; }
	if (IsInputKeyDown(EKeys::D)) { Move += Right; }
	if (IsInputKeyDown(EKeys::A)) { Move -= Right; }
	if (!Move.IsNearlyZero())
	{
		ControlledCharacter->AddMovementInput(Move.GetSafeNormal(), 1.0f);
	}

	if (UCharacterMovementComponent* Movement = ControlledCharacter->GetCharacterMovement())
	{
		const bool bSprint = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		Movement->MaxWalkSpeed = bSprint ? 880.0f : 520.0f;
	}

	if (WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		ControlledCharacter->Jump();
	}
	if (WasInputKeyJustPressed(EKeys::E))
	{
		Interact();
	}
}

float AEverthawPlayerController::DistanceTo2D(const FVector& Location) const
{
	const APawn* CurrentPawn = GetPawn();
	if (!CurrentPawn)
	{
		return 1000000.0f;
	}
	return static_cast<float>(FVector::Dist2D(CurrentPawn->GetActorLocation(), Location));
}

int32 AEverthawPlayerController::NearestLantern(float MaxDistance) const
{
	int32 Best = -1;
	float BestDistance = MaxDistance;
	for (int32 Index = 0; Index < EverthawData::LanternCount(); ++Index)
	{
		const float Distance = DistanceTo2D(EverthawData::LanternLocation(Index));
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = Index;
		}
	}
	return Best;
}

FString AEverthawPlayerController::GetInteractionPrompt() const
{
	if (const AEverthawNPC* Npc = NearestNpc(InteractDistance))
	{
		return FString::Printf(TEXT("E - Talk to %s"), *Npc->DisplayName);
	}
	AEverthawGameMode* Mode = GameMode();
	if (Mode)
	{
		for (const AEverthawQuestActor* QuestActor : Mode->GetQuestActors())
		{
			if (QuestActor && IsObjectiveSlotActive(QuestActor->ZoneIndex, QuestActor->SlotIndex)
				&& DistanceTo2D(QuestActor->GetActorLocation()) <= InteractDistance)
			{
				const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
				return FString::Printf(TEXT("E - %s (%d of %d)"),
					Contract.ObjectiveText, ObjectiveCount, Contract.ObjectiveCount);
			}
		}
		for (const AEverthawPickup* Pickup : Mode->GetPickups())
		{
			if (Pickup && Pickup->IsAvailable() && Pickup->ZoneIndex == CurrentZoneIndex
				&& DistanceTo2D(Pickup->GetActorLocation()) <= InteractDistance)
			{
				return FString::Printf(TEXT("E - Take the %s cache"), *Pickup->DisplayName);
			}
		}
	}
	if (CurrentZoneIndex == 1)
	{
		const int32 Lantern = NearestLantern(InteractDistance);
		if (Lantern >= 0)
		{
			if (IsLanternLit(Lantern))
			{
				return FString::Printf(TEXT("%s - lit, witnessed, and filed"),
					EverthawData::LanternName(Lantern));
			}
			return FString::Printf(TEXT("E - Light the %s"),
				EverthawData::LanternName(Lantern));
		}
	}
	return FString();
}

void AEverthawPlayerController::Interact()
{
	if (AEverthawNPC* Npc = NearestNpc(InteractDistance))
	{
		OpenNpcDialogue(Npc);
		return;
	}
	AEverthawGameMode* Mode = GameMode();
	if (Mode)
	{
		for (AEverthawQuestActor* QuestActor : Mode->GetQuestActors())
		{
			if (QuestActor && IsObjectiveSlotActive(QuestActor->ZoneIndex, QuestActor->SlotIndex)
				&& DistanceTo2D(QuestActor->GetActorLocation()) <= InteractDistance)
			{
				ObjectiveMask |= (1 << QuestActor->SlotIndex);
				AdvanceObjective(1);
				return;
			}
		}
		for (AEverthawPickup* Pickup : Mode->GetPickups())
		{
			if (Pickup && Pickup->IsAvailable() && Pickup->ZoneIndex == CurrentZoneIndex
				&& DistanceTo2D(Pickup->GetActorLocation()) <= InteractDistance)
			{
				Pickup->MarkCollected();
				const int32 Marks = 8 + EverthawData::GetZone(CurrentZoneIndex).MinLevel;
				Thawmarks += Marks;
				AddItem(Pickup->ItemId, 1, false);
				ShowToast(FString::Printf(TEXT("Cache: %s, +%d Thawmarks"), *Pickup->DisplayName, Marks));
				SaveCharacter(false);
				return;
			}
		}
	}

	const int32 Lantern = (CurrentZoneIndex == 1) ? NearestLantern(InteractDistance) : -1;
	if (Lantern < 0 || IsLanternLit(Lantern))
	{
		return;
	}
	if (QuestStage == EEverthawQuestStage::TalkToPippa)
	{
		ShowToast(TEXT("Sealed by the Meltwater Compact. Pippa holds the stamp."));
		return;
	}
	if (QuestStage != EEverthawQuestStage::LightLanterns)
	{
		return;
	}

	LanternsLitMask |= (1 << Lantern);
	RefreshQuestVisuals();

	if (GetLitLanternCount() >= EverthawData::LanternCount())
	{
		QuestStage = EEverthawQuestStage::ReturnToPippa;
		ShowToast(TEXT("All three tide lanterns are lit. Return to Pippa."));
	}
	else
	{
		ShowToast(FString::Printf(TEXT("%s lit (%d of %d). The tide takes note."),
			EverthawData::LanternName(Lantern),
			GetLitLanternCount(), EverthawData::LanternCount()));
	}
	SaveCharacter(false);
}

void AEverthawPlayerController::OpenPippaDialogue()
{
	DialogueSpeaker = TEXT("Pippa of the Meltwater Compact");
	DialogueLines.Reset();
	PendingQuestStage = -1;

	switch (QuestStage)
	{
	case EEverthawQuestStage::TalkToPippa:
		DialogueLines.Add(TEXT("Oh good, a Thawwarden. Mind the dock, the tide is on an"));
		DialogueLines.Add(TEXT("unpublished schedule and it loves an audience."));
		DialogueLines.Add(TEXT("Three hundred years ago Solmere bought eternal spring from"));
		DialogueLines.Add(TEXT("Winter itself. The loan just came due, and the auditors"));
		DialogueLines.Add(TEXT("start with places that look unlit. Light our three tide"));
		DialogueLines.Add(TEXT("lanterns - low-tide, rooftop, festival - and I will stamp"));
		DialogueLines.Add(TEXT("the Shallows 'occupied, festive, do not collect'."));
		PendingQuestStage = static_cast<int32>(EEverthawQuestStage::LightLanterns);
		break;

	case EEverthawQuestStage::LightLanterns:
		DialogueLines.Add(FString::Printf(
			TEXT("%d of %d lanterns lit. Follow the gold marker, press E at"),
			GetLitLanternCount(), EverthawData::LanternCount()));
		DialogueLines.Add(TEXT("each post, and try not to accept any snow from strangers."));
		break;

	case EEverthawQuestStage::ReturnToPippa:
		DialogueLines.Add(TEXT("Lit, witnessed, and filed. Look at that - the whole coast"));
		DialogueLines.Add(TEXT("glowing like we pay our bills on time."));
		DialogueLines.Add(TEXT("Lantern Law says the lighter gets paid in Thawmarks, so"));
		DialogueLines.Add(TEXT("spend them before they melt. Solmere is next, Thawwarden."));
		DialogueLines.Add(TEXT("Sister Cailin Voss is already asking for you by name."));
		PendingQuestStage = static_cast<int32>(EEverthawQuestStage::Complete);
		break;

	case EEverthawQuestStage::Complete:
	default:
		DialogueLines.Add(TEXT("Festival is on, lanterns are lit, and nobody here owes"));
		DialogueLines.Add(TEXT("Winter anything this week. That is your doing."));
		DialogueLines.Add(TEXT("When the road to Solmere opens, you will be first through it."));
		break;
	}

	SetScreen(EEverthawScreen::Dialogue);
}

void AEverthawPlayerController::TickDialogue()
{
	if (WasInputKeyJustPressed(EKeys::E) ||
		WasInputKeyJustPressed(EKeys::Enter) ||
		WasInputKeyJustPressed(EKeys::SpaceBar) ||
		PressedBack())
	{
		CloseDialogue();
	}
}

void AEverthawPlayerController::CloseDialogue()
{
	if (PendingQuestStage >= 0)
	{
		QuestStage = static_cast<EEverthawQuestStage>(PendingQuestStage);
		PendingQuestStage = -1;

		if (QuestStage == EEverthawQuestStage::Complete && !bRewardPaid)
		{
			bRewardPaid = true;
			CompleteCurrentContract(); // contract 1 rewards, then Solmere opens
		}
		else if (QuestStage == EEverthawQuestStage::LightLanterns)
		{
			ShowToast(TEXT("New quest: Lantern Law - light the three tide lanterns"));
		}
		SaveCharacter(false);
	}
	if (PendingContractAction == 1)
	{
		ContractStage = EEverthawContractStage::Objective;
		ObjectiveCount = 0;
		ObjectiveMask = 0;
		ShowToast(FString::Printf(TEXT("Contract signed: %s"),
			EverthawData::GetContract(ContractIndex).Name));
		SaveCharacter(false);
	}
	else if (PendingContractAction == 2)
	{
		CompleteCurrentContract();
	}
	else if (PendingContractAction == 3)
	{
		PendingContractAction = 0;
		SetScreen(EEverthawScreen::FinalChoice);
		return;
	}
	PendingContractAction = 0;
	SetScreen(EEverthawScreen::Playing);
}

bool AEverthawPlayerController::IsLanternLit(int32 Index) const
{
	return Index >= 0 && (LanternsLitMask & (1 << Index)) != 0;
}

int32 AEverthawPlayerController::GetLitLanternCount() const
{
	int32 Count = 0;
	for (int32 Index = 0; Index < EverthawData::LanternCount(); ++Index)
	{
		if (IsLanternLit(Index))
		{
			++Count;
		}
	}
	return Count;
}

bool AEverthawPlayerController::GetObjectiveLocation(FVector& OutLocation) const
{
	if (bCampaignComplete)
	{
		return false;
	}
	if (ContractIndex == 0)
	{
		switch (QuestStage)
		{
		case EEverthawQuestStage::TalkToPippa:
		case EEverthawQuestStage::ReturnToPippa:
			OutLocation = EverthawData::PippaLocation();
			return CurrentZoneIndex == 1;
		case EEverthawQuestStage::LightLanterns:
		{
			int32 Best = -1;
			float BestDistance = 1000000.0f;
			for (int32 Index = 0; Index < EverthawData::LanternCount(); ++Index)
			{
				if (IsLanternLit(Index)) { continue; }
				const float Distance = DistanceTo2D(EverthawData::LanternLocation(Index));
				if (Distance < BestDistance) { BestDistance = Distance; Best = Index; }
			}
			if (Best >= 0 && CurrentZoneIndex == 1)
			{
				OutLocation = EverthawData::LanternLocation(Best);
				return true;
			}
			return false;
		}
		default:
			return false;
		}
	}

	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	if (Contract.ZoneIndex != CurrentZoneIndex)
	{
		return false; // the tracker says where to travel instead
	}
	if (ContractStage != EEverthawContractStage::Objective)
	{
		for (int32 Index = 0; Index < EverthawData::NpcCount(); ++Index)
		{
			const EverthawData::FNpcInfo Info = EverthawData::GetNpc(Index);
			if (FString(Info.Id) == Contract.GiverNpcId)
			{
				OutLocation = EverthawData::ZoneCenter(Info.ZoneIndex)
					+ FVector(Info.OffsetX, Info.OffsetY, 0.0);
				return true;
			}
		}
		return false;
	}
	if (Contract.ObjectiveKind == EverthawData::ObjectiveDefeat)
	{
		AEverthawGameMode* Mode = GameMode();
		float BestDistance = 1000000.0f;
		bool bFound = false;
		if (Mode)
		{
			for (const AEverthawEnemy* Enemy : Mode->GetEnemies())
			{
				if (Enemy && Enemy->IsAlive() && Enemy->ZoneIndex == CurrentZoneIndex)
				{
					const float Distance = DistanceTo2D(Enemy->GetActorLocation());
					if (Distance < BestDistance)
					{
						BestDistance = Distance;
						OutLocation = Enemy->GetActorLocation();
						bFound = true;
					}
				}
			}
		}
		return bFound;
	}
	for (int32 Slot = 0; Slot < Contract.ObjectiveCount; ++Slot)
	{
		if ((ObjectiveMask & (1 << Slot)) == 0)
		{
			OutLocation = EverthawData::ObjectiveLocation(Contract.ZoneIndex, Slot);
			return true;
		}
	}
	return false;
}

FString AEverthawPlayerController::GetContractTitle() const
{
	if (bCampaignComplete)
	{
		return TEXT("THE SEASONS, SETTLED");
	}
	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	return FString::Printf(TEXT("ACT %d - %s"), Contract.Act, Contract.Name);
}

FString AEverthawPlayerController::GetQuestTrackerText() const
{
	if (bCampaignComplete)
	{
		return TEXT("Free roam - every zone is open (M)");
	}
	if (ContractIndex == 0)
	{
		switch (QuestStage)
		{
		case EEverthawQuestStage::TalkToPippa:
			return TEXT("Talk to Pippa on the dock");
		case EEverthawQuestStage::LightLanterns:
			return FString::Printf(TEXT("Light the tide lanterns (%d of %d)"),
				GetLitLanternCount(), EverthawData::LanternCount());
		case EEverthawQuestStage::ReturnToPippa:
			return TEXT("Return to Pippa");
		default:
			return TEXT("Complete - the Shallows are lit");
		}
	}
	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	if (Contract.ZoneIndex != CurrentZoneIndex)
	{
		return FString::Printf(TEXT("Travel (M): %s"), EverthawData::GetZone(Contract.ZoneIndex).Name);
	}
	FString Giver = Contract.GiverNpcId;
	for (int32 Index = 0; Index < EverthawData::NpcCount(); ++Index)
	{
		if (FString(EverthawData::GetNpc(Index).Id) == Contract.GiverNpcId)
		{
			Giver = EverthawData::GetNpc(Index).Name;
		}
	}
	switch (ContractStage)
	{
	case EEverthawContractStage::TalkToGiver:
		return FString::Printf(TEXT("Talk to %s"), *Giver);
	case EEverthawContractStage::Objective:
		return FString::Printf(TEXT("%s (%d of %d)"),
			Contract.ObjectiveText, ObjectiveCount, Contract.ObjectiveCount);
	default:
		return FString::Printf(TEXT("Return to %s"), *Giver);
	}
}

void AEverthawPlayerController::ShowToast(const FString& Text)
{
	Toast = Text;
	ToastTime = 4.5f;
}

// ------------------------------------------------------------ character

void AEverthawPlayerController::StartNewCharacter()
{
	QuestStage = EEverthawQuestStage::TalkToPippa;
	LanternsLitMask = 0;
	Experience = 0;
	Thawmarks = 0;
	bRewardPaid = false;
	ContractIndex = 0;
	ContractStage = EEverthawContractStage::TalkToGiver;
	ObjectiveCount = 0;
	ObjectiveMask = 0;
	bCampaignComplete = false;
	EndingIndex = -1;
	CurrentZoneIndex = 1;
	Shield = 0;
	Resource = 100.0f;
	Inventory.Reset();
	Inventory.Add(TEXT("thaw_tonic"), 3);
	Health = static_cast<float>(GetMaxHealth());
	ChatLines.Reset();
	AddChat(TEXT("[System] Welcome to Everthaw. Magic obeys paperwork."));
	AddChat(TEXT("[Tally] Ledger-moth assigned. Receipts will be kept."));
	PendingLocation = EverthawData::SpawnLocation();
	PendingYaw = 0.0f;
	bPendingLocationSet = true;
	ApplyCloakColor();
	RefreshQuestVisuals();
	SetScreen(EEverthawScreen::Loading);
}

void AEverthawPlayerController::ContinueSavedCharacter()
{
	USaveGame* Raw = UGameplayStatics::LoadGameFromSlot(SaveSlotName, SaveUserIndex);
	UEverthawSaveGame* Save = Cast<UEverthawSaveGame>(Raw);
	if (!Save)
	{
		// Slot vanished or came from an incompatible build: fall back to
		// character creation rather than a dead Continue button.
		bHasSave = false;
		SetScreen(EEverthawScreen::CreateCharacter);
		return;
	}

	NameIndex = EverthawData::WrapIndex(Save->NameIndex, EverthawData::NameCount());
	ClassIndex = EverthawData::WrapIndex(Save->ClassIndex, EverthawData::ClassCount());
	OriginIndex = EverthawData::WrapIndex(Save->OriginIndex, EverthawData::OriginCount());
	CloakIndex = EverthawData::WrapIndex(Save->CloakIndex, EverthawData::CloakCount());
	QuestStage = static_cast<EEverthawQuestStage>(
		FMath::Clamp(Save->QuestStage, 0, 3));
	LanternsLitMask = Save->LanternsLitMask;
	Experience = Save->Experience;
	Thawmarks = Save->Thawmarks;
	bRewardPaid = (QuestStage == EEverthawQuestStage::Complete);

	if (Save->SaveVersion >= 2)
	{
		ContractIndex = FMath::Clamp(Save->ContractIndex, 0, EverthawData::ContractCount() - 1);
		ContractStage = static_cast<EEverthawContractStage>(FMath::Clamp(Save->ContractStage, 0, 2));
		ObjectiveCount = FMath::Max(0, Save->ObjectiveCount);
		ObjectiveMask = Save->ObjectiveMask;
		bCampaignComplete = Save->bCampaignComplete;
		EndingIndex = FMath::Clamp(Save->EndingIndex, -1, EverthawData::EndingCount() - 1);
		CurrentZoneIndex = EverthawData::WrapIndex(Save->CurrentZoneIndex, EverthawData::ZoneCount());
		Inventory = Save->Inventory;
		Shield = FMath::Max(0, Save->Shield);
		Health = Save->Health > 0
			? FMath::Min(static_cast<float>(Save->Health), static_cast<float>(GetMaxHealth()))
			: static_cast<float>(GetMaxHealth());
	}
	else
	{
		// v0.1 slot: only Lantern Law existed. A finished opening resumes at
		// contract 2 with Solmere open; an unfinished one resumes in place.
		ContractIndex = bRewardPaid ? 1 : 0;
		ContractStage = EEverthawContractStage::TalkToGiver;
		ObjectiveCount = 0;
		ObjectiveMask = 0;
		bCampaignComplete = false;
		EndingIndex = -1;
		CurrentZoneIndex = 1;
		Inventory.Reset();
		Inventory.Add(TEXT("thaw_tonic"), 3);
		Shield = 0;
		Health = static_cast<float>(GetMaxHealth());
	}
	Resource = 100.0f;
	ChatLines.Reset();
	AddChat(TEXT("[System] Character filed back in. Tally kept your place."));
	PendingLocation = Save->PlayerLocation;
	if (PendingLocation.IsNearlyZero())
	{
		PendingLocation = EverthawData::SpawnLocation();
	}
	PendingYaw = Save->PlayerYaw;
	bPendingLocationSet = true;

	ApplyCloakColor();
	RefreshQuestVisuals();
	SetScreen(EEverthawScreen::Loading);
}

void AEverthawPlayerController::EnterWorld()
{
	if (AEverthawCharacter* ControlledCharacter = GetPawn<AEverthawCharacter>())
	{
		if (bPendingLocationSet)
		{
			FVector Location = PendingLocation;
			// Never resume inside the dock, whatever an old save says.
			Location.Z = FMath::Max(Location.Z, 140.0);
			ControlledCharacter->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
			ControlledCharacter->SetActorRotation(FRotator(0.0, PendingYaw, 0.0));
			bPendingLocationSet = false;
		}
		SetControlRotation(FRotator(-12.0, PendingYaw, 0.0));
	}
	ApplyCloakColor();
	RefreshQuestVisuals();
	if (AEverthawGameMode* Mode = GameMode())
	{
		if (AEverthawCompanion* Tally = Mode->GetCompanion())
		{
			Tally->SnapToPlayer();
		}
	}
	SetScreen(EEverthawScreen::Playing);
	SaveCharacter(false);
}

void AEverthawPlayerController::SaveCharacter(bool bAnnounce)
{
	USaveGame* Raw = UGameplayStatics::CreateSaveGameObject(UEverthawSaveGame::StaticClass());
	UEverthawSaveGame* Save = Cast<UEverthawSaveGame>(Raw);
	if (!Save)
	{
		return;
	}

	Save->SaveVersion = 2;
	Save->NameIndex = NameIndex;
	Save->ClassIndex = ClassIndex;
	Save->OriginIndex = OriginIndex;
	Save->CloakIndex = CloakIndex;
	Save->QuestStage = static_cast<int32>(QuestStage);
	Save->LanternsLitMask = LanternsLitMask;
	Save->Experience = Experience;
	Save->Thawmarks = Thawmarks;
	if (const APawn* CurrentPawn = GetPawn())
	{
		Save->PlayerLocation = CurrentPawn->GetActorLocation();
	}
	Save->PlayerYaw = static_cast<float>(GetControlRotation().Yaw);
	Save->ContractIndex = ContractIndex;
	Save->ContractStage = static_cast<int32>(ContractStage);
	Save->ObjectiveCount = ObjectiveCount;
	Save->ObjectiveMask = ObjectiveMask;
	Save->bCampaignComplete = bCampaignComplete;
	Save->EndingIndex = EndingIndex;
	Save->CurrentZoneIndex = CurrentZoneIndex;
	Save->Health = GetHealth();
	Save->Shield = Shield;
	Save->Inventory = Inventory;

	const bool bSaved = UGameplayStatics::SaveGameToSlot(Save, SaveSlotName, SaveUserIndex);
	bHasSave = bHasSave || bSaved;
	if (bAnnounce)
	{
		ShowToast(bSaved
			? TEXT("Character saved. Filed in triplicate.")
			: TEXT("Save failed - the clerk apologises."));
	}
}

void AEverthawPlayerController::RefreshSavePresence()
{
	bHasSave = UGameplayStatics::DoesSaveGameExist(SaveSlotName, SaveUserIndex);
}

void AEverthawPlayerController::ApplyCloakColor()
{
	if (AEverthawCharacter* ControlledCharacter = GetPawn<AEverthawCharacter>())
	{
		ControlledCharacter->SetCloakColor(EverthawData::GetCloak(CloakIndex).Color);
	}
}

void AEverthawPlayerController::RefreshQuestVisuals()
{
	if (UWorld* World = GetWorld())
	{
		if (AEverthawGameMode* Mode = World->GetAuthGameMode<AEverthawGameMode>())
		{
			Mode->RefreshQuestVisuals();
		}
	}
}

// ------------------------------------------------------------ v0.2 systems

AEverthawGameMode* AEverthawPlayerController::GameMode() const
{
	return GetWorld() ? GetWorld()->GetAuthGameMode<AEverthawGameMode>() : nullptr;
}

int32 AEverthawPlayerController::GetLevel() const
{
	return EverthawData::LevelForXp(Experience);
}

int32 AEverthawPlayerController::BestGearBonus(bool bPower) const
{
	// Best owned gear only, never summed: contract gear is a ladder, and a
	// simple rule the character panel can state in one line.
	int32 Best = 0;
	for (const TPair<FString, int32>& Pair : Inventory)
	{
		const int32 Index = EverthawData::FindItemIndex(Pair.Key);
		if (Index >= 0 && Pair.Value > 0)
		{
			const EverthawData::FItemInfo Item = EverthawData::GetItem(Index);
			Best = FMath::Max(Best, bPower ? Item.PowerBonus : Item.HealthBonus);
		}
	}
	return Best;
}

int32 AEverthawPlayerController::GetMaxHealth() const
{
	const EverthawData::FClassInfo Class = EverthawData::GetClass(ClassIndex);
	return Class.BaseHealth + Class.HealthPerLevel * (GetLevel() - 1) + BestGearBonus(false);
}

int32 AEverthawPlayerController::GetHealth() const
{
	return FMath::Clamp(static_cast<int32>(Health + 0.5f), 0, GetMaxHealth());
}

int32 AEverthawPlayerController::GetPower() const
{
	const EverthawData::FClassInfo Class = EverthawData::GetClass(ClassIndex);
	return Class.BasePower + Class.PowerPerLevel * (GetLevel() - 1) + BestGearBonus(true);
}

int32 AEverthawPlayerController::GetArmor() const
{
	return EverthawData::GetClass(ClassIndex).Armor + (GetLevel() - 1) / 3;
}

float AEverthawPlayerController::GetAbilityCooldown(int32 Index) const
{
	return (Index >= 0 && Index < 4) ? FMath::Max(0.0f, Cooldowns[Index]) : 0.0f;
}

int32 AEverthawPlayerController::GetItemCount(const FString& ItemId) const
{
	const int32* Count = Inventory.Find(ItemId);
	return Count ? *Count : 0;
}

void AEverthawPlayerController::AddChat(const FString& Line)
{
	ChatLines.Add(Line);
	while (ChatLines.Num() > 40)
	{
		ChatLines.RemoveAt(0);
	}
}

void AEverthawPlayerController::GainExperience(int32 Amount)
{
	const int32 Before = GetLevel();
	Experience += FMath::Max(0, Amount);
	if (GetLevel() > Before)
	{
		Health = static_cast<float>(GetMaxHealth());
		Resource = 100.0f;
		AddChat(FString::Printf(TEXT("[System] Level %d. The ledger approves."), GetLevel()));
		ShowToast(FString::Printf(TEXT("Level %d!"), GetLevel()));
	}
}

void AEverthawPlayerController::AddItem(const FString& ItemId, int32 Count, bool bAnnounce)
{
	if (EverthawData::FindItemIndex(ItemId) < 0 || Count <= 0)
	{
		return;
	}
	Inventory.FindOrAdd(ItemId) += Count;
	if (bAnnounce)
	{
		AddChat(FString::Printf(TEXT("[Loot] %s x%d"),
			EverthawData::GetItem(EverthawData::FindItemIndex(ItemId)).Name, Count));
	}
}

void AEverthawPlayerController::UseTonic()
{
	if (GetItemCount(TEXT("thaw_tonic")) <= 0)
	{
		ShowToast(TEXT("No Thaw Tonics. Caches and foes carry them."));
		return;
	}
	if (GetHealth() >= GetMaxHealth())
	{
		return;
	}
	Inventory.FindOrAdd(FString(TEXT("thaw_tonic"))) -= 1;
	Health = FMath::Min(static_cast<float>(GetMaxHealth()),
		Health + GetMaxHealth() * 0.35f);
	ShowToast(TEXT("Thaw Tonic: warm, amber, mildly legal."));
}

void AEverthawPlayerController::TickRegeneration(float DeltaTime)
{
	Resource = FMath::Min(100.0f, Resource + 11.0f * DeltaTime);
	SecondsSinceDamage += DeltaTime;
	for (int32 Index = 0; Index < 4; ++Index)
	{
		Cooldowns[Index] = FMath::Max(0.0f, Cooldowns[Index] - DeltaTime);
	}
	if (SecondsSinceDamage > 6.0f && Health > 0.0f)
	{
		Health = FMath::Min(static_cast<float>(GetMaxHealth()),
			Health + (3.0f + GetLevel() * 0.4f) * DeltaTime);
	}
}

void AEverthawPlayerController::UseAbility(int32 AbilityIndex)
{
	if (AbilityIndex < 0 || AbilityIndex > 3 || !GetPawn())
	{
		return;
	}
	const EverthawData::FAbilityInfo Ability =
		EverthawData::GetAbility(ClassIndex, AbilityIndex);
	if (GetLevel() < Ability.UnlockLevel)
	{
		ShowToast(FString::Printf(TEXT("%s unlocks at level %d"), Ability.Name, Ability.UnlockLevel));
		return;
	}
	if (Cooldowns[AbilityIndex] > 0.0f)
	{
		return;
	}
	if (Resource < Ability.ResourceCost)
	{
		ShowToast(FString::Printf(TEXT("Not enough %s"),
			EverthawData::GetClass(ClassIndex).ResourceName));
		return;
	}

	const int32 Amount = FMath::Max(1, GetPower() * Ability.PowerPercent / 100);
	if (Ability.Effect == EverthawData::EffectHeal)
	{
		Health = FMath::Min(static_cast<float>(GetMaxHealth()), Health + Amount);
	}
	else if (Ability.Effect == EverthawData::EffectGuard)
	{
		Shield = FMath::Max(Shield, Amount);
	}
	else
	{
		// Nearest foe for a strike, everyone in reach for an area ability.
		// No tab-targeting state to go stale; range is the whole rule.
		AEverthawGameMode* Mode = GameMode();
		TArray<AEverthawEnemy*> Targets;
		AEverthawEnemy* Nearest = nullptr;
		float BestDistance = Ability.RangeCm;
		if (Mode)
		{
			for (AEverthawEnemy* Enemy : Mode->GetEnemies())
			{
				if (!Enemy || !Enemy->IsAlive() || Enemy->ZoneIndex != CurrentZoneIndex)
				{
					continue;
				}
				const float Distance = DistanceTo2D(Enemy->GetActorLocation());
				if (Distance <= Ability.RangeCm)
				{
					Targets.Add(Enemy);
					if (Distance <= BestDistance) { BestDistance = Distance; Nearest = Enemy; }
				}
			}
		}
		if (Targets.Num() == 0)
		{
			ShowToast(TEXT("No foe in range."));
			return; // no cost, no cooldown, for swinging at paperwork
		}
		const bool bCritical = FMath::FRand() < 0.15f;
		const int32 Damage = bCritical ? Amount * 3 / 2 : Amount;
		if (Ability.Effect == EverthawData::EffectArea)
		{
			for (AEverthawEnemy* Enemy : Targets) { Enemy->ApplyEverthawDamage(Damage); }
		}
		else if (Nearest)
		{
			Nearest->ApplyEverthawDamage(Damage);
		}
		if (bCritical)
		{
			AddChat(FString::Printf(TEXT("[Combat] %s, underlined twice!"), Ability.Name));
		}
	}
	Resource -= Ability.ResourceCost;
	Cooldowns[AbilityIndex] = Ability.CooldownSeconds;
	if (AbilityIndex > 0)
	{
		ShowToast(Ability.Name);
	}
}

void AEverthawPlayerController::ApplyPlayerDamage(int32 Amount, const FString& SourceName)
{
	if (Screen != EEverthawScreen::Playing || Health <= 0.0f)
	{
		return;
	}
	int32 Remaining = FMath::Max(1, Amount - GetArmor() / 2);
	const int32 Absorbed = FMath::Min(Shield, Remaining);
	Shield -= Absorbed;
	Remaining -= Absorbed;
	Health -= Remaining;
	SecondsSinceDamage = 0.0f;
	if (Health > 0.0f)
	{
		return;
	}
	// Resurrection has a waiting room, and a small filing fee.
	const int32 Fee = FMath::Min(Thawmarks, 10 + GetLevel() * 2);
	Thawmarks -= Fee;
	Shield = 0;
	DeathText = FString::Printf(
		TEXT("Filed under 'deceased, pending' by %s. Fee: %d Thawmarks."),
		*SourceName, Fee);
	AddChat(TEXT("[System] Please take a ticket and wait to be called."));
	SetScreen(EEverthawScreen::WaitingRoom);
}

void AEverthawPlayerController::TickWaitingRoom()
{
	if (ScreenTime < 5.0f)
	{
		return;
	}
	Health = static_cast<float>(GetMaxHealth());
	Resource = 100.0f;
	if (APawn* ControlledPawn = GetPawn())
	{
		ControlledPawn->SetActorLocation(EverthawData::ZoneSpawn(CurrentZoneIndex),
			false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (AEverthawGameMode* Mode = GameMode())
	{
		if (AEverthawCompanion* Tally = Mode->GetCompanion()) { Tally->SnapToPlayer(); }
	}
	ShowToast(TEXT("Called at last. The waiting room magazines were from 1726."));
	SetScreen(EEverthawScreen::Playing);
	SaveCharacter(false);
}

void AEverthawPlayerController::OnEnemyDefeated(AEverthawEnemy* Enemy)
{
	if (!Enemy)
	{
		return;
	}
	const EverthawData::FEnemyInfo Info = EverthawData::GetEnemy(Enemy->EnemyIndex);
	Thawmarks += Info.Thawmarks;
	GainExperience(Info.Experience);
	AddChat(FString::Printf(TEXT("[Combat] %s defeated: +%d XP, +%d Thawmarks"),
		Info.Name, Info.Experience, Info.Thawmarks));
	if (FMath::FRand() < Info.LootChance)
	{
		AddItem(Info.LootItemId, 1, true);
	}
	if (!bCampaignComplete && ContractIndex > 0
		&& ContractStage == EEverthawContractStage::Objective)
	{
		const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
		if (Contract.ObjectiveKind == EverthawData::ObjectiveDefeat
			&& Contract.ZoneIndex == Enemy->ZoneIndex)
		{
			AdvanceObjective(1);
			return;
		}
	}
	SaveCharacter(false);
}

void AEverthawPlayerController::AdvanceObjective(int32 Amount)
{
	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	ObjectiveCount = FMath::Min(Contract.ObjectiveCount, ObjectiveCount + Amount);
	if (ObjectiveCount >= Contract.ObjectiveCount)
	{
		ContractStage = EEverthawContractStage::ReturnToGiver;
		ShowToast(TEXT("Objective complete, witnessed, and filed. Return to the giver."));
	}
	else
	{
		ShowToast(FString::Printf(TEXT("%s (%d of %d)"),
			Contract.ObjectiveText, ObjectiveCount, Contract.ObjectiveCount));
	}
	SaveCharacter(false);
}

bool AEverthawPlayerController::IsObjectiveSlotActive(int32 ZoneIndex, int32 Slot) const
{
	if (bCampaignComplete || ContractIndex == 0
		|| ContractStage != EEverthawContractStage::Objective)
	{
		return false;
	}
	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	return Contract.ZoneIndex == ZoneIndex
		&& (Contract.ObjectiveKind == EverthawData::ObjectiveCollect
			|| Contract.ObjectiveKind == EverthawData::ObjectiveAttune)
		&& Slot >= 0 && Slot < Contract.ObjectiveCount
		&& (ObjectiveMask & (1 << Slot)) == 0;
}

bool AEverthawPlayerController::IsZoneUnlocked(int32 ZoneIndex) const
{
	if (ZoneIndex == 1 || bCampaignComplete)
	{
		return true;
	}
	for (int32 Index = 0; Index <= ContractIndex && Index < EverthawData::ContractCount(); ++Index)
	{
		if (EverthawData::GetContract(Index).ZoneIndex == ZoneIndex)
		{
			return true;
		}
	}
	return false;
}

void AEverthawPlayerController::TravelToZone(int32 ZoneIndex)
{
	ZoneIndex = EverthawData::WrapIndex(ZoneIndex, EverthawData::ZoneCount());
	if (!IsZoneUnlocked(ZoneIndex))
	{
		ShowToast(TEXT("No travel stamp for that zone yet. Follow the contracts."));
		return;
	}
	CurrentZoneIndex = ZoneIndex;
	PendingLocation = EverthawData::ZoneSpawn(ZoneIndex);
	PendingYaw = 0.0f;
	bPendingLocationSet = true;
	AddChat(FString::Printf(TEXT("[System] Travel filed: %s"),
		EverthawData::GetZone(ZoneIndex).Name));
	SetScreen(EEverthawScreen::Loading); // EnterWorld teleports behind it
}

AEverthawNPC* AEverthawPlayerController::NearestNpc(float MaxDistance) const
{
	AEverthawGameMode* Mode = GameMode();
	AEverthawNPC* Best = nullptr;
	float BestDistance = MaxDistance;
	if (Mode)
	{
		for (AEverthawNPC* Npc : Mode->GetNpcs())
		{
			if (Npc && Npc->ZoneIndex == CurrentZoneIndex)
			{
				const float Distance = DistanceTo2D(Npc->GetActorLocation());
				if (Distance <= BestDistance) { BestDistance = Distance; Best = Npc; }
			}
		}
	}
	return Best;
}

void AEverthawPlayerController::OpenNpcDialogue(AEverthawNPC* Npc)
{
	if (!Npc)
	{
		return;
	}
	if (ContractIndex == 0 && Npc->DataId == TEXT("pippa"))
	{
		OpenPippaDialogue(); // the opening keeps its original, longer scene
		return;
	}
	const EverthawData::FNpcInfo Info = EverthawData::GetNpc(Npc->NpcIndex);
	DialogueSpeaker = FString::Printf(TEXT("%s, %s"), Info.Name, Info.Title);
	DialogueLines.Reset();
	PendingQuestStage = -1;
	PendingContractAction = 0;

	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	if (!bCampaignComplete && ContractIndex > 0 && Npc->DataId == Contract.GiverNpcId)
	{
		if (ContractStage == EEverthawContractStage::TalkToGiver)
		{
			DialogueLines.Add(Contract.OfferA);
			DialogueLines.Add(Contract.OfferB);
			DialogueLines.Add(FString::Printf(
				TEXT("Contract: %s (act %d, level %d) - %s x%d"),
				Contract.Name, Contract.Act, Contract.RecommendedLevel,
				Contract.ObjectiveText, Contract.ObjectiveCount));
			PendingContractAction = 1;
		}
		else if (ContractStage == EEverthawContractStage::Objective)
		{
			DialogueLines.Add(FString::Printf(TEXT("%s: %d of %d. The gold marker knows the way."),
				Contract.ObjectiveText, ObjectiveCount, Contract.ObjectiveCount));
			DialogueLines.Add(TEXT("Tally is keeping the receipts. So am I."));
		}
		else
		{
			DialogueLines.Add(Contract.CompleteA);
			DialogueLines.Add(Contract.CompleteB);
			PendingContractAction =
				(ContractIndex == EverthawData::ContractCount() - 1) ? 3 : 2;
		}
	}
	else
	{
		DialogueLines.Add(Info.LineA);
		DialogueLines.Add(Info.LineB);
	}
	SetScreen(EEverthawScreen::Dialogue);
}

void AEverthawPlayerController::CompleteCurrentContract()
{
	const EverthawData::FContractInfo Contract = EverthawData::GetContract(ContractIndex);
	Thawmarks += Contract.ThawmarkReward;
	AddItem(Contract.RewardItemId, 1, true);
	GainExperience(Contract.ExperienceReward);
	const int32 ItemIndex = EverthawData::FindItemIndex(Contract.RewardItemId);
	ShowToast(FString::Printf(TEXT("%s complete: +%d XP, +%d Thawmarks%s%s"),
		Contract.Name, Contract.ExperienceReward, Contract.ThawmarkReward,
		ItemIndex >= 0 ? TEXT(", ") : TEXT(""),
		ItemIndex >= 0 ? EverthawData::GetItem(ItemIndex).Name : TEXT("")));
	AddChat(FString::Printf(TEXT("[Contract] %s, signed and settled."), Contract.Name));

	if (ContractIndex + 1 >= EverthawData::ContractCount())
	{
		bCampaignComplete = true;
	}
	else
	{
		++ContractIndex;
		ContractStage = EEverthawContractStage::TalkToGiver;
		ObjectiveCount = 0;
		ObjectiveMask = 0;
		const EverthawData::FContractInfo Next = EverthawData::GetContract(ContractIndex);
		AddChat(FString::Printf(TEXT("[Contract] Next: %s in %s (M to travel)."),
			Next.Name, EverthawData::GetZone(Next.ZoneIndex).Name));
	}
	SaveCharacter(false);
}

void AEverthawPlayerController::TickOverlay()
{
	if (PressedBack())
	{
		Overlay = EEverthawOverlay::None;
		return;
	}
	if (Overlay == EEverthawOverlay::WorldMap)
	{
		if (WasInputKeyJustPressed(EKeys::Up) || WasInputKeyJustPressed(EKeys::W))
		{
			MapSelection = EverthawData::WrapIndex(MapSelection - 1, EverthawData::ZoneCount());
		}
		if (WasInputKeyJustPressed(EKeys::Down) || WasInputKeyJustPressed(EKeys::S))
		{
			MapSelection = EverthawData::WrapIndex(MapSelection + 1, EverthawData::ZoneCount());
		}
		if (WasInputKeyJustPressed(EKeys::Enter))
		{
			TravelToZone(MapSelection);
			return;
		}
	}
	if (Overlay == EEverthawOverlay::Chat)
	{
		// Local chat until the Java link is wired: system, combat, loot and
		// contract lines are real; player lines are quick-chat, because
		// polled key state is not a text field and pretending otherwise
		// would be worse than saying so.
		static const TCHAR* Quick[] =
		{
			TEXT("For Solmere!"), TEXT("Mind the paperwork."),
			TEXT("Tally, receipts."), TEXT("Winter can wait.")
		};
		const FKey Keys[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			if (WasInputKeyJustPressed(Keys[Index]))
			{
				AddChat(FString::Printf(TEXT("[You] %s"), Quick[Index]));
				AddChat(TEXT("[Tally] Filed under 'said with feeling'."));
			}
		}
	}
	// The same key closes a panel; another panel key switches to it.
	struct FPanelKey { FKey Key; EEverthawOverlay Panel; };
	const FPanelKey Panels[] =
	{
		{ EKeys::M, EEverthawOverlay::WorldMap }, { EKeys::J, EEverthawOverlay::Journal },
		{ EKeys::I, EEverthawOverlay::Inventory }, { EKeys::C, EEverthawOverlay::Character }
	};
	for (const FPanelKey& Panel : Panels)
	{
		if (WasInputKeyJustPressed(Panel.Key))
		{
			Overlay = (Overlay == Panel.Panel) ? EEverthawOverlay::None : Panel.Panel;
			if (Overlay == EEverthawOverlay::WorldMap) { MapSelection = CurrentZoneIndex; }
			return;
		}
	}
}

void AEverthawPlayerController::TickFinalChoice()
{
	if (!UpdateMenuSelection(EverthawData::EndingCount()))
	{
		return;
	}
	EndingIndex = EverthawData::WrapIndex(MenuIndex, EverthawData::EndingCount());
	CompleteCurrentContract(); // pays the final contract, opens free roam
	SetScreen(EEverthawScreen::Ending);
}

void AEverthawPlayerController::TickEnding()
{
	if (ScreenTime > 0.6f
		&& (WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::E)))
	{
		SetScreen(EEverthawScreen::Playing);
	}
}
