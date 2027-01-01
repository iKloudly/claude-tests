#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "City.generated.h"

class ADirectionalLight;
class FJsonObject;
class AExponentialHeightFog;
class APostProcessVolume;
class ASkyLight;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialParameterCollection;
class UPointLightComponent;
class USkyAtmosphereComponent;

/** Something loose that can be knocked about and broken. */
UCLASS()
class AProp : public AActor
{
	GENERATED_BODY()

public:
	AProp();
	void Setup(const FString& Kind);
	/** Pushes the prop and wears it down. Returns the bill in dollars, which is zero until it breaks. */
	int32 Hit(FVector Impulse, float Damage);

	UPROPERTY() TObjectPtr<UStaticMeshComponent> Mesh;
	FString Kind;

private:
	void Break(FVector Impulse);
	float Health = 10;
	int32 Price = 5;
	FLinearColor Colour = FLinearColor::White;
};

struct FPlace
{
	FVector Pos = FVector::ZeroVector;
	float Yaw = 0;
};

/** Places the district from Content/Data/district.json and runs its sky, weather and lamps. */
UCLASS()
class ACity : public AActor
{
	GENERATED_BODY()

public:
	ACity();
	static ACity* Get(const UObject* World);

	void Build();
	virtual void Tick(float DeltaSeconds) override;

	/** 0 is none, as behind menus, where a paused frame would keep its smear. */
	void SetBlur(float Amount);
	/** Colour styles for photos. 0 is the game's own. */
	void SetStyle(int32 Index);
	/** Whether the sea shows a true mirror picture of the pier and the town. */
	void SetMirror(bool bOn) { bMirror = bOn; }
	/** For scenes: keeps things at this distance sharp and softens the rest. 0 switches it off. */
	void Focus(float Distance, float Blur = 1);
	FPlace Place(const FString& Name) const { return Places.FindRef(Name); }
	float GetHour() const { return Hour; }
	void SetHour(float NewHour) { Hour = NewHour; ApplySky(); }
	/** 0 is dry, 1 is pouring. Streets take a while to get wet and to dry. */
	void SetRain(float Amount, bool bNow = false);
	float Night() const { return NightAmount; }
	/** 0 is shut and 1 is wide open. */
	void SwingVault(float Open);
	float Raining() const { return Rain; }
	/** A soft puff of smoke that grows, drifts and fades away. */
	void Puff(FVector At, FLinearColor Colour, float Size = 1, FVector Drift = FVector(0, 0, 90));
	const TArray<FBox2D>& RoofBoxes() const { return Roofs; }
	/** Roof ledges and balustrades are only for show and stop nobody, but they can still hide somebody from a camera. */
	struct FLedge
	{
		FTransform At;
		FBox Box;
		bool Hides(FVector From, FVector To) const;
	};
	TArray<FLedge> LedgesNear(FVector P, float Reach) const;
	static UStaticMesh* Kit(const FString& Name);
	/** Lets a car run over a lamp post, bench or similar. Returns false for things that stand firm, such as buildings. */
	bool Knock(const FHitResult& Hit, FVector Velocity, float& Damage, float& Kept, int32& Price);
	int32 Knocked() const { return Broken.Num(); }
	/** The nearest standing lamp post, for the self-test. Its arm points along X, over the road. */
	FTransform NearestLamp(FVector To) const;

	float Hour = 16.8f;
	float MinutesPerDay = 24;
	TArray<FVector> Sardines;
	FBox2D Bounds;
	float SeaY = 0;

private:
	TArray<FLedge> Ledges;
	void ApplySky();
	void TickLamps();
	void TickPuffs(float DeltaSeconds);
	void TickRain(float DeltaSeconds);
	void TickAir();
	void TickBroken(float DeltaSeconds);
	/** Rooms.cpp: furniture, lights and collision inside the rooms, as Content/Data/rooms.json says. */
	void Furnish();
	void RoomLight(const FTransform& Room, const FJsonObject& O);
	void RoomBox(const FTransform& At, FVector Extent);
	void TickRooms();
	void Wall(FVector Centre, FVector Extent);
public:
	void AddProp(const FString& Kind, const FTransform& T);
	/** Lines up the models named in Saved/kit.txt, high above the town, to judge them by. Returns how many rows. */
	int32 ShowKit();
private:
	/** Puts finer models over the plain ones, as Content/Data/dress.json says. Without the packs from Fab the plain ones stay. */
	void Dress();
	/** Paving, plants and clutter from Content/Data/scatter.json. */
	void Scatter();
	/** The set of one model in one paint. Makes it the first time. */
	UInstancedStaticMeshComponent* Finery(const FString& Path, float Cull = 0, const TSharedPtr<FJsonObject>& Paint = nullptr);

	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Sets;
	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Finer; // By model and paint
	UPROPERTY() TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Painted;
	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Skins; // Stands in for the plain set of the same name, one for one
	TMap<FString, FTransform> SkinFit;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampPool;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Rooms;
	struct FRoomState { float Power, Flicker, Day; };
	TArray<FRoomState> RoomState;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Splashes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SkyDome;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DomeLook;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> CloudShade;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> SeaSheet;
	UPROPERTY() TObjectPtr<class APlanarReflection> SeaMirror;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Motes;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MoteLook;
	UPROPERTY() TObjectPtr<USkyAtmosphereComponent> Air;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Puffs;
	UPROPERTY() TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY() TObjectPtr<ADirectionalLight> Moon;
	UPROPERTY() TObjectPtr<ASkyLight> Sky;
	UPROPERTY() TObjectPtr<AExponentialHeightFog> Fog;
	UPROPERTY() TObjectPtr<APostProcessVolume> Post;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> World;

	TMap<FString, FPlace> Places;
	TArray<FVector> Lamps;
	struct FBroken { FString Kind; FTransform At; TArray<FVector> Lights; float Age = 0; };
	TArray<FBroken> Broken;
	float SprayTime = 0;
	TArray<FBox2D> Roofs;
	FTransform VaultShut = FTransform::Identity;
	struct FPuff { FVector At, Drift; float Age, Life, Size; };
	TArray<FPuff> PuffState;
	int32 NextPuff = 0;
	TArray<FVector> DropAt;
	TArray<FVector4> SplashAt; // W is its age, 0 to 1
	int32 Style = 0;
	bool bMirror = true;
	float NightAmount = 0, Rain = 0, RainWanted = 0, Wet = 0, LampTimer = 0, WeatherTimer = 200;
};
