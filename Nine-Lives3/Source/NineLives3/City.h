#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "City.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class APostProcessVolume;
class ASkyLight;
class UInstancedStaticMeshComponent;
class UMaterialParameterCollection;
class UPointLightComponent;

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

	void SetBlur(bool bOn);
	FPlace Place(const FString& Name) const { return Places.FindRef(Name); }
	void SetHour(float NewHour) { Hour = NewHour; ApplySky(); }
	/** 0 is dry, 1 is pouring. Streets take a while to get wet and to dry. */
	void SetRain(float Amount, bool bNow = false);
	float Night() const { return NightAmount; }
	/** 0 is shut and 1 is wide open. */
	void SwingVault(float Open);
	float Raining() const { return Rain; }
	/** A soft cartoon puff that grows, drifts and shrinks away. */
	void Puff(FVector At, FLinearColor Colour, float Size = 1, FVector Drift = FVector(0, 0, 90));
	const TArray<FBox2D>& RoofBoxes() const { return Roofs; }
	static UStaticMesh* Kit(const FString& Name);

	float Hour = 16.8f;
	float MinutesPerDay = 24;
	TArray<FVector> Sardines;
	FBox2D Bounds;
	float SeaY = 0;

private:
	void ApplySky();
	void TickLamps();
	void TickPuffs(float DeltaSeconds);
	void TickRain(float DeltaSeconds);
	void RoomLight(const FString& Room, FVector Local, FLinearColor Colour, float Candelas, float Reach);
	void Wall(FVector Centre, FVector Extent);
public:
	void AddProp(const FString& Kind, const FTransform& T);
private:

	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Sets;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> LampPool;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Rooms;
	TArray<float> RoomPower;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Puffs;
	UPROPERTY() TObjectPtr<ADirectionalLight> Sun;
	UPROPERTY() TObjectPtr<ADirectionalLight> Moon;
	UPROPERTY() TObjectPtr<ASkyLight> Sky;
	UPROPERTY() TObjectPtr<AExponentialHeightFog> Fog;
	UPROPERTY() TObjectPtr<APostProcessVolume> Post;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> World;

	TMap<FString, FPlace> Places;
	TArray<FVector> Lamps;
	TArray<FBox2D> Roofs;
	FTransform VaultShut = FTransform::Identity;
	struct FPuff { FVector At, Drift; float Age, Life, Size; };
	TArray<FPuff> PuffState;
	int32 NextPuff = 0;
	TArray<FVector> DropAt;
	float NightAmount = 0, Rain = 0, RainWanted = 0, Wet = 0, LampTimer = 0, WeatherTimer = 200;
};
