#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Look.h"
#include "NLHud.generated.h"

class ANLGame;
class UTexture2D;
enum class EScreen : uint8;
struct FCompositeFont;
struct FMenuItem;

/** Draws everything on screen: menus, map, objectives and subtitles. Sizes are for a 1080 line screen. */
UCLASS()
class ANLHud : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	static int32 WordsDrawn, WordsLost, WordsCut; // Lets the self-test notice text that did not appear, or ran off the screen

private:
	enum class EAlign { Left, Centre, Right };
	struct FKeyHint { FString Key, What; };
	/** Something that is on screen only while it matters. */
	struct FShow { float A = 0, Hold = 0; };

	// The paint box, in NLPaint.cpp
	void LoadLook();
	UTexture2D* Upload(TArray<FColor> Pixels, int32 PW, int32 PH);
	UTexture2D* Load(const FString& File);
	void PaintMap();
	/** With Most, the text shrinks to fit that width. */
	float Words(const FString& T, float X, float Y, float Size, FLinearColor C, EAlign A = EAlign::Left, bool bTitle = false, bool bShadow = true, float Most = 0);
	/** A headline with a thick dark edge, like a sticker. */
	void Sticker(const FString& T, float X, float Y, float Size, FLinearColor C, EAlign A, float Edge);
	/** Words in which the names of keys are drawn as keys. Returns the width. */
	float Keyed(const FString& T, float X, float Y, float Size, FLinearColor C, EAlign A = EAlign::Left, bool bShadow = true, bool bDraw = true);
	float KeyCap(const FString& Name, float X, float Y, float Size, bool bDraw = true);
	/** A row of keys and what they do. */
	float Hints(const TArray<FKeyHint>& L, float X, float Y, EAlign A, float Size = 20);
	int32 Block(const FString& T, float X, float Y, float Size, float Width, FLinearColor C, EAlign A = EAlign::Left, bool bShadow = false, float Lead = 1.36f);
	FVector2D Measure(const FString& T, float Size, bool bTitle = false) const;
	TArray<FString> Wrap(const FString& T, float Size, float Width) const;
	void Panel(float X, float Y, float W, float H, FLinearColor C);
	void Cell(EIcon I, float X, float Y, float W, float H, FLinearColor C, FVector2D From = FVector2D::ZeroVector, FVector2D To = FVector2D::UnitVector);
	void Icon(EIcon I, float X, float Y, float Size, FLinearColor C);
	void Nine(EIcon I, float X, float Y, float W, float H, float R, FLinearColor C);
	void Round(float X, float Y, float Wide, float High, float R, FLinearColor C) { Nine(EIcon::Disc, X, Y, Wide, High, R, C); }
	void Outline(float X, float Y, float Wide, float High, float R, FLinearColor C) { Nine(EIcon::Ring, X, Y, Wide, High, R, C); }
	void Shade(float X, float Y, float W, float H, float Soft, float A);
	/** Dark glass for things over the game, and paper for things to read. */
	void Glass(float X, float Y, float W, float H, float R = 20, float A = .78f);
	void Sheet(float X, float Y, float W, float H, float R = 26, FLinearColor C = Hue::Paper);
	void Bar(float X, float Y, float W, float H, float Part, FLinearColor C, FLinearColor Back = Hue::Of(0x000000, .38f));
	void Disc(float X, float Y, float R, FLinearColor C);
	void Arc(float X, float Y, float R, float Thick, float From, float To, FLinearColor C);
	/** A picture cut to a circle. Uv is the middle of the circle in the picture and how far it reaches. */
	void Porthole(UTexture2D* T, float X, float Y, float R, FVector2D Uv, FVector2D Reach, FLinearColor C);
	void Picture(UTexture2D* T, float X, float Y, float W, float H, FLinearColor C = FLinearColor::White);
	/** The face of somebody in the story, in a ring of their own colour. */
	void Avatar(const FString& Name, float X, float Y, float R);
	static FLinearColor ColourOf(const FString& Name);
	void Paws(float X, float Y, float R, FLinearColor C) { Icon(EIcon::Paw, X, Y, R * 2.1f, C); }
	float Show(FShow& F, bool bNow, float Stay);

	void DrawPlay();
	void DrawVitals();
	void DrawPurse();
	void DrawGoal();
	void DrawHints(float Y);
	void DrawPrompt(const FString& T);
	void DrawCar();
	void DrawLock();
	void DrawMarker();
	void Pointer(FVector At, FLinearColor C, EIcon I, FLinearColor On);
	void DrawBanner();
	void DrawMap(float X, float Y, float W, float H, FVector2D Centre, float Scale, bool bBig);
	void DrawScene();
	void DrawLog();
	void DrawNames();
	void DrawRadio();
	void DrawFishing();
	void DrawArcade();

	// Menus, in NLMenu.cpp
	void DrawMenu();
	void DrawTitle();
	void DrawSlots();
	void DrawWholeMap();
	void DrawEnding();
	void DrawChoice();
	void DrawCard(float X, float Y, float W);
	void DrawKeeper(float X, float Y, float W);
	void DrawGood(const FMenuItem& M, float X, float Y, float Size);
	void DrawAlbum();
	void DrawKindnesses();
	void DrawStopMap(float X, float Y, float MW);
	void DrawCatCard();
	void DrawProgress(float X, float Y, float W);
	void DrawHelp(float X, float Y, float W);
	void Heading(const FString& T, EIcon I, const FString& Under = FString());
	void Rows(float X, float Y, float W, float Step, float Size, int32 From = 0);
	void Money(float X, float Y, EAlign A);

	const struct FSlateFontInfo Font(float Size, bool bTitle) const;

	ANLGame* Game = nullptr;
	float S = 1, W = 1920, H = 1080; // Pixels per unit, and the screen in units
	float Alpha = 1, Dt = 0, Age = 0; // Fades whatever is drawn next, seconds since the last frame, and since this screen opened
	FVector2D Shift = FVector2D::ZeroVector; // Moves whatever is drawn next
	double LastTime = 0;
	EScreen Was = EScreen(0);
	float PickY = -1, PickWas = 0;
	int32 FirstRow = 0; // Of a list too long for the screen
	TSet<FString> Caps; // How the keys are called just now
	FShow Vital, Purse, Busy, Air;
	float SeenHealth = 0, SeenMoney = 0, GoalAge = 0, PawAge = 9;
	int32 SeenPaws = 0, SeenLine = -1, SeenLives = 0;
	float LineAge = 0;
	mutable TMap<uint64, TArray<FString>> Broken; // Texts already broken into lines
	FString SeenGoal;
	TSharedPtr<const FCompositeFont> Title, Plain;
	UPROPERTY() TObjectPtr<class UFont> Carrier;
	UPROPERTY() TObjectPtr<UTexture2D> Shapes;
	UPROPERTY() TObjectPtr<UTexture2D> Chart;
	UPROPERTY() TObjectPtr<UTexture2D> Wares; // Pictures of things to buy, eight to a row
	UPROPERTY() TMap<FString, TObjectPtr<UTexture2D>> Faces;
	UPROPERTY() TArray<TObjectPtr<class UNLSave>> Peeked; // The three slots, read once when the screen opens
	float StatShown[6] = { 0, 0, 0, 0, 0, 0 };
};
