#include "City.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FPropKind { float Mass, Health; int32 Price; FLinearColor Colour; };
	const TMap<FString, FPropKind> PropKinds = {
		{ "Vase", { 6, 5, 45, FLinearColor(.24f, .50f, .70f) } },
		{ "CardBox", { 4, 12, 5, FLinearColor(.48f, .25f, .10f) } },
		{ "Crate", { 28, 30, 20, FLinearColor(.34f, .15f, .05f) } },
		{ "Bin", { 14, 60, 15, FLinearColor(.03f, .15f, .12f) } },
		{ "Cone", { 3, 999, 0, FLinearColor(.85f, .15f, .09f) } } };

	constexpr int32 DropCount = 700;
	constexpr float DropBox = 1400;
}

// ------------------------------------------------------------- props

AProp::AProp()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>("Mesh");
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
}

void AProp::Setup(const FString& InKind)
{
	Kind = InKind;
	const FPropKind& K = PropKinds[Kind];
	Health = K.Health;
	Price = K.Price;
	Colour = K.Colour;
	Mesh->SetStaticMesh(ACity::Kit(Kind));
	Mesh->SetCollisionProfileName("PhysicsActor");
	Mesh->SetMassOverrideInKg(NAME_None, K.Mass);
	Mesh->BodyInstance.bStartAwake = false;
	Mesh->SetSimulatePhysics(true);
	Mesh->SetLinearDamping(0.2f);
	Mesh->SetAngularDamping(0.6f);
	Mesh->LDMaxDrawDistance = 9000;
}

int32 AProp::Hit(FVector Impulse, float Damage)
{
	Health -= Damage;
	if (Health <= 0)
	{
		Break(Impulse);
		return Price;
	}
	Mesh->AddImpulse(Impulse, NAME_None, true);
	Mesh->AddAngularImpulseInDegrees(FMath::VRand() * 260, NAME_None, true);
	return 0;
}

void AProp::Break(FVector Impulse)
{
	const FVector At = GetActorLocation() + FVector(0, 0, 30);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	const bool bPlanks = Kind != "Vase";
	for (int32 i = 0; i < 11; ++i)
	{
		AActor* Bit = GetWorld()->SpawnActor<AActor>();
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(Bit);
		Bit->SetRootComponent(M);
		M->SetMobility(EComponentMobility::Movable);
		M->RegisterComponent();
		M->SetStaticMesh(Cube);
		M->SetWorldScale3D(bPlanks ? FVector(.40f, .09f, .025f) : FVector(.10f, .08f, .025f) * FMath::FRandRange(.7f, 1.5f));
		M->SetWorldLocationAndRotation(At + FMath::VRand() * 18, FMath::VRand().Rotation());
		UMaterialInstanceDynamic* Mat = M->CreateDynamicMaterialInstance(0, Base);
		Mat->SetVectorParameterValue("Color", Colour * FMath::FRandRange(.7f, 1.2f));
		M->SetCollisionProfileName("Debris");
		M->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		M->SetSimulatePhysics(true);
		M->SetPhysicsLinearVelocity(Impulse * .6f + FMath::VRand() * 230 + FVector(0, 0, 220));
		M->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * 700);
		Bit->SetLifeSpan(FMath::FRandRange(3.f, 5.f));
	}
	Destroy();
}

// ------------------------------------------------------------- city

ACity::ACity()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>("Root");
}

ACity* ACity::Get(const UObject* World)
{
	for (TActorIterator<ACity> It(World->GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

UStaticMesh* ACity::Kit(const FString& Name)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/City/Kit/SM_%s.SM_%s"), *Name, *Name));
	if (!M)
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 missing model: %s"), *Name);
	}
	return M;
}

void ACity::Wall(FVector Centre, FVector Extent)
{
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetupAttachment(RootComponent);
	B->SetBoxExtent(Extent);
	B->SetWorldLocation(Centre);
	B->SetCollisionProfileName("InvisibleWall");
	B->RegisterComponent();
}

void ACity::AddProp(const FString& Kind, const FTransform& T)
{
	AProp* Prop = GetWorld()->SpawnActorDeferred<AProp>(AProp::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Prop->Setup(Kind);
	Prop->FinishSpawning(FTransform(T.GetRotation(), T.GetLocation() + FVector(0, 0, 2), T.GetScale3D()));
}

void ACity::Build()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/district.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 cannot read district.json"));
		return;
	}
	auto Numbers = [](const TArray<TSharedPtr<FJsonValue>>& A) { TArray<double> N; for (const auto& V : A) { N.Add(V->AsNumber()); } return N; };

	TMap<FString, TArray<FTransform>> Batches;
	Batches.Add("Ground").Add(FTransform::Identity);
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("placements")))
	{
		const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
		const FString Name = A[0]->AsString();
		const FVector Pos(A[1]->AsNumber(), A[2]->AsNumber(), A[3]->AsNumber());
		const FTransform T(FRotator(0, A[4]->AsNumber(), 0), Pos, FVector(A[5]->AsNumber()));
		if (PropKinds.Contains(Name))
		{
			AddProp(Name, T);
		}
		else
		{
			Batches.FindOrAdd(Name).Add(T);
		}
	}
	for (const auto& [Name, Transforms] : Batches)
	{
		UInstancedStaticMeshComponent* Set = NewObject<UInstancedStaticMeshComponent>(this);
		Set->SetMobility(Name == "VaultDoor" ? EComponentMobility::Movable : EComponentMobility::Static);
		Set->SetStaticMesh(Kit(Name));
		Set->SetCollisionProfileName("BlockAll");
		Set->SetupAttachment(RootComponent);
		Set->RegisterComponent();
		Set->AddInstances(Transforms, false, true);
		Sets.Add(Name, Set);
	}
	for (const auto& [Name, V] : Data->GetObjectField(TEXT("places"))->Values)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		Places.Add(FString(Name), { FVector(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("y")), O->GetNumberField(TEXT("z"))), float(O->GetNumberField(TEXT("yaw"))) });
	}
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("roofs")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		const FVector2D C(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("y"))), Half(O->GetNumberField(TEXT("w")) / 2, O->GetNumberField(TEXT("d")) / 2);
		Roofs.Add(FBox2D(C - Half, C + Half));
	}
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("lamps")))
	{
		const TArray<double> P = Numbers(V->AsArray());
		Lamps.Add(FVector(P[0], P[1], P[2] - 45));
	}
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("sardines")))
	{
		const TArray<double> P = Numbers(V->AsArray());
		Sardines.Add(FVector(P[0], P[1], P[2]));
	}
	const TArray<double> B = Numbers(Data->GetArrayField(TEXT("bounds")));
	Bounds = FBox2D(FVector2D(B[0], B[1]), FVector2D(B[2], B[3]));
	SeaY = Data->GetNumberField(TEXT("sea"));

	// The edge of the demo: behind the skyline, and a little way into the sea
	constexpr float Out = 1500, H = 9000;
	const FVector2D C = Bounds.GetCenter(), E = Bounds.GetExtent();
	Wall(FVector(C.X, Bounds.Min.Y - Out, H / 2), FVector(E.X + 4000, 50, H));
	Wall(FVector(Bounds.Min.X - Out, C.Y, H / 2), FVector(50, E.Y + 9000, H));
	Wall(FVector(Bounds.Max.X + Out, C.Y, H / 2), FVector(50, E.Y + 9000, H));
	for (const float S : { -1.f, 1.f })
	{
		Wall(FVector(S * (E.X + 2400), SeaY + 2300, H / 2), FVector(E.X + 1990, 50, H));
	}

	// Sea
	UStaticMeshComponent* Water = NewObject<UStaticMeshComponent>(this);
	Water->SetupAttachment(RootComponent);
	Water->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Water->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Sea.M_Sea")));
	Water->SetWorldLocation(FVector(0, SeaY + 151000, -125));
	Water->SetWorldScale3D(FVector(4000, 3000, 1));
	Water->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Water->SetCastShadow(false);
	Water->RegisterComponent();

	// Sky
	UWorld* W = GetWorld();
	auto MakeSun = [W](int32 Index)
	{
		ADirectionalLight* L = W->SpawnActor<ADirectionalLight>();
		L->SetMobility(EComponentMobility::Movable);
		UDirectionalLightComponent* D = CastChecked<UDirectionalLightComponent>(L->GetLightComponent());
		D->SetAtmosphereSunLight(true);
		D->SetAtmosphereSunLightIndex(Index);
		D->ForwardShadingPriority = 1 - Index; // Otherwise Unreal prints a warning over the game at dusk
		D->DynamicShadowDistanceMovableLight = 20000;
		D->MarkRenderStateDirty();
		return L;
	};
	Sun = MakeSun(0);
	Moon = MakeSun(1);
	W->SpawnActor(LoadClass<AActor>(nullptr, TEXT("/Script/Engine.SkyAtmosphere")));
	if (AActor* Clouds = W->SpawnActor(LoadClass<AActor>(nullptr, TEXT("/Script/Engine.VolumetricCloud"))))
	{
		UVolumetricCloudComponent* V = Clouds->FindComponentByClass<UVolumetricCloudComponent>();
		if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
		{
			V->SetMaterial(M);
		}
	}
	Fog = W->SpawnActor<AExponentialHeightFog>();
	Sky = W->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->bRealTimeCapture = true;
	Sky->GetLightComponent()->MarkRenderStateDirty();

	Post = W->SpawnActor<APostProcessVolume>();
	Post->bUnbound = true;
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_BloomIntensity = S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias
		= S.bOverride_MotionBlurAmount = S.bOverride_ColorSaturation = S.bOverride_ColorContrast = S.bOverride_VignetteIntensity
		= S.bOverride_AutoExposureSpeedUp = S.bOverride_AutoExposureSpeedDown = S.bOverride_WhiteTemp = true;
	S.BloomIntensity = .55f;
	S.MotionBlurAmount = .18f;
	S.ColorSaturation = FVector4(1.10, 1.10, 1.10, 1);
	S.ColorContrast = FVector4(.98, .98, .98, 1); // Soft, like a picture book
	S.VignetteIntensity = .18f;
	S.AutoExposureSpeedUp = 4;
	S.AutoExposureSpeedDown = 3;

	for (int32 i = 0; i < 12; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(this);
		L->SetupAttachment(RootComponent);
		L->SetMobility(EComponentMobility::Movable);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetLightColor(FLinearColor(1, .66f, .34f));
		L->SetAttenuationRadius(1500);
		L->SetSourceRadius(14);
		L->SetCastShadows(i < 3);
		L->RegisterComponent();
		LampPool.Add(L);
	}

	const FLinearColor Warm(1, .72f, .44f), Cool(.72f, .86f, 1), Pink(1, .45f, .72f), Violet(.62f, .38f, 1);
	RoomLight("Home", FVector(5.5f, 0, 2.7f), Warm, 54, 1100);
	RoomLight("MilkBar", FVector(5, -3.5f, 2.7f), Warm, 48, 1100);
	RoomLight("MilkBar", FVector(5, 3.5f, 2.7f), Pink, 42, 1100);
	RoomLight("Garage", FVector(6.5f, -4, 2.8f), Cool, 54, 1200);
	RoomLight("Garage", FVector(6.5f, 4, 2.8f), Warm, 48, 1200);
	RoomLight("Arcade", FVector(3.6f, 0, 2.7f), Violet, 54, 1100);
	RoomLight("Arcade", FVector(8, 0, 2.7f), Pink, 48, 1100);
	for (const float X : { 9.f, 19.f })
	{
		for (const float Y : { -5.f, 5.f })
		{
			RoomLight("BankLobby", FVector(X - 7, Y, 4.6f), Warm, 48, 1700);
		}
	}
	Drops = NewObject<UInstancedStaticMeshComponent>(this);
	Drops->SetupAttachment(RootComponent);
	Drops->SetMobility(EComponentMobility::Movable);
	Drops->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Drops->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Pane.M_Pane")));
	Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Drops->SetCastShadow(false);
	Drops->RegisterComponent();
	TArray<FTransform> Start;
	for (int32 i = 0; i < DropCount; ++i)
	{
		DropAt.Add(FVector(FMath::FRandRange(-DropBox, DropBox), FMath::FRandRange(-DropBox, DropBox), FMath::FRandRange(-DropBox, DropBox) * .6f));
		Start.Add(FTransform(FQuat::Identity, DropAt.Last(), FVector(.008f, .008f, .55f)));
	}
	Drops->AddInstances(Start, false, true);
	Drops->SetVisibility(false);

	World = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/Materials/MPC_World.MPC_World"));
	ApplySky();
	UE_LOG(LogTemp, Display, TEXT("NL3 city: %d kinds, %d places, %d lamps, %d sardines"), Batches.Num(), Places.Num(), Lamps.Num(), Sardines.Num());
}

/** Local is metres in from the front door, metres sideways, and height. */
void ACity::RoomLight(const FString& Room, FVector Local, FLinearColor Colour, float Candelas, float Reach)
{
	const FPlace P = Place(Room);
	const FVector Door = P.Pos - FRotator(0, P.Yaw, 0).Vector() * 160;
	UPointLightComponent* L = NewObject<UPointLightComponent>(this);
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Candelas);
	L->SetLightColor(Colour);
	L->SetAttenuationRadius(Reach);
	L->SetSourceRadius(20);
	L->SetWorldLocation(Door + FRotator(0, P.Yaw, 0).RotateVector(FVector(-Local.X, Local.Y, Local.Z) * 100));
	L->MaxDrawDistance = 6000;
	Rooms.Add(L);
	RoomPower.Add(Candelas);
	L->MaxDistanceFadeRange = 1200;
	L->RegisterComponent();
}

void ACity::SetRain(float Amount, bool bNow)
{
	RainWanted = Amount;
	if (bNow)
	{
		Rain = Amount;
		Wet = Amount > 0 ? 1 : 0;
	}
}

void ACity::ApplySky()
{
	Hour = FMath::Fmod(Hour + 24, 24.f);
	const float Arc = (Hour - 6) / 14; // sunrise at six, sunset at eight
	const float Height = FMath::Sin(Arc * PI) * 58;
	NightAmount = 1 - FMath::SmoothStep(-5.f, 9.f, Height);
	const float Gloom = FMath::Clamp(Rain, 0.f, 1.f);
	const float Low = 1 - FMath::SmoothStep(0.f, 24.f, Height);

	UDirectionalLightComponent* S = CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
	Sun->SetActorRotation(FRotator(-Height, -150 + Arc * 125, 0));
	S->SetIntensity(9.f * FMath::SmoothStep(-3.f, 5.f, Height) * (1 - .82f * Gloom));
	S->SetLightColor(FMath::Lerp(FLinearColor(1, .93f, .82f), FLinearColor(1, .62f, .36f), Low));
	S->SetCastShadows(Height > -3);
	UDirectionalLightComponent* M = CastChecked<UDirectionalLightComponent>(Moon->GetLightComponent());
	Moon->SetActorRotation(FRotator(-44, 35, 0));
	M->SetIntensity(.20f * NightAmount * (1 - .5f * Gloom));
	M->SetLightColor(FLinearColor(.55f, .68f, 1));
	M->SetCastShadows(NightAmount > .9f);
	Sky->GetLightComponent()->SetIntensity(FMath::Lerp(1.75f, 3.6f, NightAmount));

	UExponentialHeightFogComponent* F = Fog->GetComponent();
	F->SetFogDensity(FMath::Lerp(.010f, .045f, Gloom));
	F->SetFogHeightFalloff(.12f);
	F->SetFogInscatteringColor(FMath::Lerp(FLinearColor(.02f, .03f, .05f), FLinearColor(.012f, .010f, .030f), NightAmount));

	FPostProcessSettings& P = Post->Settings;
	const float Dusk = Low * (1 - NightAmount);
	P.AutoExposureMinBrightness = FMath::Lerp(.2f, -2.2f, FMath::Max(NightAmount, Dusk * .55f));
	P.AutoExposureMaxBrightness = FMath::Lerp(3.0f, -.5f, FMath::Max(NightAmount, Dusk * .55f));
	P.AutoExposureBias = FMath::Lerp(.75f, .1f, NightAmount);
	P.WhiteTemp = FMath::Lerp(6500.f, 6900.f, Low * (1 - NightAmount));

	UKismetMaterialLibrary::SetScalarParameterValue(this, World, "Night", NightAmount);
	UKismetMaterialLibrary::SetScalarParameterValue(this, World, "Wet", Wet);
}

void ACity::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Sun)
	{
		return;
	}
	Hour += DeltaSeconds * 24 / (MinutesPerDay * 60);
	Rain = FMath::FInterpConstantTo(Rain, RainWanted, DeltaSeconds, .12f);
	Wet = FMath::FInterpConstantTo(Wet, Rain > .1f ? 1 : 0, DeltaSeconds, Rain > .1f ? .10f : .02f);
	WeatherTimer -= DeltaSeconds;
	if (WeatherTimer < 0)
	{
		SetRain(RainWanted > 0 ? 0 : FMath::FRand() < .45f ? FMath::FRandRange(.5f, 1.f) : 0);
		WeatherTimer = FMath::FRandRange(120.f, 260.f);
	}
	ApplySky();
	LampTimer -= DeltaSeconds;
	if (LampTimer < 0)
	{
		LampTimer = .25f;
		TickLamps();
	}
	TickRain(DeltaSeconds);
	TickPuffs(DeltaSeconds);
}

void ACity::SwingVault(float Open)
{
	UInstancedStaticMeshComponent* Door = Sets.FindRef("VaultDoor");
	if (!Door)
	{
		return;
	}
	if (VaultShut.GetLocation().IsZero())
	{
		Door->GetInstanceTransform(0, VaultShut, true);
	}
	// The hinge is on the left edge
	const FVector Side = VaultShut.GetRotation().RotateVector(FVector::RightVector) * 165;
	const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(-105 * FMath::SmoothStep(0.f, 1.f, Open)));
	const FVector Hinge = VaultShut.GetLocation() - Side;
	Door->UpdateInstanceTransform(0, FTransform(Turn * VaultShut.GetRotation(), Hinge + Turn.RotateVector(Side), VaultShut.GetScale3D()), true, true, true);
}

void ACity::Puff(FVector At, FLinearColor Colour, float Size, FVector Drift)
{
	if (!Puffs.Num())
	{
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Puff.M_Puff"));
		if (!Base)
		{
			Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
		}
		for (int32 i = 0; i < 72; ++i)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetupAttachment(RootComponent);
			M->SetMobility(EComponentMobility::Movable);
			M->SetStaticMesh(Ball);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			M->SetCastShadow(false);
			M->SetVisibility(false);
			M->RegisterComponent();
			M->CreateDynamicMaterialInstance(0, Base);
			Puffs.Add(M);
		}
		PuffState.SetNumZeroed(Puffs.Num());
	}
	const int32 i = NextPuff++ % Puffs.Num();
	PuffState[i] = { At, Drift + FMath::VRand() * 40, 0, FMath::FRandRange(.5f, .95f), Size * FMath::FRandRange(.8f, 1.2f) };
	CastChecked<UMaterialInstanceDynamic>(Puffs[i]->GetMaterial(0))->SetVectorParameterValue("Color", Colour);
	Puffs[i]->SetVisibility(true);
}

void ACity::TickPuffs(float DeltaSeconds)
{
	for (int32 i = 0; i < Puffs.Num(); ++i)
	{
		FPuff& P = PuffState[i];
		if (P.Life <= 0)
		{
			continue;
		}
		P.Age += DeltaSeconds;
		if (P.Age > P.Life)
		{
			P.Life = 0;
			Puffs[i]->SetVisibility(false);
			continue;
		}
		P.At += P.Drift * DeltaSeconds;
		P.Drift *= FMath::Exp(-2.5f * DeltaSeconds);
		Puffs[i]->SetWorldLocation(P.At);
		Puffs[i]->SetWorldScale3D(FVector(FMath::Max(.01f, .62f * P.Size * FMath::Pow(P.Age / P.Life, .35f))));
		CastChecked<UMaterialInstanceDynamic>(Puffs[i]->GetMaterial(0))->SetScalarParameterValue("Fade", 1 - FMath::Square(P.Age / P.Life));
	}
}

/** Only the dozen nearest street lamps cast real light. */
/** Off behind menus, where a paused frame would keep its smear. */
void ACity::SetBlur(bool bOn)
{
	Post->Settings.MotionBlurAmount = bOn ? .18f : 0;
}

void ACity::TickLamps()
{
	for (int32 i = 0; i < Rooms.Num(); ++i)
	{
		Rooms[i]->SetIntensity(RoomPower[i] * FMath::Lerp(1.f, .3f, NightAmount)); // the exposure opens up at night
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	Eye += Look.Vector() * 700;
	TArray<FVector> Near = Lamps;
	Near.Sort([Eye](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Eye) < FVector::DistSquared2D(B, Eye); });
	for (int32 i = 0; i < LampPool.Num(); ++i)
	{
		const bool bOn = NightAmount > .05f && Near.IsValidIndex(i);
		LampPool[i]->SetVisibility(bOn);
		if (bOn)
		{
			const float Far = FVector::Dist2D(Near[i], Eye);
			LampPool[i]->SetWorldLocation(Near[i]);
			LampPool[i]->SetIntensity(13 * NightAmount * (1 - FMath::SmoothStep(3200.f, 5200.f, Far)));
		}
	}
}

void ACity::TickRain(float DeltaSeconds)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bOn = Rain > .05f && PC;
	Drops->SetVisibility(bOn);
	if (!bOn)
	{
		return;
	}
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	// No rain indoors
	FHitResult Roof;
	if (GetWorld()->LineTraceSingleByChannel(Roof, Eye, Eye + FVector(0, 0, 2500), ECC_WorldStatic))
	{
		Drops->SetVisibility(false);
		return;
	}
	TArray<FTransform> Now;
	const FRotator Slant(0, 0, 7);
	const int32 Count = DropCount * FMath::Clamp(Rain, 0.f, 1.f);
	for (int32 i = 0; i < DropCount; ++i)
	{
		FVector& P = DropAt[i];
		P += FVector(0, 210, -1750) * DeltaSeconds;
		FVector R = P - Eye;
		for (int32 a = 0; a < 3; ++a)
		{
			const float B = a == 2 ? DropBox * .6f : DropBox;
			R[a] = FMath::Fmod(FMath::Fmod(R[a] + B, 2 * B) + 2 * B, 2 * B) - B;
		}
		P = Eye + R;
		Now.Add(FTransform(Slant, P, i < Count && FVector::DistSquared2D(P, Eye) > FMath::Square(240) ? FVector(.007f, .007f, .62f) : FVector::ZeroVector));
	}
	Drops->BatchUpdateInstancesTransforms(0, Now, true, true, true);
}
