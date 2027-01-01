#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story.generated.h"

class ACar;
class AFolk;
class ANLGame;

/** The chapters, in order. A save counts how many are finished. */
namespace Tale
{
	enum : int32 { Landing, Agency, Dogs, Wheels, Party, Rescue, Casing, Heist, Winter, Count };
}

/** One line of a scene. Who is a cast name, "You", or empty for the narrator. */
struct FLine
{
	FString Who, Text;
	FVector From = FVector::ZeroVector, At = FVector::ZeroVector; // Optional camera
};

/** One objective. Everything a mission does is built from these. */
struct FStep
{
	FString Goal;
	TFunction<void()> Begin;
	TFunction<bool()> Done;
	TFunction<FVector()> Where; // The map marker
	TFunction<void()> Cheat; // How the self-test completes this step
	TFunction<void()> Again; // After the player is knocked out
	FString Prompt; // With Hold, the player holds the Use key at the marker
	float Hold = 0, Reach = 160;
	TFunction<int32()> Got; // With Need, the goal shows a count
	int32 Need = 0;
	float Limit = 0; // Seconds before the player has to try again
	TArray<FLine> Radio; // Said over the radio as the step begins
};

struct FMission
{
	FString Title, Line, Giver;
	FVector Start;
	int32 Pay;
	TArray<FStep> Steps;
};

/** A side quest, read from Content/Data/quests.json. */
struct FQuest
{
	FString Id, After; // After names the quest that has to come first
	FMission M;
	bool bMunji = false; // She has a part in it
};

UCLASS()
class ANLStory : public AActor
{
	GENERATED_BODY()

public:
	ANLStory();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(ANLGame* InGame);
	/** Puts everyone where they belong for the number of missions already finished. */
	void Reset();

	void StartMission(int32 Index);
	void Retry();
	void Quit();
	bool InMission() const { return Mission >= 0 || Quest >= 0; } // Or in a side quest
	bool InScene() const { return Lines.Num() > 0; }
	bool NearMusic() const { return bNearMusic; } // Somebody is playing in the street
	void NextLine();
	/** What the player does: finish the line that is appearing, move on, or go back to read one again. */
	void Click();
	void BackLine();
	/** How many letters of this line are on screen. */
	int32 Typed() const;
	bool bLog = false; // Everything said so far lies open
	float LogUp = 0; // How far up it has been scrolled
	void SkipScene();
	void Scene(const TArray<FLine>& L);
	bool Offer(FString& Prompt) const;
	void Use();
	const FStep* Step() const;
	bool Target(FVector& At) const;
	/** Where to find the next mission, when none is running. */
	bool NextStart(FVector& At) const;
	AFolk* Cast(const FString& Name) const;
	FVector Inside(const FString& Place, float In, float Side) const;
	FVector RoofOf(const FString& Place, float In, float Side) const;
	/** Munji and Leo settle down beside the player, if they are free. */
	void Lounge(FVector ForMunji, FVector ForLeo, float Yaw);
	/** They sit on the pier behind the title. */
	void Welcome();

	TArray<FMission> Missions;
	int32 Mission = -1, At = 0;

	// Side quests and neighbours, in Quests.cpp
	const FMission* Current() const;
	bool QuestDone(int32 Index) const;
	bool QuestOpen(int32 Index) const;
	bool Lead(FVector& At) const;
	FString LeadName() const;
	int32 Bond(const FString& Name) const;
	bool CanGive(const AFolk* F) const;
	void Give(AFolk* F);
	/** Small talk with a neighbour, when nothing else is going on. */
	bool OfferChat(FString& Prompt) const;
	void UseChat();
	// Six small kindnesses, in Kindness.cpp
	int32 Stage(const FString& Key) const;
	bool Helped(const FString& Key) const;
	bool IsRepaid(const FString& Key) const;
	bool OfferSoul(FString& Prompt) const;
	void UseSoul();
	/** Somebody bought something from this vending machine. */
	void VoiceCoin(FVector At);
	FString GiveTo; // Whoever was just talked to
	double GiveUntil = 0;
	TArray<FQuest> Quests;
	struct FChat { int32 Level; FString Text; };
	TMap<FString, TArray<FChat>> Chats;
	TMap<FString, int32> ChatAt;
	int32 Quest = -1;

	TArray<FLine> Lines;
	int32 Line = 0;
	float LineTime = 0, HoldTime = 0, StepTime = 0;
	bool bCracking = false;
	int32 Pins = 0;
	float Needle = 0, Notch = 0;
	bool bSpotted = false;
	float ShotScore = 0; // How much of the current scene shot is hidden

	// Munji and Leo, in Buddies.cpp
	/** One of them talks in the player's ear, without stopping play. */
	void Radio(const FString& Who, const FString& Text);
	bool OfferPet(FString& Prompt) const;
	void Pet();
	/** Whether this friend is close by, rather than on the other end of the radio. */
	bool IsHere(const FString& Name) const;
	TArray<FLine> Air;
	FString LastOnAir;
	double LastOnAirAt = -99;
	float AirTime = 0, AirGap = 0;

	void ClearStreet(FVector Where, float Radius);
	void ParkOwnCar(FVector Where, float Yaw);
	/** Puts the paint and upgrades from the save on the player's own car. */
	void TuneRide();
	ACar* OwnCar() const;

private:
	void Write();
	void BeginStep();
	void Finish();
	void TickScene(float DeltaSeconds);
	float Compose(class AAnimal* A, class AAnimal* B, bool bBoth, FVector& From, FVector& To);
	bool bAll = false, bReread = false; // This line is complete, and it waits because the player went back to it
	double Clicked = 0;
	float SceneSide = 0, BestSide = 1;
	AFolk* Actor(const FString& Name, const FString& Species, int32 Side, FVector Where, float Yaw, FLinearColor Tint = FLinearColor::White);
	void Leave(const FString& Name);
	AFolk* Buddy(const FString& Name, FVector Where, float Yaw, bool bFollow, FName Pose = "Idle");
	void PlaceBuddies();
	void Follow(bool bMunji, bool bLeo);
	void Gather();
	void SendHome();
	float HomeTime = 0;
	bool StandBy(AFolk* F, float Turn);
	void TickBuddies(float DeltaSeconds);
	void TickAir(float DeltaSeconds);
	void TickTips(float DeltaSeconds);
	bool Tip(FName Id, float Every, const TCHAR* Who, const TArray<const TCHAR*>& Texts);
	AFolk* Pettable() const;
	AFolk* Foe(const FString& Species, int32 Side, FVector Where, float Yaw, const FString& Name = FString());
	int32 Standing() const;
	void ClearFoes();
	void Item(const FString& Kit, FVector Where, float Scale = 1);
	void DropItem();
	void OpenVault(bool bOpen);
	void Marker();
	void LoadQuests();
	void LoadChats();
	void Chat(AFolk* F);
	AFolk* Chatty() const;
	void StartQuest(int32 Index);
	int32 QuestNear() const;
	void PlaceNeighbours();
	AFolk* Regular(const FString& Name);
	void Arrange(const TArray<FLine>& L);
	void Company(const TArray<FString>& Names);
	FVector SoulSpot(const FString& Name, float& Yaw) const;
	AFolk* PlaceSoul(const FString& Name, FVector Where, float Yaw);
	void PlaceSouls();
	bool SoulIsOut(const FString& Name) const;
	void ShowSoul(AFolk* F, bool bShow);
	AActor* Belonging(const TCHAR* Kit, FVector Where, float Yaw);
	AFolk* SoulNear() const;
	FString SoulNeed(const FString& Name) const;
	void DoKindness(const FString& Name);
	void Repay(const FString& Key);
	AFolk* Dime(FVector At, float Yaw);
	bool SafeDoor(FVector& At, float& Yaw) const;
	void HideInside();
	void PlayForGuards();
	void OpenWall();
	void ThroughTheWall();
	void BringAlley(FVector Near);
	void PipSaves();
	void TickSouls(float DeltaSeconds);
	void TickWalk(float DeltaSeconds);
	void TickAllies(float DeltaSeconds);
	void TickRookie(float DeltaSeconds);
	FStep Maybe(const TCHAR* Key, const TCHAR* Said, TFunction<void()> First = nullptr);
	TFunction<void()> After; // What happens once this scene is over
	TSet<FString> Away; // Of them, whoever is somewhere else for once
	bool bWalking = false, bAllies = false;
	float SongTime = 0, CrowdTime = 0, WallTime = 0, RookieTime = 0, ChaseTime = 0, HintTime = 0, SoulTime = 0, AllyWait[3] = { 0, 0, 0 };
	int32 Hints = 0;
	UPROPERTY() TArray<TObjectPtr<AActor>> Belongings;
	UPROPERTY() TObjectPtr<class UAudioComponent> Busk;
	bool bNearMusic = false;
	void Show(AFolk* F);
	FVector Outside(const FString& Place, float Out, float Along) const;
	FStep Visit(const FString& Goal, const TArray<FLine>& Said, bool bCars);

	FStep Talk(const TArray<FLine>& L, TFunction<void()> First = nullptr);
	FStep Go(const FString& Goal, TFunction<FVector()> Where, float Reach = 260, TFunction<void()> First = nullptr);
	FStep Take(const FString& Goal, const FString& Kit, TFunction<FVector()> Where, const FString& Prompt, float Scale = 1, TFunction<void()> Then = nullptr);
	FStep Fight(const FString& Goal, TFunction<void()> First);
	FStep Shake(const FString& Goal, float Paws);

	UPROPERTY() TObjectPtr<ANLGame> Game;
	UPROPERTY() TMap<FString, TObjectPtr<AFolk>> People;
	UPROPERTY() TArray<TObjectPtr<AFolk>> Foes;
	UPROPERTY() TObjectPtr<AActor> Prize;
	UPROPERTY() TObjectPtr<AActor> Column;
	UPROPERTY() TObjectPtr<ACar> Ride;
	UPROPERTY() TArray<TObjectPtr<ACar>> QuestCars;
	void StepAside(bool bOut, const AAnimal* A = nullptr, const AAnimal* B = nullptr);
	UPROPERTY() TArray<TObjectPtr<AFolk>> Aside; // Out of the picture for one line
	TArray<FString> Extras; // Who else has a line in the coming scene
	TSet<int32> Seen;
	float Rest = 0, HornTime = 0, SincePet = 99;
	FVector Checkpoint = FVector::ZeroVector;
	int32 Count = 0;
	bool bHeld = false, bTaken = false;
	float VaultSwing = 0, VaultWant = 0;
	FString LastOther;
	TMap<FName, double> Told;
	float LostTime[4] = { 0, 0, 0, 0 }, TipTime = 0, PetTime = 0, NearestYet = 1e9f, AwayTime = 0, SlowTime = 0;
};
