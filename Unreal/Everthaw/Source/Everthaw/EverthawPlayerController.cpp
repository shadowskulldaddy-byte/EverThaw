#include "EverthawPlayerController.h"

#include "Engine/EngineTypes.h"
#include "Engine/World.h"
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
	AEverthawCharacter* Character = GetPawn<AEverthawCharacter>();
	if (!Character)
	{
		return;
	}

	if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Escape))
	{
		SetScreen(EEverthawScreen::Paused);
		return;
	}

	// The shallows are finite. Anyone who walks off the edge of the world
	// is politely returned to the landing instead of falling forever.
	if (Character->GetActorLocation().Z < -600.0)
	{
		Character->SetActorLocation(
			EverthawData::SpawnLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		ShowToast(TEXT("The tide returns you to the landing."));
	}

	// Mouse camera: the same values a legacy BindAxis("MouseX") would have
	// delivered, read directly so no input mappings or assets are needed.
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	GetInputMouseDelta(MouseX, MouseY);
	Character->AddControllerYawInput(MouseX);
	Character->AddControllerPitchInput(MouseY);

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
		Character->AddMovementInput(Move.GetSafeNormal(), 1.0f);
	}

	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		const bool bSprint = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		Movement->MaxWalkSpeed = bSprint ? 880.0f : 520.0f;
	}

	if (WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		Character->Jump();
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
	if (DistanceTo2D(EverthawData::PippaLocation()) <= InteractDistance)
	{
		return TEXT("E - Talk to Pippa of the Meltwater Compact");
	}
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
	return FString();
}

void AEverthawPlayerController::Interact()
{
	if (DistanceTo2D(EverthawData::PippaLocation()) <= InteractDistance)
	{
		OpenPippaDialogue();
		return;
	}

	const int32 Lantern = NearestLantern(InteractDistance);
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
			Experience += 120;
			Thawmarks += 25;
			ShowToast(TEXT("Lantern Law complete: +120 XP, +25 Thawmarks"));
		}
		else if (QuestStage == EEverthawQuestStage::LightLanterns)
		{
			ShowToast(TEXT("New quest: Lantern Law - light the three tide lanterns"));
		}
		SaveCharacter(false);
	}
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
	switch (QuestStage)
	{
	case EEverthawQuestStage::TalkToPippa:
	case EEverthawQuestStage::ReturnToPippa:
		OutLocation = EverthawData::PippaLocation();
		return true;

	case EEverthawQuestStage::LightLanterns:
	{
		// Nearest unlit lantern, so the marker always points somewhere useful.
		int32 Best = -1;
		float BestDistance = 1000000.0f;
		for (int32 Index = 0; Index < EverthawData::LanternCount(); ++Index)
		{
			if (IsLanternLit(Index))
			{
				continue;
			}
			const float Distance = DistanceTo2D(EverthawData::LanternLocation(Index));
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Index;
			}
		}
		if (Best >= 0)
		{
			OutLocation = EverthawData::LanternLocation(Best);
			return true;
		}
		return false;
	}

	case EEverthawQuestStage::Complete:
	default:
		return false;
	}
}

FString AEverthawPlayerController::GetQuestTrackerText() const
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
	case EEverthawQuestStage::Complete:
	default:
		return TEXT("Complete - the Shallows are lit");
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
	if (AEverthawCharacter* Character = GetPawn<AEverthawCharacter>())
	{
		if (bPendingLocationSet)
		{
			FVector Location = PendingLocation;
			// Never resume inside the dock, whatever an old save says.
			Location.Z = FMath::Max(Location.Z, 140.0);
			Character->SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
			Character->SetActorRotation(FRotator(0.0, PendingYaw, 0.0));
			bPendingLocationSet = false;
		}
		SetControlRotation(FRotator(-12.0, PendingYaw, 0.0));
	}
	ApplyCloakColor();
	RefreshQuestVisuals();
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

	Save->SaveVersion = 1;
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
	if (AEverthawCharacter* Character = GetPawn<AEverthawCharacter>())
	{
		Character->SetCloakColor(EverthawData::GetCloak(CloakIndex).Color);
	}
}

void AEverthawPlayerController::RefreshQuestVisuals()
{
	if (UWorld* World = GetWorld())
	{
		if (AEverthawGameMode* GameMode = World->GetAuthGameMode<AEverthawGameMode>())
		{
			GameMode->RefreshQuestVisuals();
		}
	}
}
