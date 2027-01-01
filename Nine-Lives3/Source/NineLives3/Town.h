#pragma once

#include "CoreMinimal.h"
#include "Animal.h"
#include "GameFramework/Pawn.h"
#include "Town.generated.h"

class APlayerCat;
class ATown;
class UAudioComponent;
class UBoxComponent;
class UPointLightComponent;

enum class ESide : uint8 { Civilian, Gang, Guard, Police, Friend };
enum class EMind : uint8 { Stand, Stroll, Flee, Report, Fight, Search, Patrol, Down };

/** Everyone in Port Clawdia except the player. */
UCLASS()
class AFolk : public AAnimal
{
	GENERATED_BODY()

public:
	AFolk();
	void Setup(const FString& InSpecies, ESide InSide, const FString& InTitle = FString());
	void SetTint(FLinearColor Tint);
	virtual void Tick(float DeltaSeconds) override;

	/** Returns true if this blow knocked them out. */
	bool Hurt(float Damage, FVector Push, AActor* By, bool bSilent = false);
	void Scare(FVector From);
	void RunFrom(FVector From) { ScaredOf = From; SetMind(EMind::Flee); }
	void Say(const FString& Line, float Seconds = 2.6f);
	void Lure(FVector To, float Seconds) { LureAt = To; LureTime = Seconds; }
	void Calm(float Seconds) { CalmTime = Seconds; Alert = 0; if (Mind == EMind::Fight) { SetMind(EMind::Stand); } }
	void SetMind(EMind M) { Mind = M; MindTime = 0; }
	void CarryShopping();
	/** Stops whatever this is and turns to the player, for a chat. */
	void Attend(float Seconds);
	void Wear(const TArray<FString>& Clothes);
	float TalkTime = 0;
	int32 Asked = 0; // How often the player has talked to them
	bool bLounge = false, bShopping = false; // Asleep on something, with no plans. Carrying a bag
	bool IsDown() const { return Mind == EMind::Down; }
	bool Sees(const APlayerCat* Cat, float Range) const;
	/** Makes room for the player, who is walking this Way, and may have a word to say about it. */
	void StepAside(const APlayerCat* Cat, FVector Way);
	/** Too dizzy to do anything for a while. */
	void Daze(float Seconds) { Stun = Seconds; Swing = -1; }
	/** Winding up for a blow. */
	bool IsSwinging() const { return Swing >= 0; }
	/** Jumps over whoever is stuck behind this one. */
	void HopOver(FVector To);
	bool IsFoe() const { return Side == ESide::Gang || Side == ESide::Guard || Side == ESide::Police; }

	ESide Side = ESide::Civilian;
	EMind Mind = EMind::Stand;
	FString Title, Bubble;
	float Health = 40, MaxHealth = 40, Power = 7, Hustle = 560;
	float BubbleTime = 0;
	float Alert = 0; // 0 to 1. Guards attack when it fills
	bool bKeep = false; // Belongs to a mission, so the town must not remove it
	bool bBoss = false;
	bool bWanted = false; // Hitting this one is a public service
	bool bPicked = false; // Nothing left in the pockets
	bool bFollow = false; // Keeps the player company
	bool bWary = false; // A guard who only fights once alerted
	FVector Dash = FVector::ZeroVector; // In a race, running there instead of following
	TArray<FVector> Beat; // Patrol points
	FVector Post = FVector::ZeroVector;
	int32 Bounty = 12;

private:
	void Think(float DeltaSeconds);
	void Go(FVector To, float Speed, bool bRoute = false);
	void TickFight(APlayerCat* Cat, float DeltaSeconds);
	void NextCorner();

	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Skins;
	TArray<FVector> Route;
	FVector RouteTo = FVector::ZeroVector, LureAt = FVector::ZeroVector, ScaredOf = FVector::ZeroVector, LastSpot = FVector::ZeroVector;
	float MindTime = 0, Stun = 0, Swing = -1, Cooldown = 0, FeelerTime = 0, Turn = 0, StuckTime = 0, LureTime = 0, CalmTime = 0, FlashTime = 0, RouteTime = 0, SeeTime = 0, LastSeen = 99, StepTime = 0;
	int32 BeatAt = 0, Combo = 0, Topic = 0;
	TWeakObjectPtr<AFolk> Pal; // Whom they have stopped to talk to
	float PauseTime = 0, NextPause = 6;
	bool bFirst = false;
	bool TickPause(float DeltaSeconds);
	int32 BlockI = 0, BlockJ = 0, Corner = 0, Spin = 1;
	FVector StrollTo = FVector::ZeroVector, ShoveTo = FVector::ZeroVector;
	float ShoveTime = 0;
	float Flung = 0, Poise = 0, SinceSwing = 9; // Flying from a blow. How close a boss is to losing balance
	bool bSees = false;
};

/** A car that anyone can drive. Simple arcade handling, not a physics simulation. */
UCLASS()
class ACar : public APawn
{
	GENERATED_BODY()

public:
	ACar();
	void Setup(const FString& InKind, FLinearColor Paint);
	virtual void Tick(float DeltaSeconds) override;
	void StartTraffic(FIntPoint From, FIntPoint To);
	/** What Wrench did to the player's own car. */
	void Tune(FLinearColor Paint, int32 Engine, int32 Armour);
	float MaxHealth = 100;
	float Forward() const { return Velocity | GetActorForwardVector(); }
	bool IsWreck() const { return Health <= 0; }
	void Bash(float Damage) { Health = FMath::Max(0.f, Health - Damage); }
	/** Where a cat gets out without landing in a wall. */
	FVector DoorSpot() const;
	void Honk();

	FString Kind;
	FVector2D Pedals = FVector2D::ZeroVector; // X steer, Y throttle
	bool bHandbrake = false, bBoost = false;
	FVector Velocity = FVector::ZeroVector;
	float Health = 100, Grip = 1;
	bool bTraffic = false, bCop = false, bKeep = false, bOwned = false;
	bool bSiren = false;
	UPROPERTY() TObjectPtr<APlayerCat> Driver;
	FVector Seat = FVector::ZeroVector;
	bool bOpenTop = false;
	float TopSpeed = 1700, Length = 440, Width = 190, Height = 150;

private:
	void DriveTraffic(float DeltaSeconds);
	void DriveChase(float DeltaSeconds);
	void SteerTo(FVector To, float Speed);
	void Move(float DeltaSeconds);
	bool PathBlocked(float Ahead) const;

	UPROPERTY() TObjectPtr<UBoxComponent> Box;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Wheels;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Rim; // The steering wheel, in open cars
	UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Shell; // The finer body with its own wheels, if there is one
	FQuat HubRest[4];
	UPROPERTY() TObjectPtr<UPointLightComponent> Beam;
	UPROPERTY() TObjectPtr<UPointLightComponent> Beacon;
	UPROPERTY() TObjectPtr<UAudioComponent> Motor;
	UPROPERTY() TObjectPtr<UAudioComponent> Wail;
	UPROPERTY() TObjectPtr<UAudioComponent> Skid;
	FIntPoint From = FIntPoint(0, 0), To = FIntPoint(1, 0), Then = FIntPoint(2, 0);
	float WheelRadius = 34, Spin = 0, Steer = 0, Pitch = 0, Roll = 0, BlockTime = 0, StuckTime = 0, HonkTime = 0, CrashTime = 0, ReverseTime = 0, GroundZ = 0, SmokeTime = 0;
	bool bTurning = false, bWarned = false;
	friend class ATown;
};

/** Fills the streets near the player, and runs crime and the police. */
UCLASS()
class ATown : public AActor
{
	GENERATED_BODY()

public:
	ATown();
	// The street plan, as in tools/make_city.py
	static constexpr float BlockX = 6400, BlockY = 5600, HalfRoad = 700, Lane = 245, Kerb = 595;
	static ATown* Get(const UObject* World);
	virtual void Tick(float DeltaSeconds) override;
	void Open(APlayerCat* InCat);
	/** The car gave up. Wrench rings with a way out if it is the player's own. */
	void Breakdown(ACar* C);
	/** Where help is, for the marker and the map. Zero when none is needed. */
	FVector Help = FVector::ZeroVector;

	AFolk* AddFolk(const FString& Species, ESide Side, FVector At, float Yaw, const FString& Title = FString());
	ACar* AddCar(const FString& Kind, FVector At, float Yaw, FLinearColor Paint);

	/** Something illegal happened. It only counts if somebody saw it. Severity is in paws. */
	void Crime(FVector At, float Severity);
	void AddHeat(float Paws);
	void ClearHeat(bool bRemovePolice = true);
	int32 Paws() const { return FMath::Clamp(FMath::CeilToInt(Heat - .01f), 0, 5); }
	bool IsHidden() const { return Unseen > 1.5f; }
	void SawPlayer(FVector At) { Unseen = 0; SeenAt = At; }
	/** Loud things make people run and guards look. */
	void Noise(FVector At, float Radius, bool bScary = false);

	/** Pavement waypoints around the buildings. */
	TArray<FVector> FindRoute(FVector A, FVector B) const;
	FVector Node(FIntPoint P) const;
	FVector CornerAt(int32 I, int32 J, int32 C) const;
	bool GreenFor(bool bAlongX) const;
	ACar* NearestCar(FVector At, float Range) const;
	AFolk* NearestFoe(FVector At, float Range, bool bAny = false) const;
	int32 Attackers() const;

	UPROPERTY() TArray<TObjectPtr<AFolk>> Folk;
	UPROPERTY() TArray<TObjectPtr<ACar>> Cars;
	UPROPERTY() TObjectPtr<APlayerCat> Cat;
	float Heat = 0, Unseen = 0;
	FVector SeenAt = FVector::ZeroVector;
	bool bQuiet = false; // Missions can empty the streets
	bool bNoPolice = false;
	int32 WantFolk = 26, WantCars = 13;

private:
	void SpawnStroller();
	void SpawnTraffic();
	void SpawnPolice();
	bool OutOfSight(FVector At, float Near) const;
	// Gulls, smoke and sleepers, in Life.cpp
	void TickHelp(float Dt);
	float CallTime = 0;
	struct FBird { FVector Home = FVector::ZeroVector, At = FVector::ZeroVector; float Yaw = 0, Beat = 0, Wait = 0; };
	struct FFlock { FVector Middle; TArray<FBird> Birds; float Away = 0; };
	void TickLife(float DeltaSeconds);
	void TickSmoke(const class ACity* City, const FVector& Me, float Now);
	bool SpawnLounger();
	class UInstancedStaticMeshComponent* Swarm(const TCHAR* Model, int32 Count);
	void SetWings(int32 Bird, const FTransform& Body, float Flap);
	TArray<FFlock> Flocks;
	TArray<FTransform> Beds, Chimneys;
	TArray<FVector> WoodBenches;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Sitting;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Flying;
	UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Wings;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Smoke;
	float SmokeSort = 0;

	float SpawnTime = 0, PoliceTime = 0, Clock = 0;
	int32 LastPaws = 0;
};

/** Slingshot stones, hairballs, yarn bombs and what the police spray. */
UCLASS()
class AShot : public AActor
{
	GENERATED_BODY()

public:
	AShot();
	static AShot* Fire(AActor* By, const FString& Kind, FVector From, FVector Velocity);
	virtual void Tick(float DeltaSeconds) override;

private:
	void Burst();
	bool HasUpgrade(const TCHAR* Name) const; // From the smith, for the player's own shots
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY() TObjectPtr<AActor> By;
	FString Kind;
	FVector Velocity = FVector::ZeroVector;
	float Age = 0;
};
