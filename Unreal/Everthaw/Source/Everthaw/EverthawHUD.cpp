#include "EverthawHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EverthawData.h"
#include "EverthawPlayerController.h"

namespace
{
	const FLinearColor Ink(0.92f, 0.94f, 0.96f);
	const FLinearColor Dim(0.62f, 0.72f, 0.78f);
	const FLinearColor Amber(1.00f, 0.70f, 0.22f);
	const FLinearColor Teal(0.25f, 0.85f, 0.85f);
	const FLinearColor DeepSea(0.012f, 0.07f, 0.10f, 1.0f);
	const FLinearColor PanelFill(0.02f, 0.10f, 0.14f, 0.88f);
	const FLinearColor PanelEdge(0.15f, 0.55f, 0.58f, 0.95f);
	const FLinearColor Shadow(0.0f, 0.0f, 0.0f, 0.75f);

	float UiScale(float Height)
	{
		return FMath::Clamp(Height / 900.0f, 0.70f, 1.40f);
	}
}

void AEverthawHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	AEverthawPlayerController* Controller =
		Cast<AEverthawPlayerController>(GetOwningPlayerController());
	if (!Controller)
	{
		return;
	}

	const float W = Canvas->ClipX;
	const float H = Canvas->ClipY;

	switch (Controller->GetScreen())
	{
	case EEverthawScreen::Boot:            DrawBoot(Controller, W, H); break;
	case EEverthawScreen::Title:           DrawTitle(Controller, W, H); break;
	case EEverthawScreen::HowToPlay:       DrawHowToPlay(W, H); break;
	case EEverthawScreen::CreateCharacter: DrawCreateCharacter(Controller, W, H); break;
	case EEverthawScreen::Loading:         DrawLoading(Controller, W, H); break;
	case EEverthawScreen::Playing:         DrawPlaying(Controller, W, H); break;
	case EEverthawScreen::Dialogue:
		DrawPlaying(Controller, W, H);
		DrawDialogue(Controller, W, H);
		break;
	case EEverthawScreen::Paused:
		DrawPlaying(Controller, W, H);
		DrawPaused(Controller, W, H);
		break;
	}
}

// ------------------------------------------------------------- primitives

void AEverthawHUD::Text(const FString& String, float X, float Y,
	const FLinearColor& Color, float Scale, UFont* Font)
{
	UFont* UseFont = Font ? Font : UEngine::GetMediumFont();
	DrawText(String, Shadow, X + 2.0f, Y + 2.0f, UseFont, Scale);
	DrawText(String, Color, X, Y, UseFont, Scale);
}

void AEverthawHUD::CenteredText(const FString& String, float CenterX, float Y,
	const FLinearColor& Color, float Scale, UFont* Font)
{
	UFont* UseFont = Font ? Font : UEngine::GetMediumFont();
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(String, Width, Height, UseFont, Scale);
	Text(String, CenterX - Width * 0.5f, Y, Color, Scale, UseFont);
}

void AEverthawHUD::Panel(float X, float Y, float Width, float Height,
	const FLinearColor& Fill)
{
	DrawRect(Fill, X, Y, Width, Height);
	DrawRect(PanelEdge, X, Y, Width, 2.0f);
	DrawRect(PanelEdge, X, Y + Height - 2.0f, Width, 2.0f);
	DrawRect(PanelEdge, X, Y, 2.0f, Height);
	DrawRect(PanelEdge, X + Width - 2.0f, Y, 2.0f, Height);
}

void AEverthawHUD::Backdrop(float Width, float Height)
{
	// Purchased spring above, meltwater below, a frostline on the horizon.
	DrawRect(DeepSea, 0.0f, 0.0f, Width, Height);
	DrawRect(FLinearColor(0.03f, 0.20f, 0.26f), 0.0f, Height * 0.62f, Width, Height * 0.38f);
	DrawRect(FLinearColor(0.05f, 0.36f, 0.40f), 0.0f, Height * 0.62f, Width, 3.0f);
	DrawRect(FLinearColor(0.85f, 0.92f, 1.0f, 0.85f), 0.0f, Height * 0.585f, Width, Height * 0.035f);
	DrawRect(Amber, Width * 0.78f, Height * 0.16f, Height * 0.09f, Height * 0.09f);
}

void AEverthawHUD::MenuItems(const TArray<FString>& Items, int32 Selected,
	float CenterX, float StartY, float LineHeight)
{
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const bool bSelected = (Index == Selected);
		const FString Label = bSelected
			? FString::Printf(TEXT(">  %s  <"), *Items[Index])
			: Items[Index];
		CenteredText(Label, CenterX, StartY + Index * LineHeight,
			bSelected ? Amber : Ink, LineHeight / 30.0f, UEngine::GetLargeFont());
	}
}

void AEverthawHUD::WorldLabel(const AEverthawPlayerController* Controller,
	const FVector& Location, const FString& String, const FLinearColor& Color)
{
	if (!Controller || !Canvas)
	{
		return;
	}
	FVector ViewLocation = FVector::ZeroVector;
	FRotator ViewRotation = FRotator::ZeroRotator;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	if (FVector::DotProduct(ViewRotation.Vector(), Location - ViewLocation) <= 0.0)
	{
		return; // behind the camera
	}
	const FVector Screen = Project(Location);
	if (Screen.X < 0.0 || Screen.X > Canvas->ClipX ||
		Screen.Y < 0.0 || Screen.Y > Canvas->ClipY)
	{
		return;
	}
	CenteredText(String, static_cast<float>(Screen.X), static_cast<float>(Screen.Y),
		Color, 1.15f * UiScale(Canvas->ClipY));
}

// ---------------------------------------------------------------- screens

void AEverthawHUD::DrawBoot(const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);
	DrawRect(FLinearColor(0.008f, 0.03f, 0.05f), 0.0f, 0.0f, W, H);
	CenteredText(TEXT("EVERTHAW"), W * 0.5f, H * 0.36f, Teal, 3.2f * S, UEngine::GetLargeFont());
	CenteredText(TEXT("The City That Borrowed Summer"), W * 0.5f, H * 0.36f + 95.0f * S, Dim, 1.3f * S);

	const float Progress = FMath::Clamp(Controller->GetScreenTime() / 2.2f, 0.0f, 1.0f);
	const float BarW = W * 0.34f;
	DrawRect(FLinearColor(0.05f, 0.14f, 0.18f), W * 0.5f - BarW * 0.5f, H * 0.62f, BarW, 10.0f * S);
	DrawRect(Amber, W * 0.5f - BarW * 0.5f, H * 0.62f, BarW * Progress, 10.0f * S);
	CenteredText(TEXT("Opening the ledger...   (Enter to skip)"), W * 0.5f, H * 0.62f + 28.0f * S, Dim, 1.05f * S);
}

void AEverthawHUD::DrawTitle(const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);
	Backdrop(W, H);
	CenteredText(TEXT("EVERTHAW"), W * 0.5f, H * 0.10f, Ink, 4.2f * S, UEngine::GetLargeFont());
	CenteredText(TEXT("The City That Borrowed Summer"), W * 0.5f, H * 0.10f + 125.0f * S, Amber, 1.6f * S);
	CenteredText(TEXT("Three hundred years ago Solmere bought eternal spring from Winter itself."),
		W * 0.5f, H * 0.10f + 180.0f * S, Dim, 1.15f * S);
	CenteredText(TEXT("The loan just came due."),
		W * 0.5f, H * 0.10f + 212.0f * S, Dim, 1.15f * S);

	const TArray<FString> Items = Controller->GetTitleMenuItems();
	MenuItems(Items, Controller->GetMenuIndex(), W * 0.5f, H * 0.50f, 52.0f * S);

	CenteredText(TEXT("Up / Down  choose      Enter  confirm"), W * 0.5f, H * 0.88f, Dim, 1.1f * S);
	CenteredText(Controller->DescribeSession(), W * 0.5f, H * 0.925f, Dim, 1.0f * S);
	CenteredText(TEXT("First playable slice: The Meltwater Shallows, levels 1-8"),
		W * 0.5f, H * 0.96f, Dim, 1.0f * S);
}

void AEverthawHUD::DrawHowToPlay(float W, float H)
{
	const float S = UiScale(H);
	Backdrop(W, H);
	CenteredText(TEXT("HOW TO PLAY"), W * 0.5f, H * 0.08f, Ink, 2.6f * S, UEngine::GetLargeFont());

	const TCHAR* Lines[] =
	{
		TEXT("W A S D            move"),
		TEXT("Mouse              camera  (click the window first in the editor)"),
		TEXT("Arrow keys         camera, if the mouse is not captured"),
		TEXT("Shift              sprint"),
		TEXT("Space              jump"),
		TEXT("E                  talk / light a tide lantern"),
		TEXT("P  or  Esc         pause, save, return to title"),
		TEXT(""),
		TEXT("Menus: Up / Down and Enter.  Character creation also uses"),
		TEXT("1-9 for class, Left / Right for cloak, N for name, O for origin."),
		TEXT(""),
		TEXT("Follow the gold marker. Your character saves as you play.")
	};
	const float X = W * 0.5f - 430.0f * S;
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Text(Lines[Index], X, H * 0.24f + Index * 42.0f * S, Ink, 1.35f * S);
	}
	CenteredText(TEXT("Enter or B - back"), W * 0.5f, H * 0.92f, Amber, 1.2f * S);
}

void AEverthawHUD::DrawCreateCharacter(
	const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);
	Backdrop(W, H);
	CenteredText(TEXT("SIGN THE THAWWARDEN LEDGER"), W * 0.5f, H * 0.05f, Ink, 2.4f * S, UEngine::GetLargeFont());

	// Class list, left.
	const float ListX = W * 0.08f;
	const float ListY = H * 0.18f;
	Panel(ListX - 20.0f * S, ListY - 18.0f * S, 400.0f * S, 560.0f * S, PanelFill);
	Text(TEXT("CLASS   (Up/Down or 1-9)"), ListX, ListY, Teal, 1.1f * S);
	for (int32 Index = 0; Index < EverthawData::ClassCount(); ++Index)
	{
		const bool bSelected = (Index == Controller->GetClassIndex());
		const FString Label = FString::Printf(TEXT("%s %d. %s"),
			bSelected ? TEXT(">") : TEXT(" "), Index + 1,
			EverthawData::GetClass(Index).Name);
		Text(Label, ListX, ListY + (48.0f + Index * 52.0f) * S,
			bSelected ? Amber : Ink, 1.45f * S, UEngine::GetLargeFont());
	}

	// The character being signed into existence, right.
	const EverthawData::FClassInfo Class = EverthawData::GetClass(Controller->GetClassIndex());
	const EverthawData::FCloakInfo Cloak = EverthawData::GetCloak(Controller->GetCloakIndex());
	const float X = W * 0.44f;
	Panel(X - 24.0f * S, ListY - 18.0f * S, W * 0.50f, 560.0f * S, PanelFill);

	Text(EverthawData::GetNamePreset(Controller->GetNameIndex()), X, ListY, Ink, 2.2f * S, UEngine::GetLargeFont());
	Text(TEXT("N - another name"), X, ListY + 72.0f * S, Dim, 1.05f * S);

	Text(FString::Printf(TEXT("%s  -  %s"), Class.Name, Class.Role),
		X, ListY + 130.0f * S, Amber, 1.7f * S, UEngine::GetLargeFont());
	Text(Class.Blurb, X, ListY + 192.0f * S, Ink, 1.15f * S);

	Text(FString::Printf(TEXT("Origin: %s"),
		EverthawData::GetOrigin(Controller->GetOriginIndex())),
		X, ListY + 272.0f * S, Ink, 1.25f * S);
	Text(TEXT("O - another origin"), X, ListY + 312.0f * S, Dim, 1.05f * S);

	Text(FString::Printf(TEXT("Cloak: %s"), Cloak.Name), X, ListY + 372.0f * S, Ink, 1.25f * S);
	DrawRect(Cloak.Color, X, ListY + 414.0f * S, 150.0f * S, 34.0f * S);
	Text(TEXT("Left / Right - another cloak"), X + 175.0f * S, ListY + 418.0f * S, Dim, 1.05f * S);

	Text(TEXT("Magic obeys paperwork. Sign carefully."),
		X, ListY + 490.0f * S, Dim, 1.1f * S);

	CenteredText(TEXT("Enter - begin in the Meltwater Shallows      B - back"),
		W * 0.5f, H * 0.92f, Amber, 1.3f * S);
}

void AEverthawHUD::DrawLoading(const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);
	Backdrop(W, H);
	CenteredText(TEXT("THE MELTWATER SHALLOWS"), W * 0.5f, H * 0.30f, Ink, 2.8f * S, UEngine::GetLargeFont());
	CenteredText(TEXT("Levels 1-8  -  a flooded coast of flood-farmers, boats between"),
		W * 0.5f, H * 0.30f + 105.0f * S, Dim, 1.2f * S);
	CenteredText(TEXT("rooftops, a spring festival, and a tide on an unpublished schedule."),
		W * 0.5f, H * 0.30f + 140.0f * S, Dim, 1.2f * S);

	const float Progress = FMath::Clamp(Controller->GetScreenTime() / 1.6f, 0.0f, 1.0f);
	const float BarW = W * 0.40f;
	DrawRect(FLinearColor(0.05f, 0.14f, 0.18f), W * 0.5f - BarW * 0.5f, H * 0.66f, BarW, 12.0f * S);
	DrawRect(Teal, W * 0.5f - BarW * 0.5f, H * 0.66f, BarW * Progress, 12.0f * S);
	CenteredText(TEXT("Filing your arrival with the Meltwater Compact..."),
		W * 0.5f, H * 0.66f + 32.0f * S, Dim, 1.05f * S);
}

void AEverthawHUD::DrawPlaying(const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);

	// Name plate and health, top left.
	Panel(24.0f * S, 24.0f * S, 410.0f * S, 128.0f * S, PanelFill);
	Text(EverthawData::GetNamePreset(Controller->GetNameIndex()),
		46.0f * S, 38.0f * S, Ink, 1.5f * S, UEngine::GetLargeFont());
	Text(FString::Printf(TEXT("Level %d %s    %d XP    %d Thawmarks"),
		Controller->GetLevel(),
		EverthawData::GetClass(Controller->GetClassIndex()).Name,
		Controller->GetExperience(), Controller->GetThawmarks()),
		46.0f * S, 84.0f * S, Dim, 1.1f * S);

	const float BarW = 360.0f * S;
	const float HealthFraction = Controller->GetMaxHealth() > 0
		? static_cast<float>(Controller->GetHealth()) / Controller->GetMaxHealth()
		: 0.0f;
	DrawRect(FLinearColor(0.16f, 0.03f, 0.03f, 0.95f), 46.0f * S, 118.0f * S, BarW, 18.0f * S);
	DrawRect(FLinearColor(0.20f, 0.72f, 0.32f), 46.0f * S, 118.0f * S, BarW * HealthFraction, 18.0f * S);
	CenteredText(FString::Printf(TEXT("%d / %d"), Controller->GetHealth(), Controller->GetMaxHealth()),
		46.0f * S + BarW * 0.5f, 116.0f * S, Ink, 1.0f * S);

	// Quest tracker, top right.
	const float TrackerW = 470.0f * S;
	Panel(W - TrackerW - 24.0f * S, 24.0f * S, TrackerW, 108.0f * S, PanelFill);
	Text(TEXT("LANTERN LAW"), W - TrackerW - 2.0f * S, 38.0f * S, Amber, 1.35f * S, UEngine::GetLargeFont());
	Text(Controller->GetQuestTrackerText(), W - TrackerW - 2.0f * S, 84.0f * S, Ink, 1.15f * S);

	// Name labels over Pippa and the lanterns.
	WorldLabel(Controller, EverthawData::PippaLocation() + FVector(0.0, 0.0, 300.0),
		TEXT("Pippa of the Meltwater Compact"), Amber);
	for (int32 Index = 0; Index < EverthawData::LanternCount(); ++Index)
	{
		WorldLabel(Controller,
			EverthawData::LanternLocation(Index) + FVector(0.0, 0.0, 540.0),
			Controller->IsLanternLit(Index)
				? FString::Printf(TEXT("%s (lit)"), EverthawData::LanternName(Index))
				: FString(EverthawData::LanternName(Index)),
			Controller->IsLanternLit(Index) ? Amber : Teal);
	}

	// Interaction prompt and transient messages.
	const FString Prompt = Controller->GetInteractionPrompt();
	if (!Prompt.IsEmpty() && Controller->GetScreen() == EEverthawScreen::Playing)
	{
		Panel(W * 0.5f - 340.0f * S, H * 0.76f, 680.0f * S, 52.0f * S, PanelFill);
		CenteredText(Prompt, W * 0.5f, H * 0.76f + 12.0f * S, Amber, 1.3f * S);
	}
	if (Controller->IsToastVisible())
	{
		CenteredText(Controller->GetToast(), W * 0.5f, H * 0.18f, Amber, 1.45f * S, UEngine::GetLargeFont());
	}

	CenteredText(TEXT("WASD move    Mouse / Arrows camera    Shift sprint    Space jump    E interact    P pause"),
		W * 0.5f, H - 38.0f * S, Dim, 1.05f * S);
}

void AEverthawHUD::DrawDialogue(const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);
	const TArray<FString>& Lines = Controller->GetDialogueLines();
	const float PanelW = FMath::Min(W * 0.78f, 1150.0f * S);
	const float PanelH = (120.0f + Lines.Num() * 38.0f) * S;
	const float X = W * 0.5f - PanelW * 0.5f;
	const float Y = H - PanelH - 70.0f * S;

	Panel(X, Y, PanelW, PanelH, PanelFill);
	Text(Controller->GetDialogueSpeaker(), X + 34.0f * S, Y + 22.0f * S,
		Amber, 1.6f * S, UEngine::GetLargeFont());
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		Text(Lines[Index], X + 34.0f * S, Y + (78.0f + Index * 38.0f) * S, Ink, 1.3f * S);
	}
	Text(TEXT("E - continue"), X + PanelW - 190.0f * S, Y + PanelH - 38.0f * S, Teal, 1.1f * S);
}

void AEverthawHUD::DrawPaused(const AEverthawPlayerController* Controller, float W, float H)
{
	const float S = UiScale(H);
	DrawRect(FLinearColor(0.008f, 0.04f, 0.06f, 0.72f), 0.0f, 0.0f, W, H);
	Panel(W * 0.5f - 330.0f * S, H * 0.20f, 660.0f * S, 470.0f * S, PanelFill);
	CenteredText(TEXT("PAUSED"), W * 0.5f, H * 0.20f + 36.0f * S, Ink, 2.4f * S, UEngine::GetLargeFont());
	CenteredText(FString::Printf(TEXT("%s  -  %s"),
		EverthawData::GetNamePreset(Controller->GetNameIndex()),
		EverthawData::GetClass(Controller->GetClassIndex()).Name),
		W * 0.5f, H * 0.20f + 122.0f * S, Dim, 1.15f * S);

	const TArray<FString> Items = Controller->GetPauseMenuItems();
	MenuItems(Items, Controller->GetMenuIndex(), W * 0.5f, H * 0.20f + 185.0f * S, 56.0f * S);
	CenteredText(TEXT("Up / Down  choose      Enter  confirm      P  resume"),
		W * 0.5f, H * 0.20f + 520.0f * S, Dim, 1.05f * S);
}
