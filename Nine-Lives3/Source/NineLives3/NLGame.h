#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "NLGame.generated.h"

class ACameraActor;
class ACity;
class ANLStory;
class APlayerCat;
class ATown;
class UAudioComponent;

/** One save slot. */
UCLASS()
class UNLSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() int32 CatIndex = 0;
	UPROPERTY() int32 Money = 40;
	UPROPERTY() int32 Lives = 9;
	UPROPERTY() int32 Mission = 0; // Missions finished
	UPROPERTY() int32 Ending = 0; // 1 shared the deed, 2 kept it
	UPROPERTY() int32 Sardines = 0; // One bit each
	UPROPERTY() int32 Damage = 0;
	UPROPERTY() int32 Defeated = 0;
	UPROPERTY() int32 Deliveries = 0;
	UPROPERTY() float Hour = 16.8f;
	UPROPERTY() float Played = 0;
	UPROPERTY() float RaceBest = 0;
	UPROPERTY() float RoofBest = 0;
	UPROPERTY() bool bLoud = false;
	UPROPERTY() bool bOwnsCar = false;
	UPROPERTY() TArray<int32> Ammo;
	UPROPERTY() TArray<bool> Has;
};

/** Settings, shared by every slot. */
UCLASS()
class UNLPrefs : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() float Look = 1;
	UPROPERTY() float Effects = .8f;
	UPROPERTY() float Music = .55f;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bShake = true;
	UPROPERTY() int32 Quality = 2;
	UPROPERTY() bool bFullscreen = true;
	UPROPERTY() bool bHints = false; // The list of controls stays on screen
	UPROPERTY() int32 Tongue = 0; // See ETongue
	UPROPERTY() TMap<FName, FName> Keys;
};

/** Keeps reading keys while the game is paused, so menus work. */
UCLASS()
class ANLController : public APlayerController
{
	GENERATED_BODY()

public:
	ANLController() { bShouldPerformFullTickWhenPaused = true; }
};

enum class EScreen : uint8 { Title, Slots, Cats, Play, Pause, Settings, Keys, Map, Shop, Choice, Ending };

struct FMenuItem
{
	FString Label, Value;
	TFunction<void()> Act;
	TFunction<void(int32)> Nudge;
	bool bOn = true;
	FBox2D Area = FBox2D(ForceInit); // Filled in by the HUD so the mouse can find it
};

/** Somewhere the player can press the Use key. */
struct FSpot
{
	FVector At;
	float Reach;
	FString Prompt, Letter;
	FLinearColor Colour;
	TFunction<void()> Do;
	TFunction<bool()> Shown;
};

/** Builds the world, then runs the menus, saving and the parts of play that are not the story. */
UCLASS()
class ANLGame : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANLGame();
	static ANLGame* Get(const UObject* World);
	bool ShowsHints() const;
	void ToggleHints();
	bool IsScripted() const { return bScripted; }
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Open(EScreen S);
	void Choose(const FString& Title, const FString& Text, const FString& A, const FString& B, TFunction<void(int32)> Then);
	void NewGame(int32 Slot, int32 Cat);
	void LoadGame(int32 Slot);
	void SaveGame();
	static UNLSave* Peek(int32 Slot);
	void Earn(int32 Dollars);
	void Pop(const FString& Text);
	void Banner(const FString& Title, const FString& Line, bool bGood = true);
	void FadeIn(float Seconds) { Fade = FadeLength = Seconds; }
	void PlayerDown();
	bool OfferUse(FString& Prompt);
	void Use();
	/** A timed run through gates, by car or on foot. */
	void StartRun(const FString& Name, const TArray<FVector>& Gates, float Seconds, bool bCar, float Reach, TFunction<void(bool, float)> Then);
	bool InRun() const { return RunGates.Num() > 0; }

	UPROPERTY() TObjectPtr<APlayerCat> Cat;
	UPROPERTY() TObjectPtr<ACity> City;
	UPROPERTY() TObjectPtr<ATown> Town;
	UPROPERTY() TObjectPtr<ANLStory> Story;
	UPROPERTY() TObjectPtr<UNLSave> Save;
	UPROPERTY() TObjectPtr<UNLPrefs> Prefs;
	UPROPERTY() TObjectPtr<ACameraActor> Eye;
	UPROPERTY() TObjectPtr<class UPointLightComponent> EyeLight; // Faces need light in night scenes

	EScreen Screen = EScreen::Title, Before = EScreen::Title;
	TArray<FMenuItem> Items;
	int32 Pick = 0, PickedCat = 0, PickedSlot = 0, Capture = -1;
	FString ChoiceTitle, ChoiceText;
	TArray<FSpot> Spots;
	FVector2D Mouse = FVector2D::ZeroVector;
	FString PopText, BannerTitle, BannerLine;
	float PopTime = 0, BannerTime = 0, Fade = 0, FadeLength = 1, MoneyShown = 0, HelpTime = 0;
	bool bBannerGood = true;
	TArray<FVector> RunGates;
	int32 RunAt = 0;
	float RunLeft = 0, RunTotal = 0;
	FString RunName;
	bool bScripted = false;

private:
	void BuildMenu();
	void TickMenu();
	void TickMusic(float DeltaSeconds);
	void TickSardines(float DeltaSeconds);
	void TickRun(float DeltaSeconds);
	void AddSpots();
	void ApplyPrefs(bool bVideo);
	void StorePrefs();
	void Begin();
	void Check(bool bPass, const FString& What);
	void Shot(const FString& Name, bool bHud = true);
	void TickTest();
	void TickTour();
	void TickStoryTest();
	void TickTownTest();
	void StopTest();
	// The -NLPlay test, in PlayTest.cpp
	void WritePlayTest();
	void TickPlayTest(float Dt);
	void Press(const FKey& K, bool bDown);
	void Tap(const FKey& K);
	void Axis(const FKey& K, float V);
	void WalkTo(FVector To);
	void DriveTo(FVector To, float Dt);
	// The story player, in StoryBot.cpp
	void TickStoryBot(float Dt);
	static constexpr int32 GridW = 401, GridH = 356;
	TArray<float> Ground;
	int32 GroundStep = -2;
	bool bNoWay = false;
	void MapGround();
	FVector Square(int32 K) const;
	int32 SquareAt(FVector P) const;
	bool StepOk(int32 A, int32 B) const;
	TWeakObjectPtr<class AProp> Target;
	TSet<TWeakObjectPtr<class AProp>> Skip;
	float TargetTime = 0;
	void PlanRoute(FVector To);
	bool MoveTo(FVector To, float Reach, float Dt);
	bool FightNear(float Range, float Dt, bool bAnyMind);
	bool Drive(FVector To, float Reach, float Dt);
	void Escape(float Dt);
	void Smash(FVector Around, bool bShoot, float Dt);
	FVector BotGoal = FVector::ZeroVector, BotFrom = FVector::ZeroVector, BotWas = FVector::ZeroVector, Hide = FVector::ZeroVector;
	float BotWasTime = 0, Detour = 0, DetourTurn = 1, ClickTime = 0, BotStepTime = 0, BotPlant = 0;
	int32 Snags = 0, Falls = 0, BotStep = -1;
	bool bWasOut = false;
	struct FPlayStep
	{
		FString What;
		float Limit;
		TFunction<void()> First;
		TFunction<bool()> Done;
		TFunction<void(float)> Each;
	};
	TArray<FPlayStep> Play;
	TMap<FKey, float> Down;
	bool bStoryBot = false, bPlayTest = false, bRan = false, bRest = false;
	TArray<FVector> BotRoute;
	int32 BotGate = -1;
	float LogTime = 0, Yaw = 0, Stuck = 0, Backing = 0, Swerve = -9, SwerveTurn = -1;

	UPROPERTY() TMap<FString, TObjectPtr<UAudioComponent>> Tracks;
	UPROPERTY() TArray<TObjectPtr<AActor>> Fishes;
	UPROPERTY() TObjectPtr<AActor> GateMark;
	TFunction<void(int32)> ChoiceThen;
	TFunction<void(bool, float)> RunThen;
	float RunLimit = 0, FishTime = 0;
	bool bRunCar = false, bLostCar = false;
	float RunReach = 300;

	int32 LinesSeen = 0, LinesHidden = 0;
	bool bLineShot = false;
	bool bTest = false, bTour = false, bStoryTest = false, bTownTest = false, bShot = false, bSawClimb = false, bDid = false;
	bool bTourWarm = false;
	int32 Stage = 0, Failures = 0, Frames = 0, LastStep = -1, LastMission = -1, StepsSeen = 0;
	float StageTime = 0, Peak = 0;
	double FrameSum = 0, Real = 0;
	FVector Mark = FVector::ZeroVector;
	TMap<FString, FVector> Marks;
};
