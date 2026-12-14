#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Math/Color.h"
#include "EverthawHUD.generated.h"

class AEverthawPlayerController;
class UFont;

// Every screen in the slice, drawn with AHUD Canvas primitives and the
// engine's built-in fonts: boot, title, how to play, character creation,
// loading, in-world HUD, dialogue, and pause. No UMG, no widget assets,
// no textures, no font files - so the UI cannot fail to cook or load.
UCLASS(Blueprintable)
class AEverthawHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	// Small drawing vocabulary. Coordinates are pixels, origin top-left.
	void Text(const FString& String, float X, float Y,
		const FLinearColor& Color, float Scale = 1.0f, UFont* Font = nullptr);
	void CenteredText(const FString& String, float CenterX, float Y,
		const FLinearColor& Color, float Scale = 1.0f, UFont* Font = nullptr);
	void Panel(float X, float Y, float Width, float Height, const FLinearColor& Fill);
	void Backdrop(float Width, float Height);
	void MenuItems(const TArray<FString>& Items, int32 Selected,
		float CenterX, float StartY, float LineHeight);
	void WorldLabel(const AEverthawPlayerController* Controller,
		const FVector& Location, const FString& String, const FLinearColor& Color);

	void DrawBoot(const AEverthawPlayerController* Controller, float W, float H);
	void DrawTitle(const AEverthawPlayerController* Controller, float W, float H);
	void DrawHowToPlay(float W, float H);
	void DrawCreateCharacter(const AEverthawPlayerController* Controller, float W, float H);
	void DrawLoading(const AEverthawPlayerController* Controller, float W, float H);
	void DrawPlaying(const AEverthawPlayerController* Controller, float W, float H);
	void DrawDialogue(const AEverthawPlayerController* Controller, float W, float H);
	void DrawPaused(const AEverthawPlayerController* Controller, float W, float H);
	void DrawOverlay(const AEverthawPlayerController* Controller, float W, float H);
	void DrawWaitingRoom(const AEverthawPlayerController* Controller, float W, float H);
	void DrawFinalChoice(const AEverthawPlayerController* Controller, float W, float H);
	void DrawEnding(const AEverthawPlayerController* Controller, float W, float H);
	void DrawLines(const TArray<FString>& Lines, float X, float Y, float S, float LineHeight = 36.0f);
};
