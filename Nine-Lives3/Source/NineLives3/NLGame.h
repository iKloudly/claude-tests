#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SaveGame.h"
#include "Look.h"
#include "NLGame.generated.h"

class AFolk;
namespace Chatter { struct FSaid; }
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
	UPROPERTY() int32 Pets = 0; // How often Munji and Leo have been petted
	UPROPERTY() float Hour = 16.8f;
	UPROPERTY() float Played = 0;
	UPROPERTY() float RaceBest = 0;
	UPROPERTY() float RoofBest = 0;
	UPROPERTY() bool bLoud = false;
	UPROPERTY() bool bOwnsCar = false;
	UPROPERTY() int32 Paint = 0; // See CarPaints
	UPROPERTY() int32 Engine = 0;
	UPROPERTY() int32 Armour = 0;
	UPROPERTY() TArray<FString> Closet; // Clothes bought, by the names of their models
	UPROPERTY() TArray<FString> Worn; // On the head, the eyes and the neck
	UPROPERTY() TArray<FString> Roof; // Furniture on the roof, by the names of its models
	UPROPERTY() TMap<FString, int32> Caught; // Fish, and how many of each
	UPROPERTY() TMap<FString, int32> Bag; // Fish not yet sold or given away
	UPROPERTY() TMap<FString, FString> Album; // Pages of the travel album, and the photo on each
	UPROPERTY() int32 ArcadeBest = 0;
	UPROPERTY() bool bLent = false; // Five dollars, to a stranger with an interview
	UPROPERTY() TArray<int32> Ammo;
	UPROPERTY() TArray<bool> Has;
	UPROPERTY() TArray<FString> Quests; // Side quests finished
	UPROPERTY() TMap<FString, int32> Friends; // How often each neighbour has been talked to
	UPROPERTY() FString Tracked; // The side quest that the marker follows, or empty for the story
	UPROPERTY() TMap<FString, int32> Items; // The bag: food, presents and finds, by name. Use Count, Give and Take
	UPROPERTY() TMap<FString, int32> Kindness; // Small good deeds, and how far each has come
	UPROPERTY() TArray<FString> Upgrades; // Bought from the smith
	UPROPERTY() TArray<FString> Stops; // Bus stops found
	UPROPERTY() TArray<FString> Records; // Bought at the music stall
	UPROPERTY() int32 Day = 0; // Midnights that have passed
	UPROPERTY() FString Playing; // On the record player on the roof. Empty for the usual one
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
	UPROPERTY() bool bBlur = true;
	UPROPERTY() bool bAction = true; // Slow-motion close-ups
	UPROPERTY() bool bGentle = false; // Fights hurt less and timers run longer
	UPROPERTY() bool bCalm = false; // No bright flashes
	UPROPERTY() int32 DriveStyle = 0; // 0 easy, 1 normal, 2 sporty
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
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;
};

enum class EScreen : uint8 { Title, Slots, Cats, Play, Pause, Settings, Keys, Map, Quests, Shop, Cafe, Garage, Wardrobe, Photo, Album, Roof, Arcade, Choice, Ending, Smith, Music, Furniture, Night, Bag, Stops };

struct FMenuItem
{
	FString Label, Value;
	TFunction<void()> Act;
	TFunction<void(int32)> Nudge;
	bool bOn = true;
	FBox2D Area = FBox2D(ForceInit); // Filled in by the HUD so the mouse can find it
	EIcon Icon = EIcon::None;
	FString Help, Face; // Said beside the list, and by whom
	float Part = -1; // 0 to 1 draws a slider
	int32 Switch = -1; // 0 or 1 draws a switch
	FLinearColor Swatch = FLinearColor(0, 0, 0, 0);
	// Goods have a card: a picture, how long it lasts, where it goes, how many you own and what the two keys do
	FString Lasts, Goes, Do1, Do2;
	TFunction<void()> Act2;
	FBox2D Area1 = FBox2D(ForceInit), Area2 = FBox2D(ForceInit);
	int32 Pic = -1, Price = -1, Own = -1;
	bool bDim = false; // Cannot be had just now, but can still be read about
	TArray<FString> Try; // Clothes to try on while it is picked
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
	EIcon Icon = EIcon::Paw;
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
	/** What is in the bag. */
	int32 Count(const FString& Item) const { const int32* N = Save ? Save->Items.Find(Item) : nullptr; return N ? *N : 0; }
	void Give(const FString& Item, int32 Number = 1);
	bool Take(const FString& Item, int32 Number = 1);
	void Pop(const FString& Text);
	void Banner(const FString& Title, const FString& Line, bool bGood = true);
	void FadeIn(float Seconds) { Fade = FadeLength = Seconds; }
	void PlayerDown();
	bool OfferUse(FString& Prompt);
	void Use();
	/** A timed run through gates, by car or on foot. */
	void StartRun(const FString& Name, const TArray<FVector>& Gates, float Seconds, bool bCar, float Reach, TFunction<void(bool, float)> Then);
	bool InRun() const { return RunGates.Num() > 0; }
	/** How far away the nearest golden sardine still is. */
	float FishNear() const;

	UPROPERTY() TObjectPtr<APlayerCat> Cat;
	UPROPERTY() TObjectPtr<ACity> City;
	UPROPERTY() TObjectPtr<ATown> Town;
	UPROPERTY() TObjectPtr<ANLStory> Story;
	UPROPERTY() TObjectPtr<UNLSave> Save;
	UPROPERTY() TObjectPtr<UNLPrefs> Prefs;
	UPROPERTY() TObjectPtr<ACameraActor> Eye;
	UPROPERTY() TObjectPtr<class UPointLightComponent> EyeLight; // Faces need light in night scenes
	UPROPERTY() TObjectPtr<class UPointLightComponent> EdgeLight; // Behind the speaker, so that the fur stands out from the street

	EScreen Screen = EScreen::Title, Before = EScreen::Title;
	TArray<FMenuItem> Items;
	int32 Pick = 0, PickedCat = 0, PickedSlot = 0, Capture = -1;
	FString ChoiceTitle, ChoiceText;
	TArray<FSpot> Spots;
	FVector2D Mouse = FVector2D::ZeroVector;
	FString PopText, BannerTitle, BannerLine;
	float Dip = 0; // Darkness between two pictures of the title
	float PopTime = 0, BannerTime = 0, Fade = 0, FadeLength = 1, MoneyShown = 0, HelpTime = 0;
	bool bBannerGood = true;
	TArray<FVector> RunGates;
	int32 RunAt = 0;
	float RunLeft = 0, RunTotal = 0;
	FString RunName;
	TArray<FString> RunSaid; // What a passenger says at each stop
	bool bScripted = false;
	int32 Shutter = 0; // Frames left with nothing drawn over the picture
	FString PhotoFile;
	int32 PhotoStyle = 0; // Colour style, see ACity::SetStyle
	bool bPhotoBare = false; // The key list is out of the picture

	TWeakObjectPtr<AFolk> Thief; // A purse thief on the run, marked by the HUD
	// Small talk and things to use, in Chatter.cpp
	struct FThing
	{
		FString Kind;
		FVector At = FVector::ZeroVector, Root = FVector::ZeroVector; // The middle of it, and where its model was put
		FVector Front = FVector::ZeroVector; // Only from this side, if that matters
		float Reach = 120;
		TWeakObjectPtr<class UInstancedStaticMeshComponent> Set; // One of many, or
		TWeakObjectPtr<AActor> Loose; // something that rolls about
		double Ready = 0; // When it is worth another look
		int32 Uses = 0;
	};
	TArray<FThing> Things;
	/** The page of small kindnesses in the album. The line is only true for one that has been found. */
	struct FKindness { FString Title, Line; bool bFound = false, bRepaid = false; };
	TArray<FKindness> Kindnesses() const;
	class UTexture2D* AlbumPhoto(const FString& Page);
	// Shops, the bag, parcels and buses, in Shops.cpp
	bool HasCards() const;
	/** Plays one of NLSound's Records while a menu is open. Empty for what would play anyway. */
	void PlayRecord(const FString& Id);
	void NextStation();
	void Eat(const FString& Id);
	bool Has(const TCHAR* Upgrade) const { return Save->Upgrades.Contains(Upgrade); }
	FString Keeper, Remark; // Who minds this shop, and what they have to say
	float RemarkAge = 0, SaveShown = 0, RecapTime = 0;
	FString Recap[2]; // Where the story was, after loading
	struct FStop { FString Name; FVector At; float Yaw; };
	TArray<FStop> BusStops;
	int32 StopAt = -1; // The stop the player is standing at
	// Fishing, for the HUD
	int32 FishState = 0; // 1 waiting, 2 a bite, 3 on the line
	float Pull = .5f, Swim = .5f, Reeled = 0;
	float PullReach() const { return Prefs->bGentle ? .20f : .14f; }
	// The cabinet, for the HUD. Places run from 0 to 1 across its screen
	struct FDrop { float X, Y, Speed; int32 Kind; }; // A sardine, a golden one or a cucumber
	TArray<FDrop> Drops;
	float ArcadeX = .5f, ArcadeTime = 0, ArcadeHurt = 0;
	int32 ArcadeScore = 0, ArcadeLives = 3;
	bool bArcadeOver = false, bArcadeBest = false;

private:
	// In Shops.cpp
	void StockShop();
	void Pay(int32 Cost, TFunction<void()> Give);
	void Say(int32 Kind);
	void AddShops();
	void FurnishRoom();
	void TickShops(float Dt);
	void StartParcels();
	int32 Today() const { return Save->Day; } // For whatever changes daily
	UPROPERTY() TArray<TObjectPtr<AActor>> Stands;
	UPROPERTY() TArray<TObjectPtr<AFolk>> Keepers;
	UPROPERTY() TArray<TObjectPtr<AActor>> RoomThings;
	UPROPERTY() TObjectPtr<class AStaticMeshActor> Parcel;
	TArray<int32> Parcels; // What is special about each one still to deliver
	TArray<TWeakObjectPtr<AFolk>> Takers;
	int32 ParcelAt = 0, Tips = 0, GumDay = -1;
	float Listening = 0; // Seconds left of trying a record
	float ParcelTime = 0, ParcelLimit = 0, FallSpeed = 0;
	bool bParcelFine = true;
	// In Chatter.cpp
	TSet<FString> Moment(const AFolk* F) const;
	const Chatter::FSaid* Fresh(const TArray<Chatter::FSaid>& All, const FString& Who, TSet<FString> Now, const FString& Only, float RareOdds);
	AFolk* Resident() const;
	void Greet(AFolk* F);
	void Answer(AFolk* F);
	void FindThings();
	int32 ThingNear() const;
	FString ThingPrompt(int32 Index) const;
	void UseThing(int32 Index);
	void TickChatter(float Dt);
	void ForgetChatter();
	TSet<const Chatter::FSaid*> Heard;
	const Chatter::FSaid* LastSaid = nullptr;
	TWeakObjectPtr<AFolk> Answering;
	TMap<FName, double> Deeds; // What the town has seen the player do, and when
	int32 DeedSums[3] = { -1, -1, -1 }, Rummaged = 0;
	float TalkWait = 0, LastHour = -1, Resting = -1; // Resting on a bench for so many seconds
	double ThingWait = 0;
	FVector RestAt = FVector::ZeroVector;
	FVector RecordAt = FVector::ZeroVector; // The player that is on, unless it is the one on the roof
	UPROPERTY() TObjectPtr<class AStaticMeshActor> Telescope;
	// In Pastimes.cpp
	FVector OnRoof(float In, float Side) const;
	void Furnish();
	void AddRoofSpots();
	void UseRoof(const FString& Mesh);
	void TickRoof();
	void StartFishing();
	void StopFishing();
	void TickFishing(float Dt);
	void StartArcade();
	void TickEvents(float Dt);
	bool FillAlbum(const FString& File);
	void SellCatch();
	UPROPERTY() TMap<FString, TObjectPtr<class UTexture2D>> Prints;
	void StartEvent(int32 Kind);
	void EndEvent();
	void AnswerEvent();
	AFolk* PocketTarget() const;
	void PickPocket(AFolk* F);
	void TickArcade(float Dt);
	UPROPERTY() TArray<TObjectPtr<AActor>> RoofThings;
	UPROPERTY() TObjectPtr<class UPointLightComponent> RoofLight;
	UPROPERTY() TObjectPtr<class AStaticMeshActor> Float;
	UPROPERTY() TObjectPtr<class AStaticMeshActor> Rod;
	float RoofZ = 0, FishAge = 0, FishWait = 0, PullSpeed = 0, SwimTo = .5f, DropWait = 0;
	int32 Hooked = 0, EventKind = 0, LastEvent = 0;
	float EventWait = 75, EventTime = 0;
	TWeakObjectPtr<AFolk> Victim, Racer; // Munji, on her way to the fountain
	bool bRecord = false;
	void BuildMenu();
	void TickMenu();
	void DressMenu();
	void TickTitle(float Dt);
	bool bAtTitle = false; // No save has been opened since the title
	bool OnTitle() const { return bAtTitle && Screen != EScreen::Play && Screen != EScreen::Cats; }
	float TitleTime = 0, MenuBlur = 0;
	void TickPhoto(float Dt);
	FRotator PhotoLook = FRotator::ZeroRotator;
	float PhotoZoom = 74;
	// In Music.cpp
	void TickMusic(float DeltaSeconds);
	bool Within(const TCHAR* Name) const;
	FString PieceHere();
	FString PieceWanted(double Now, bool& bSoon);
	void Blend(const FString& Name, float Volume, float Seconds, float DeltaSeconds, double From = 0);
	struct FBlend { float Now = 0, Volume = 0; double Began = 0; };
	struct FTape
	{
		FString Piece, Wanted, Asked, Quarter, Danger, Preview;
		TMap<FString, FBlend> Blends;
		TMap<FString, double> Left; // How far each piece had come
		double PieceAt = 0, PieceFrom = 0, WantedAt = 0, AskedAt = 0, LastInto = 0, DangerEnds = 0, NextLookUp = 0, NextGull = 0;
		float Duck = 1, FadeOut = 1.6f;
		int32 Station = 0;
		bool bCovered = false;
	} Tape;
	void TickSardines(float DeltaSeconds);
	void TickRun(float DeltaSeconds);
	void TickPraise(float Dt);
	float PraiseTime = 8;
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
	void TickQuestTest();
	void StopTest();
	// The -NLPlay test, in PlayTest.cpp
	void WritePlayTest();
	void WriteMenuTour(); // -NLMenus, in Tours.cpp
	void WriteFightTest(); // Bodies, the car seat and fights, in FightTest.cpp
	void WriteSoundTest(); // Voices, music and the car radio, in SoundTest.cpp
	void WriteTalkTest(); // Residents, things to use and the kindnesses, in TalkTest.cpp
	TWeakObjectPtr<AFolk> Sitter2; // Who is being talked to
	TSet<FString> Said;
	TWeakObjectPtr<class ACar> Sitting; // The car in the seat pictures
	TWeakObjectPtr<class AFolk> Rival; // Who the fight steps hit
	int32 Hurts = 0;
	float WasHealth = 0;
	double StripTime = 0;
	bool bRealFight = false; // Blows count, as in the real game
	void WriteFaces(); // -NLFaces, too
	TWeakObjectPtr<class AAnimal> Sitter; // Who is having their portrait taken
	void TickPlayTest(float Dt);
	void Press(const FKey& K, bool bDown);
	void Tap(const FKey& K);
	void Axis(const FKey& K, float V);
	void WalkTo(FVector To);
	void DriveTo(FVector To, float Dt);
	// The story player, in StoryBot.cpp
	void TickStoryBot(float Dt);
	static constexpr int32 GridW = 429, GridH = 378;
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
	UPROPERTY() TObjectPtr<class AStaticMeshActor> Stall; // Mochi's clothes rack
	UPROPERTY() TObjectPtr<AActor> GateMark;
	TFunction<void(int32)> ChoiceThen;
	TFunction<void(bool, float)> RunThen;
	float RunLimit = 0, FishTime = 0;
	bool bRunCar = false, bLostCar = false;
	float RunReach = 300;

	int32 LinesSeen = 0, LinesHidden = 0;
	bool bLineShot = false;
	bool bTest = false, bTour = false, bStoryTest = false, bTownTest = false, bQuestTest = false, bShot = false, bSawClimb = false, bDid = false, bRam = false;
	bool bTourWarm = false;
	int32 Stage = 0, Failures = 0, Frames = 0, LastStep = -1, LastMission = -1, StepsSeen = 0;
	float StageTime = 0, Peak = 0;
	double FrameSum = 0, Real = 0;
	FVector Mark = FVector::ZeroVector;
	TMap<FString, FVector> Marks;
};
