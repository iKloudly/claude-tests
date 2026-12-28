#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "NLHud.generated.h"

class ANLGame;
struct FCompositeFont;

/** Draws everything on screen: menus, map, objectives and subtitles. Sizes are for a 1080 line screen. */
UCLASS()
class ANLHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	static int32 WordsDrawn, WordsLost; // Lets the self-test notice text that did not appear

private:
	enum class EAlign { Left, Centre, Right };
	float Words(const FString& S, float X, float Y, float Size, FLinearColor C, EAlign A = EAlign::Left, bool bTitle = false, bool bShadow = true);
	FVector2D Measure(const FString& S, float Size, bool bTitle = false) const;
	TArray<FString> Wrap(const FString& S, float Size, float Width) const;
	void Panel(float X, float Y, float W, float H, FLinearColor C);
	void Bar(float X, float Y, float W, float H, float Part, FLinearColor C);
	void Disc(float X, float Y, float R, FLinearColor C, float From = 0, float To = 360);
	void Paw(float X, float Y, float R, FLinearColor C);

	void DrawPlay();
	void DrawMarker();
	void DrawMap(float X, float Y, float W, float H, FVector2D Centre, float Scale, bool bBig);
	void DrawMenu();
	void DrawScene();
	void DrawNames();

	const struct FSlateFontInfo Font(float Size, bool bTitle, bool bKorean) const;

	ANLGame* Game = nullptr;
	float S = 1, W = 1920, H = 1080; // Pixels per unit, and the screen in units
	TSharedPtr<const FCompositeFont> Title, TitleKo, PlainKo;
	UPROPERTY() TObjectPtr<class UFont> Carrier;
	float GoalWidth = 420, GoalHeight = 0;
};
