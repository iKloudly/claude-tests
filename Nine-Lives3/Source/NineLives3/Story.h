#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Story.generated.h"

class ACar;
class AFolk;
class ANLGame;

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
};

struct FMission
{
	FString Title, Line, Giver;
	FVector Start;
	int32 Pay;
	TArray<FStep> Steps;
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
	bool InMission() const { return Mission >= 0; }
	bool InScene() const { return Lines.Num() > 0; }
	void NextLine();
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

	TArray<FMission> Missions;
	int32 Mission = -1, At = 0;
	TArray<FLine> Lines;
	int32 Line = 0;
	float LineTime = 0, HoldTime = 0, StepTime = 0;
	bool bCracking = false;
	int32 Pins = 0;
	float Needle = 0, Notch = 0;
	bool bSpotted = false;
	float ShotScore = 0; // How much of the current scene shot is hidden

	void ClearStreet(FVector Where, float Radius);
	void ParkOwnCar(FVector Where, float Yaw);

private:
	void Write();
	void BeginStep();
	void Finish();
	void TickScene(float DeltaSeconds);
	float Compose(class AAnimal* A, class AAnimal* B, bool bBoth, FVector& From, FVector& To);
	float SceneSide = 0, BestSide = 1;
	AFolk* Actor(const FString& Name, const FString& Species, int32 Side, FVector Where, float Yaw, FLinearColor Tint = FLinearColor::White);
	void Leave(const FString& Name);
	AFolk* Foe(const FString& Species, int32 Side, FVector Where, float Yaw, const FString& Name = FString());
	int32 Standing() const;
	void ClearFoes();
	void Item(const FString& Kit, FVector Where, float Scale = 1);
	void DropItem();
	void OpenVault(bool bOpen);
	void Marker();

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
	FVector Checkpoint = FVector::ZeroVector;
	int32 Count = 0;
	bool bHeld = false, bTaken = false;
	float VaultSwing = 0, VaultWant = 0;
	FString LastOther;
};
