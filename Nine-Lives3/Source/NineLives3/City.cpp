#include "City.h"

#include "Components/BoxComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PlanarReflectionComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PlanarReflection.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "PhysicsEngine/BodySetup.h"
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

	/** Street furniture that a car can run over: weight, damage to the car, speed the car keeps, and the bill. */
	struct FStreetKind { float Mass, Damage, Kept; int32 Price; };
	const TMap<FString, FStreetKind> StreetKinds = {
		{ "Lamp", { 90, 6, .80f, 60 } },
		{ "Hydrant", { 60, 5, .84f, 40 } },
		{ "Mailbox", { 40, 3, .90f, 25 } },
		{ "Bench", { 45, 3, .90f, 25 } },
		{ "Fence", { 25, 2, .94f, 10 } },
		{ "Parasol", { 8, .5f, .97f, 10 } },
		{ "Planter", { 110, 5, .82f, 20 } },
		{ "Vending", { 160, 8, .74f, 90 } },
		{ "Stall", { 90, 5, .82f, 50 } },
		{ "Dumpster", { 220, 9, .66f, 40 } },
		// From scatter.json
		{ "Bike", { 18, 1.5f, .95f, 20 } }, { "Barrel", { 40, 3, .90f, 15 } }, { "Churn", { 15, 1, .96f, 10 } }, { "Chalkboard", { 8, .5f, .98f, 5 } },
		{ "Pallet", { 20, 1, .96f, 5 } }, { "Hedge", { 45, 1, .90f, 15 } }, { "Lemon", { 30, 1.5f, .94f, 20 } }, { "PotPlant", { 12, .5f, .98f, 5 } },
		{ "Sacks", { 35, 1, .93f, 5 } }, { "Bags", { 12, 0, .98f, 0 } }, { "Box", { 10, .5f, .98f, 5 } }, { "Basket", { 6, 0, .99f, 5 } }, { "Shrub", { 20, .5f, .95f, 10 } },
		{ "BirdHouse", { 15, 1, .97f, 10 } }, { "Deckchair", { 6, 0, .99f, 5 } }, { "LobsterPot", { 10, 0, .98f, 5 } }, { "NetPile", { 20, 0, .95f, 0 } }, { "NetRack", { 25, 1, .94f, 10 } },
		{ "Hay", { 30, .5f, .92f, 5 } }, { "FlowerCart", { 60, 3, .88f, 40 } }, { "NoticeBoard", { 50, 4, .86f, 30 } }, { "Piano", { 180, 9, .66f, 150 } }, { "Phone", { 260, 12, .55f, 140 } }, { "BusStop", { 240, 11, .58f, 120 } } };

	/** Sets from scatter.json are called Bike0~7: the model and a running number. */
	FString StreetKind(const FString& Set)
	{
		FString Kind = Set;
		Set.Split(TEXT("~"), &Kind, nullptr);
		while (Kind.Len() && FChar::IsDigit(Kind[Kind.Len() - 1])) { Kind.LeftChopInline(1); }
		return Kind.StartsWith(TEXT("Box")) ? FString("Box") : Kind;
	}

	struct FStyle { float Saturation, Contrast, Vignette, Grain; FLinearColor Shade, Bright; };
	const FStyle Styles[] = {
		{ 1, 1, .22f, 0, { 1, 1, 1 }, { 1, 1, 1 } },
		{ 1.08f, 1.03f, .35f, .15f, { 1.06f, .98f, .90f }, { 1.08f, 1.0f, .86f } },  // Warm film
		{ .55f, .93f, .55f, .45f, { 1.02f, 1.02f, 1.10f }, { 1.08f, 1.02f, .84f } }, // An old print
		{ 0, 1.12f, .50f, .35f, { 1, 1, 1 }, { 1, 1, 1 } },                         // Black and white
		{ .80f, 1.04f, .30f, 0, { .90f, 1.0f, 1.16f }, { .96f, 1.01f, 1.08f } },     // Winter
		{ 1.35f, 1.06f, .30f, 0, { 1.02f, .92f, 1.18f }, { 1.08f, .97f, 1.05f } } }; // Neon

	/** How the town is lit and coloured at one hour. The hours between two of these are blended. */
	struct FMood
	{
		float Hour;
		FLinearColor Sun, SkyTint;    // Light
		FLinearColor Shade, Bright;   // What the film does to the dark and to the bright parts
		FLinearColor Dome, Mist;      // How bright the sky itself is next to the town, and the colour of the haze over the horizon
		float SkyPower, Haze, Darkest, Brightest, Lift, Saturation; // Darkest and Brightest bound the automatic exposure
	};
	const FMood Moods[] = {
		{ 0.0f, { 1, .60f, .40f }, { .66f, .82f, 1.18f }, { .92f, .98f, 1.12f }, { 1.05f, 1.00f, .94f }, { .95f, 1.0f, 1.1f }, { .009f, .013f, .028f }, 3.0f, 1.6f, -1.9f, -.6f, .20f, 1.08f },
		{ 5.2f, { 1, .60f, .40f }, { .66f, .82f, 1.18f }, { .92f, .98f, 1.12f }, { 1.05f, 1.00f, .94f }, { .95f, 1.0f, 1.1f }, { .009f, .013f, .028f }, 3.0f, 1.6f, -1.9f, -.6f, .20f, 1.08f },
		{ 6.6f, { 1, .86f, .78f }, { 1.00f, .96f, 1.06f }, { .98f, .96f, 1.07f }, { 1.05f, 1.00f, .95f }, { 1.15f, 1.15f, 1.3f }, { .40f, .32f, .31f }, 2.1f, 2.0f, -1.0f, 1.6f, .45f, 1.04f },
		{ 8.0f, { 1, .90f, .80f }, { .98f, .98f, 1.04f }, { .97f, .98f, 1.06f }, { 1.03f, 1.00f, .96f }, { 1.3f, 1.55f, 1.9f }, { .50f, .57f, .68f }, 1.4f, 1.6f, .0f, 2.8f, .50f, 1.06f },
		{ 11.0f, { 1, .95f, .86f }, { .98f, .99f, 1.03f }, { .98f, .99f, 1.04f }, { 1.01f, 1.00f, .99f }, { 1.4f, 1.85f, 2.35f }, { .56f, .76f, 1.0f }, 1.15f, 1.3f, .2f, 3.0f, .50f, 1.08f },
		{ 14.5f, { 1, .94f, .84f }, { .98f, .99f, 1.03f }, { .98f, .99f, 1.04f }, { 1.01f, 1.00f, .99f }, { 1.4f, 1.85f, 2.35f }, { .56f, .76f, 1.0f }, 1.15f, 1.3f, .2f, 3.0f, .50f, 1.08f },
		{ 17.3f, { 1, .85f, .65f }, { .98f, .97f, 1.05f }, { .98f, .97f, 1.07f }, { 1.06f, 1.00f, .92f }, { 1.3f, 1.5f, 1.85f }, { .66f, .62f, .64f }, 1.4f, 1.6f, .0f, 2.8f, .50f, 1.07f },
		{ 19.0f, { 1, .76f, .54f }, { 1.03f, .95f, 1.04f }, { .98f, .96f, 1.08f }, { 1.10f, 1.00f, .87f }, { 1.05f, 1.30f, 1.90f }, { .95f, .55f, .32f }, 1.7f, 2.0f, -.9f, 1.8f, .45f, 1.13f },
		{ 20.2f, { .62f, .70f, .85f }, { .86f, .89f, 1.10f }, { .94f, .96f, 1.07f }, { 1.05f, 1.00f, .94f }, { .80f, 1.40f, 1.75f }, { .17f, .115f, .085f }, 2.4f, 2.0f, -1.8f, .2f, .35f, 1.08f },
		{ 21.2f, { 1, .60f, .40f }, { .66f, .82f, 1.18f }, { .92f, .98f, 1.12f }, { 1.05f, 1.00f, .94f }, { .95f, 1.0f, 1.1f }, { .009f, .013f, .028f }, 3.0f, 1.6f, -1.9f, -.6f, .20f, 1.08f },
		{ 24.0f, { 1, .60f, .40f }, { .66f, .82f, 1.18f }, { .92f, .98f, 1.12f }, { 1.05f, 1.00f, .94f }, { .95f, 1.0f, 1.1f }, { .009f, .013f, .028f }, 3.0f, 1.6f, -1.9f, -.6f, .20f, 1.08f } };

	FMood MoodAt(float Hour)
	{
		int32 i = 1;
		while (i < UE_ARRAY_COUNT(Moods) - 1 && Moods[i].Hour < Hour)
		{
			++i;
		}
		const FMood& A = Moods[i - 1];
		const FMood& B = Moods[i];
		const float T = FMath::SmoothStep(A.Hour, B.Hour, Hour);
		return { Hour, FMath::Lerp(A.Sun, B.Sun, T), FMath::Lerp(A.SkyTint, B.SkyTint, T), FMath::Lerp(A.Shade, B.Shade, T), FMath::Lerp(A.Bright, B.Bright, T), FMath::Lerp(A.Dome, B.Dome, T), FMath::Lerp(A.Mist, B.Mist, T),
			FMath::Lerp(A.SkyPower, B.SkyPower, T), FMath::Lerp(A.Haze, B.Haze, T), FMath::Lerp(A.Darkest, B.Darkest, T), FMath::Lerp(A.Brightest, B.Brightest, T),
			FMath::Lerp(A.Lift, B.Lift, T), FMath::Lerp(A.Saturation, B.Saturation, T) };
	}

	constexpr int32 SplashCount = 90;
	/** Which part of a house's paint goes on a material, going by the material's name. */
	const TCHAR* PaintedAs(const FString& N)
	{
		static const TMap<FString, const TCHAR*> Own = { { "M_Plaster", TEXT("wall") }, { "M_PlasterWorn", TEXT("wall") }, { "M_Trim", TEXT("trim") }, { "M_Concrete", TEXT("stone") }, { "M_Stone", TEXT("stone") },
			{ "M_Sand", TEXT("roof") }, { "M_Slate", TEXT("roof") }, { "M_Cloth", TEXT("awning") }, { "M_Paint", TEXT("door") } };
		if (N.StartsWith(TEXT("M_")))
		{
			return Own.FindRef(N);
		}
		return N.Contains(TEXT("cloth")) ? TEXT("awning") : N.Contains(TEXT("Glass")) || N.Contains(TEXT("Door")) ? nullptr
			: N.Contains(TEXT("Wood")) || N.Contains(TEXT("Green_Trim")) ? TEXT("trim") : N.Contains(TEXT("Building_Trim")) || N.Contains(TEXT("Ornaments")) ? TEXT("stone")
			: N.Contains(TEXT("Bricks")) || N.Contains(TEXT("Stucco")) || N.Contains(TEXT("Sandstone")) ? TEXT("wall") : nullptr;
	}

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

UInstancedStaticMeshComponent* ACity::Finery(const FString& Path, float Cull, const TSharedPtr<FJsonObject>& Paint)
{
	UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!M)
	{
		return nullptr;
	}
	// One set for each colour that this model really shows, so that houses share as much as they can
	FString Key = Path;
	TArray<FString> Looks;
	for (const FStaticMaterial& S : M->GetStaticMaterials())
	{
		const FString N = GetNameSafe(S.MaterialInterface);
		const TArray<TSharedPtr<FJsonValue>>* C = nullptr;
		const TCHAR* Part = PaintedAs(N);
		if (Paint && Part && Paint->TryGetArrayField(Part, C))
		{
			// The scanned brick is yellowish, so its paint leans the other way
			const FLinearColor Lean = N.Contains(TEXT("Building_Bricks")) || N.Contains(TEXT("Building_F_Bricks")) ? FLinearColor(1, 1.12f, 1.55f) : FLinearColor::White;
			const FLinearColor P = FLinearColor((*C)[0]->AsNumber(), (*C)[1]->AsNumber(), (*C)[2]->AsNumber(), 1) * Lean;
			const FString Look = FString::Printf(TEXT("%s %.2f %.2f %.2f"), *N, P.R, P.G, P.B);
			if (!Painted.Contains(Look))
			{
				UMaterialInstanceDynamic* New = UMaterialInstanceDynamic::Create(S.MaterialInterface, this);
				for (const TCHAR* Param : { TEXT("Tint"), TEXT("Albedo_1_ColorOverlay"), TEXT("Color") })
				{
					New->SetVectorParameterValue(Param, P);
				}
				Painted.Add(Look, New);
			}
			Looks.Add(Look);
			Key += Look;
		}
		else
		{
			// Clear glass, so the rooms show behind it. The fire escapes of the Modular Building Set come in bright steel
			Looks.Add(!Paint ? TEXT("") : N.StartsWith(TEXT("MI_Glass")) ? TEXT("/Game/City/Materials/M_Pane.M_Pane")
				: N == TEXT("metal_trim___default") ? TEXT("/Game/ModularBuildingSet/materials/Metal/metal_trim_black.metal_trim_black") : TEXT(""));
		}
	}
	if (TObjectPtr<UInstancedStaticMeshComponent>* Old = Finer.Find(Key))
	{
		return *Old;
	}
	UInstancedStaticMeshComponent* Set = NewObject<UInstancedStaticMeshComponent>(this);
	Set->SetMobility(EComponentMobility::Static);
	Set->SetStaticMesh(M);
	// Roofs, balconies and the like come with boxes to stand on. The packs' models leave that to the plain house underneath
	if (Path.StartsWith(TEXT("/Game/City/")) && M->GetBodySetup() && M->GetBodySetup()->AggGeom.GetElementCount() > 0)
	{
		Set->SetCollisionProfileName("BlockAll");
	}
	else
	{
		Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Set->SetupAttachment(RootComponent);
	const float Size = M->GetBounds().SphereRadius;
	if (Cull > 0 || (Paint && Size < 95))
	{
		const float Far = Cull > 0 ? Cull : FMath::Max(3500.f, Size * 110);
		Set->SetCullDistances(Far * .8f, Far);
	}
	if (Paint && Size < 180)
	{
		Set->bAffectDynamicIndirectLighting = false; // Too small to bounce light that anyone would miss
		Set->bAffectDistanceFieldLighting = false;
	}
	for (int32 i = 0; i < Looks.Num(); ++i)
	{
		if (Looks[i].StartsWith(TEXT("/")))
		{
			Set->SetMaterial(i, LoadObject<UMaterialInterface>(nullptr, *Looks[i]));
		}
		else if (!Looks[i].IsEmpty())
		{
			Set->SetMaterial(i, Painted[Looks[i]]);
		}
	}
	Set->RegisterComponent();
	return Finer.Add(Key, Set);
}

void ACity::Dress()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (FParse::Param(FCommandLine::Get(), TEXT("NLPlain")) || !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/dress.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
	{
		return;
	}
	FString Without; // For finding out what costs how much, such as -Without=TreeGreen,Glass
	FParse::Value(FCommandLine::Get(), TEXT("Without="), Without, false);
	// "K:Dome" is the model Dome from the folder that goes by K. Without a letter it is from Downtown West
	const TSharedPtr<FJsonObject> Roots = Data->GetObjectField(TEXT("roots"));
	auto Path = [&Roots](const FString& Short)
	{
		const bool bLetter = Short.Len() > 2 && Short[1] == TEXT(':');
		const FString Full = Roots->GetStringField(bLetter ? Short.Left(1) : TEXT("")) + (bLetter ? Short.Mid(2) : Short);
		return Full + TEXT(".") + FPaths::GetBaseFilename(Full);
	};
	auto Read = [](const TArray<TSharedPtr<FJsonValue>>& A)
	{
		auto N = [&A](int32 i, double Or) { return A.IsValidIndex(i) ? A[i]->AsNumber() : Or; };
		return FTransform(FRotator(0, N(4, 0), 0), FVector(N(1, 0), N(2, 0), N(3, 0)), FVector(N(5, 1), N(6, N(5, 1)), N(7, N(5, 1))));
	};
	// Street furniture: another model for the same thing. The plain one stays as invisible collision
	for (const auto& [Key, V] : Data->GetObjectField(TEXT("swap"))->Values)
	{
		const FString Name(Key);
		UInstancedStaticMeshComponent* Set = Sets.FindRef(Name);
		const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
		UStaticMesh* M = Set ? LoadObject<UStaticMesh>(nullptr, *Path(A[0]->AsString()), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		if (!M || Without.Contains(Name))
		{
			continue;
		}
		UInstancedStaticMeshComponent* Skin = NewObject<UInstancedStaticMeshComponent>(this);
		Skin->SetMobility(EComponentMobility::Static);
		Skin->SetStaticMesh(M);
		Skin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		// Swaying leaves redraw their shadows every frame. All over town that costs a third of the speed, near the camera a few frames
		Skin->SetWorldPositionOffsetDisableDistance(1800);
		Skin->SetupAttachment(RootComponent);
		Skin->RegisterComponent();
		const FTransform Fit = Read(A);
		for (int32 i = 0; i < Set->GetInstanceCount(); ++i)
		{
			FTransform T;
			Set->GetInstanceTransform(i, T, true);
			Skin->AddInstance(Fit * T, true);
		}
		Set->SetVisibility(false);
		Skins.Add(Name, Skin);
		SkinFit.Add(Name, Fit);
	}
	// Houses: a bare body, and round it the walls, windows and roof that make_dress.py chose for this very lot
	TMap<UInstancedStaticMeshComponent*, TArray<FTransform>> Batches;
	TSet<FString> Missing;
	int32 Lots = 0;
	const bool bFab = LoadObject<UStaticMesh>(nullptr, *Path(Data->GetStringField(TEXT("needs"))), nullptr, LOAD_NoWarn | LOAD_Quiet) != nullptr;
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("lots")))
	{
		const TSharedPtr<FJsonObject> Lot = V->AsObject();
		const FString Name = Lot->GetStringField(TEXT("house"));
		UInstancedStaticMeshComponent* Set = Sets.FindRef(Name);
		UStaticMesh* Bare = bFab && Set ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/City/Kit/SM_%s_Bare.SM_%s_Bare"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		FTransform At;
		if (!Bare || !Set->GetInstanceTransform(Lot->GetIntegerField(TEXT("lot")), At, true))
		{
			continue;
		}
		if (Set->GetStaticMesh() != Bare)
		{
			Set->SetStaticMesh(Bare);
		}
		const TSharedPtr<FJsonObject> Paint = Data->GetObjectField(TEXT("paints"))->GetObjectField(Lot->GetStringField(TEXT("paint")));
		for (const auto& [Piece, Spots] : Lot->GetObjectField(TEXT("parts"))->Values)
		{
			const bool bPaper = FString(Piece).StartsWith(TEXT("T:")); // Posters keep their own colours
			UInstancedStaticMeshComponent* Part = Finery(Path(FString(Piece)), bPaper ? 6000 : 0, bPaper ? nullptr : Paint);
			if (!Part)
			{
				Missing.Add(FString(Piece));
				continue;
			}
			TArray<FTransform>& Batch = Batches.FindOrAdd(Part);
			const bool bLedge = FString(Piece).Contains(TEXT("Cornice")) || FString(Piece).Contains(TEXT("Balustrade")) || FString(Piece).Contains(TEXT("Pediment"));
			for (const TSharedPtr<FJsonValue>& S : Spots->AsArray()) // x y z, yaw, scale x y z, pitch
			{
				const TArray<TSharedPtr<FJsonValue>>& A = S->AsArray();
				auto N = [&A](int32 i, double Or) { return A.IsValidIndex(i) ? A[i]->AsNumber() : Or; };
				Batch.Add(FTransform(FRotator(N(7, 0), N(3, 0), 0), FVector(N(0, 0), N(1, 0), N(2, 0)), FVector(N(4, 1), N(5, N(4, 1)), N(6, N(4, 1)))) * At);
				if (bLedge)
				{
					Ledges.Add({ Batch.Last(), Part->GetStaticMesh()->GetBoundingBox() });
				}
			}
		}
		++Lots;
	}
	int32 Placed = 0;
	for (const auto& [Set, Batch] : Batches)
	{
		Set->AddInstances(Batch, false, true);
		Placed += Batch.Num();
	}
	for (const FString& M : Missing)
	{
		UE_LOG(LogTemp, Display, TEXT("NL3 dress has no %s"), *M);
	}
	for (const auto& [Key, Set] : Finer)
	{
		for (int32 i = 0; i < Set->GetNumMaterials(); ++i)
		{
			if (Without.Contains(TEXT("Glass")) && GetNameSafe(Set->GetMaterial(i)).Contains(TEXT("Glass")))
			{
				Set->SetMaterial(i, UMaterial::GetDefaultMaterial(MD_Surface));
			}
		}
		if (Without.Contains(TEXT("Shadows")))
		{
			Set->SetCastShadow(false);
		}
	}
	UE_LOG(LogTemp, Display, TEXT("NL3 dressed: %d swaps, %d houses, %d pieces in %d sets"), Skins.Num(), Lots, Placed, Finer.Num());
}

int32 ACity::ShowKit()
{
	TArray<FString> Rows;
	FFileHelper::LoadFileToStringArray(Rows, *(FPaths::ProjectSavedDir() / TEXT("kit.txt")));
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		TArray<FString> Names;
		Rows[i].ParseIntoArray(Names, TEXT(" "));
		float X = 0;
		for (const FString& N : Names)
		{
			if (UInstancedStaticMeshComponent* Set = Finery(N + TEXT(".") + FPaths::GetBaseFilename(N)))
			{
				const FBox B = Set->GetStaticMesh()->GetBoundingBox();
				X += -B.Min.Y;
				Set->AddInstance(FTransform(FRotator(0, 90, 0), FVector(-X, i * 6000, 9000)), true); // Fronts look along +Y
				X += B.Max.Y + 60;
			}
			else
			{
				UE_LOG(LogTemp, Display, TEXT("NL3 kit has no %s"), *N);
			}
		}
	}
	return Rows.Num();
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
	Dress();
	Scatter();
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
	Water->bAffectDistanceFieldLighting = false;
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
		D->LightSourceAngle = Index ? 1.4f : 1.7f; // Wider than the real sun and moon, for softer shadow edges
		D->ContactShadowLength = .02f;
		D->MarkRenderStateDirty();
		return L;
	};
	Sun = MakeSun(0);
	Moon = MakeSun(1);
	Air = W->SpawnActor(LoadClass<AActor>(nullptr, TEXT("/Script/Engine.SkyAtmosphere")))->FindComponentByClass<USkyAtmosphereComponent>();
	Fog = W->SpawnActor<AExponentialHeightFog>();
	UExponentialHeightFogComponent* Haze = Fog->GetComponent();
	Haze->SetVolumetricFog(true); // Shafts of sun between the houses, and a halo round every lamp
	Haze->SetVolumetricFogScatteringDistribution(.55f);
	Haze->SetVolumetricFogDistance(9000);
	Haze->SetFogHeightFalloff(.16f);
	Haze->SetSecondFogDensity(.0035f); // A tall, thin layer: the street is crisp, the skyline paler and the hills palest
	Haze->SetSecondFogHeightFalloff(.025f);
	// Clouds from photos, stars and the simulated air. The sky light takes its colours from here
	auto Look = [this](const TCHAR* Name) { return UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/City/Materials/%s.%s"), Name, Name)), this); };
	DomeLook = Look(TEXT("M_Sky"));
	SkyDome = NewObject<UStaticMeshComponent>(this);
	SkyDome->SetupAttachment(RootComponent);
	SkyDome->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	SkyDome->SetMaterial(0, DomeLook);
	SkyDome->SetWorldScale3D(FVector(20000));
	SkyDome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SkyDome->SetCastShadow(false);
	SkyDome->bAffectDistanceFieldLighting = false;
	SkyDome->RegisterComponent();
	CloudShade = Look(TEXT("M_CloudShade"));
	Sun->GetLightComponent()->SetLightFunctionMaterial(CloudShade);

	// Lumen's reflections in the sea miss whatever is off the screen, so the waterfront also gets a real mirror
	const FVector Shore(0, SeaY + 3400, -123.5f);
	SeaSheet = NewObject<UStaticMeshComponent>(this);
	SeaSheet->SetupAttachment(RootComponent);
	SeaSheet->SetStaticMesh(Water->GetStaticMesh());
	SeaSheet->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Mirror.M_Mirror")));
	SeaSheet->SetWorldLocation(Shore);
	SeaSheet->SetWorldScale3D(FVector(300, 110, 1));
	SeaSheet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SeaSheet->SetCastShadow(false);
	SeaSheet->bAffectDistanceFieldLighting = false;
	SeaSheet->RegisterComponent();
	SeaMirror = W->SpawnActorDeferred<APlanarReflection>(APlanarReflection::StaticClass(), FTransform(FQuat::Identity, Shore, FVector(75, 28, 1)));
	UPlanarReflectionComponent* Mirror = SeaMirror->GetPlanarReflectionComponent();
	Mirror->ScreenPercentage = 50;
	Mirror->NormalDistortionStrength = 260;
	Mirror->PrefilterRoughness = .012f;
	Mirror->AngleFromPlaneFadeStart = 45;
	Mirror->AngleFromPlaneFadeEnd = 60;
	Mirror->ShowFlags.SetVolumetricFog(false);
	Mirror->ShowFlags.SetTranslucency(false);
	Mirror->MaxViewDistanceOverride = 24000;
	Mirror->HideComponent(Water);
	Mirror->HideComponent(SeaSheet);
	SeaMirror->FinishSpawning(SeaMirror->GetTransform());

	Sky = W->SpawnActor<ASkyLight>();
	Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
	Sky->GetLightComponent()->bRealTimeCapture = true;
	Sky->GetLightComponent()->MarkRenderStateDirty();

	Post = W->SpawnActor<APostProcessVolume>();
	Post->bUnbound = true;
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_BloomIntensity = S.bOverride_AutoExposureMinBrightness = S.bOverride_AutoExposureMaxBrightness = S.bOverride_AutoExposureBias
		= S.bOverride_MotionBlurAmount = S.bOverride_ColorSaturation = S.bOverride_ColorContrast = S.bOverride_VignetteIntensity
		= S.bOverride_AutoExposureSpeedUp = S.bOverride_AutoExposureSpeedDown = S.bOverride_ColorGainShadows = S.bOverride_ColorGainHighlights
		= S.bOverride_ColorCorrectionShadowsMax = S.bOverride_FilmToe = S.bOverride_FilmSlope = S.bOverride_FilmShoulder = S.bOverride_Sharpen
		= S.bOverride_LocalExposureHighlightContrastScale = S.bOverride_LocalExposureShadowContrastScale = true;
	S.bOverride_FilmGrainIntensity = S.bOverride_MotionBlurMax = S.bOverride_LumenDiffuseColorBoost = S.bOverride_LumenSkylightLeaking = true;
	S.BloomIntensity = .65f;
	S.MotionBlurMax = 3; // Per cent of the screen, so nothing smears far enough to make anyone queasy
	S.ColorContrast = FVector4(1.02, 1.02, 1.02, 1);
	S.ColorCorrectionShadowsMax = .16f;
	// A gentle toe and shoulder, and dark and bright areas brought closer together: nothing is crushed or burnt out
	S.FilmSlope = .84f;
	S.FilmToe = .48f;
	S.FilmShoulder = .30f;
	S.LocalExposureHighlightContrastScale = .72f;
	S.LocalExposureShadowContrastScale = .78f;
	S.LumenDiffuseColorBoost = 1.35f; // Colour that bounces from wall to wall, as in a painted film
	S.LumenSkylightLeaking = .02f;
	S.VignetteIntensity = .22f;
	S.Sharpen = .35f;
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
		L->SetCastShadows(i < 4);
		L->ContactShadowLength = .035f; // The rest at least darken the ground right under a paw or a pot
		L->SetVolumetricScatteringIntensity(1.6f);
		L->RegisterComponent();
		LampPool.Add(L);
	}

	Furnish();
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
	Splashes = NewObject<UInstancedStaticMeshComponent>(this);
	Splashes->SetupAttachment(RootComponent);
	Splashes->SetMobility(EComponentMobility::Movable);
	Splashes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane")));
	Splashes->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Splash.M_Splash")));
	Splashes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Splashes->SetCastShadow(false);
	Splashes->NumCustomDataFloats = 1;
	Splashes->RegisterComponent();
	Start.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), SplashCount);
	Splashes->AddInstances(Start, false, true);
	Splashes->SetVisibility(false);
	for (int32 i = 0; i < SplashCount; ++i)
	{
		SplashAt.Add(FVector4(0, 0, 0, FMath::FRand()));
	}

	MoteLook = Look(TEXT("M_Motes"));
	Motes = NewObject<UInstancedStaticMeshComponent>(this);
	Motes->SetupAttachment(RootComponent);
	Motes->SetMobility(EComponentMobility::Movable);
	Motes->SetStaticMesh(Water->GetStaticMesh());
	Motes->SetMaterial(0, MoteLook);
	Motes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Motes->SetCastShadow(false);
	Motes->SetBoundsScale(400);
	Motes->NumCustomDataFloats = 3;
	Motes->RegisterComponent();
	for (int32 i = 0; i < 260; ++i)
	{
		Motes->AddInstance(FTransform(FRotator(FMath::FRandRange(20.f, 160.f), FMath::FRand() * 360, FMath::FRand() * 360), FVector::ZeroVector, FVector(FMath::FRandRange(.07f, .12f))));
		Motes->SetCustomData(i, TArray<float>{ FMath::FRand(), FMath::FRand(), FMath::FRand() });
	}

	World = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/Materials/MPC_World.MPC_World"));
	ApplySky();
	UE_LOG(LogTemp, Display, TEXT("NL3 city: %d kinds, %d places, %d lamps, %d sardines"), Batches.Num(), Places.Num(), Lamps.Num(), Sardines.Num());
}

void ACity::SetRain(float Amount, bool bNow)
{
	RainWanted = Amount;
	if (bNow)
	{
		Rain = Amount;
		Wet = Amount > 0 ? 1 : 0;
		WeatherTimer = FMath::Max(WeatherTimer, 200.f);
	}
}

void ACity::ApplySky()
{
	Hour = FMath::Fmod(Hour + 24, 24.f);
	const float Arc = (Hour - 6) / 14; // sunrise at six, sunset at eight
	const float Height = FMath::Sin(Arc * PI) * 46; // Never overhead, so there is always a lit side, a shaded side and a long shadow
	NightAmount = 1 - FMath::SmoothStep(-5.f, 7.f, Height);
	const float Gloom = FMath::Clamp(Rain, 0.f, 1.f);
	const FMood Mood = MoodAt(Hour);

	UDirectionalLightComponent* S = CastChecked<UDirectionalLightComponent>(Sun->GetLightComponent());
	Sun->SetActorRotation(FRotator(-Height, -160 + Arc * 140, 0));
	S->SetIntensity(10.f * FMath::SmoothStep(-13.f, -5.f, Height) * (1 - .88f * Gloom)); // After sunset it still lights the sky from below
	S->SetLightColor(Mood.Sun);
	S->SetCastShadows(Height > -1);
	S->SetVolumetricScatteringIntensity(1.5f);
	UDirectionalLightComponent* M = CastChecked<UDirectionalLightComponent>(Moon->GetLightComponent());
	Moon->SetActorRotation(FRotator(-38, 35, 0));
	M->SetIntensity(.34f * NightAmount * (1 - .5f * Gloom));
	M->SetLightColor(FLinearColor(.50f, .68f, 1));
	M->SetCastShadows(NightAmount > .9f);
	Sky->GetLightComponent()->SetIntensity(Mood.SkyPower * (1 + .5f * Gloom));
	Sky->GetLightComponent()->SetLightColor(FMath::Lerp(Mood.SkyTint, FLinearColor(.92f, .98f, 1.06f), .6f * Gloom * (1 - NightAmount)));
	// The photos turn with the sun, which stands at 34 degrees in them
	const float Day = FMath::SmoothStep(-6.f, 12.f, Height);
	DomeLook->SetScalarParameterValue("Turn", FMath::DegreesToRadians(34 - (20 + Arc * 140)));
	DomeLook->SetScalarParameterValue("Dusk", FMath::SmoothStep(-13.f, -3.f, Height) * (1 - FMath::SmoothStep(5.f, 20.f, Height)));
	DomeLook->SetVectorParameterValue("CloudLight", Mood.Sun * 3.4f * Day + FLinearColor(.012f, .017f, .030f) * NightAmount);
	DomeLook->SetVectorParameterValue("DuskLight", FLinearColor(1.0f, .92f, .95f) * FMath::Lerp(.10f, 1.5f, Day));
	DomeLook->SetVectorParameterValue("StormLight", FLinearColor(.94f, .98f, 1.05f) * FMath::Lerp(.020f, 1.15f, Day));
	CloudShade->SetScalarParameterValue("Cover", FMath::SmoothStep(4.f, 16.f, Height) * (1 - Gloom));
	MoteLook->SetVectorParameterValue("Light", Mood.Sun * FMath::Lerp(.03f, 1.6f, Day));

	// Rain comes from a milky sky
	Air->SetMieScatteringScale(FMath::GridSnap(FMath::Lerp(.005f, .035f, Gloom), .001f)); // In steps, because each change rebuilds the sky's tables
	Air->SetAerialPespectiveViewDistanceScale(FMath::GridSnap(FMath::Lerp(Mood.Haze, 6.f, Gloom), .1f));
	UExponentialHeightFogComponent* F = Fog->GetComponent();
	auto Snap = [](float V) { return FMath::GridSnap(V, .05f); };
	const FLinearColor Dome = FMath::Lerp(Mood.Dome, FLinearColor(1, 1, 1), Gloom);
	Air->SetSkyLuminanceFactor(FLinearColor(Snap(Dome.R), Snap(Dome.G), Snap(Dome.B)));
	F->SetFogDensity(FMath::Lerp(.008f, .035f, Gloom));
	F->SetFogInscatteringColor(FMath::Lerp(Mood.Mist, Mood.Mist * FLinearColor(.30f, .30f, .28f), Gloom));

	FPostProcessSettings& P = Post->Settings;
	P.AutoExposureMinBrightness = Mood.Darkest - .5f * Gloom;
	P.AutoExposureMaxBrightness = Mood.Brightest - .8f * Gloom;
	P.AutoExposureBias = Mood.Lift;
	P.ColorSaturation = FVector4(1, 1, 1, Mood.Saturation * (1 - .08f * Gloom));
	P.ColorGainShadows = FVector4(Mood.Shade.R, Mood.Shade.G, Mood.Shade.B, 1);
	P.ColorGainHighlights = FVector4(Mood.Bright.R, Mood.Bright.G, Mood.Bright.B, 1);
	const FStyle& Y = Styles[Style];
	P.ColorSaturation.W *= Y.Saturation;
	P.ColorContrast = FVector4(1, 1, 1, 1.02f * Y.Contrast);
	P.ColorGainShadows *= FVector4(Y.Shade.R, Y.Shade.G, Y.Shade.B, 1);
	P.ColorGainHighlights *= FVector4(Y.Bright.R, Y.Bright.G, Y.Bright.B, 1);
	P.VignetteIntensity = Y.Vignette;
	P.FilmGrainIntensity = Y.Grain;

	UKismetMaterialLibrary::SetScalarParameterValue(this, World, "Night", NightAmount);
	UKismetMaterialLibrary::SetScalarParameterValue(this, World, "Wet", Wet);
	UKismetMaterialLibrary::SetScalarParameterValue(this, World, "Rain", Gloom);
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
	TickBroken(DeltaSeconds);
	TickRooms();
	LampTimer -= DeltaSeconds;
	if (LampTimer < 0)
	{
		LampTimer = .25f;
		TickLamps();
	}
	TickRain(DeltaSeconds);
	TickAir();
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
void ACity::SetBlur(float Amount)
{
	Post->Settings.MotionBlurAmount = Amount;
}

void ACity::SetStyle(int32 Index)
{
	Style = Index % UE_ARRAY_COUNT(Styles);
	ApplySky();
}

/** Petals, fireflies and the mirror on the sea, which is only worth its price near the water. */
void ACity::TickAir()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	const bool bNear = bMirror && Eye.Y > SeaY - 5200 && Eye.Z > -60 && Rain < .5f;
	if (SeaSheet->IsVisible() != bNear)
	{
		SeaSheet->SetVisibility(bNear);
		SeaMirror->GetPlanarReflectionComponent()->SetVisibility(bNear);
	}
	FHitResult Roof;
	const bool bOut = Rain < .9f && !GetWorld()->LineTraceSingleByChannel(Roof, Eye, Eye + FVector(0, 0, 2500), ECC_WorldStatic);
	if (Motes->IsVisible() != bOut)
	{
		Motes->SetVisibility(bOut);
	}
	Motes->SetWorldLocation(Eye);
	MoteLook->SetVectorParameterValue("Centre", FLinearColor(Eye));
}

void ACity::Focus(float Distance, float Blur)
{
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_DepthOfFieldFocalDistance = S.bOverride_DepthOfFieldFstop = S.bOverride_DepthOfFieldSensorWidth = Distance > 0;
	S.DepthOfFieldFocalDistance = Distance;
	S.DepthOfFieldFstop = 2.4f / FMath::Max(.1f, Blur);
	S.DepthOfFieldSensorWidth = 60; // A big film camera, or the wide lens would blur nothing
}

bool ACity::Knock(const FHitResult& Hit, FVector Velocity, float& Damage, float& Kept, int32& Price)
{
	UInstancedStaticMeshComponent* Set = Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
	const FString* Name = Set ? Sets.FindKey(Set) : nullptr;
	const FStreetKind* K = Name ? StreetKinds.Find(StreetKind(*Name)) : nullptr;
	FBroken B;
	if (!K || !Set->GetInstanceTransform(Hit.Item, B.At, true))
	{
		return false;
	}
	B.Kind = *Name;
	UStaticMesh* Look = Set->GetStaticMesh();
	FTransform Fit = FTransform::Identity;
	Set->RemoveInstance(Hit.Item);
	if (UInstancedStaticMeshComponent* Skin = Skins.FindRef(B.Kind))
	{
		Skin->RemoveInstance(Hit.Item);
		Look = Skin->GetStaticMesh();
		Fit = SkinFit[B.Kind];
	}
	if (B.Kind == "Lamp")
	{
		for (int32 i = Lamps.Num() - 1; i >= 0; --i)
		{
			if (FVector::Dist2D(Lamps[i], B.At.GetLocation()) < 200)
			{
				B.Lights.Add(Lamps[i]);
				Lamps.RemoveAt(i);
			}
		}
		LampTimer = 0;
	}

	// The same model flies off. It hits the city, but never the cars or the characters
	AActor* Bit = GetWorld()->SpawnActor<AActor>();
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(Bit);
	Bit->SetRootComponent(M);
	M->SetMobility(EComponentMobility::Movable);
	M->SetStaticMesh(Look);
	M->SetWorldTransform(Fit * FTransform(B.At.GetRotation(), B.At.GetLocation() + FVector(0, 0, 12), B.At.GetScale3D()));
	M->SetCollisionProfileName("Debris");
	M->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	M->RegisterComponent();
	M->SetMassOverrideInKg(NAME_None, K->Mass);
	M->SetSimulatePhysics(true);
	const float Speed = Velocity.Size2D();
	M->SetPhysicsLinearVelocity(Velocity * .75f + FVector(0, 0, FMath::Min(420.f, 120 + Speed * .16f)));
	M->SetPhysicsAngularVelocityInDegrees((FVector::UpVector ^ Velocity.GetSafeNormal2D()) * FMath::Min(260.f, Speed * .16f) + FMath::VRand() * 40);
	Bit->SetLifeSpan(14);

	for (int32 i = 0; i < 4; ++i)
	{
		Puff(B.At.GetLocation() + FMath::VRand() * 40 + FVector(0, 0, 50), FLinearColor(.45f, .42f, .38f), .9f);
	}
	Damage = K->Damage;
	Kept = K->Kept;
	Price = K->Price;
	Broken.Add(B);
	return true;
}

bool ACity::FLedge::Hides(FVector From, FVector To) const
{
	const FVector A = At.InverseTransformPosition(From), B = At.InverseTransformPosition(To);
	return !Box.IsInsideOrOn(B) && (Box.IsInsideOrOn(A) || FMath::LineBoxIntersection(Box, A, B, B - A));
}

TArray<ACity::FLedge> ACity::LedgesNear(FVector P, float Reach) const
{
	return Ledges.FilterByPredicate([&](const FLedge& L) { return FVector::DistSquared(L.At.GetLocation(), P) < Reach * Reach; });
}

FTransform ACity::NearestLamp(FVector To) const
{
	FTransform Best = FTransform::Identity, T;
	float Least = MAX_flt;
	const TObjectPtr<UInstancedStaticMeshComponent>* Set = Sets.Find("Lamp");
	for (int32 i = 0; Set && i < (*Set)->GetInstanceCount(); ++i)
	{
		(*Set)->GetInstanceTransform(i, T, true);
		const float Far = FVector::Dist2D(T.GetLocation(), To);
		if (Far < Least)
		{
			Least = Far;
			Best = T;
		}
	}
	return Best;
}

void ACity::TickBroken(float DeltaSeconds)
{
	SprayTime -= DeltaSeconds;
	const bool bSpray = SprayTime <= 0;
	if (bSpray)
	{
		SprayTime = .1f;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FVector Eye = FVector::ZeroVector;
	FRotator Look;
	if (PC)
	{
		PC->GetPlayerViewPoint(Eye, Look);
	}
	for (int32 i = Broken.Num() - 1; i >= 0; --i)
	{
		FBroken& B = Broken[i];
		B.Age += DeltaSeconds;
		if (bSpray && B.Kind == "Hydrant" && B.Age < 9)
		{
			Puff(B.At.GetLocation() + FVector(0, 0, 40), FLinearColor(.70f, .86f, .95f), .8f, FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 520));
		}
		if (PC && B.Age > 90 && FVector::Dist2D(Eye, B.At.GetLocation()) > 9000)
		{
			// The council has been round while nobody was looking
			Sets[B.Kind]->AddInstance(B.At, true);
			if (UInstancedStaticMeshComponent* Skin = Skins.FindRef(B.Kind))
			{
				Skin->AddInstance(SkinFit[B.Kind] * B.At, true);
			}
			Lamps.Append(B.Lights);
			Broken.RemoveAt(i);
		}
	}
}

void ACity::TickLamps()
{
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
	Splashes->SetVisibility(bOn);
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
		Splashes->SetVisibility(false);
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

	// Rings where drops land, in front of the camera
	Now.Reset();
	for (int32 i = 0; i < SplashCount; ++i)
	{
		FVector4& P = SplashAt[i];
		P.W += DeltaSeconds / .30f;
		if (P.W >= 1)
		{
			P.W = 0;
			const FVector Over = Eye + Look.RotateVector(FVector(FMath::FRandRange(150.f, 1500.f), FMath::FRandRange(-900.f, 900.f), 0)) * FVector(1, 1, 0) + FVector(0, 0, 500);
			FHitResult Ground;
			const bool bHit = i < SplashCount * Rain && GetWorld()->LineTraceSingleByChannel(Ground, Over, Over - FVector(0, 0, 2600), ECC_WorldStatic) && Ground.ImpactNormal.Z > .9f;
			P = FVector4(bHit ? Ground.ImpactPoint + FVector(0, 0, 1.2f) : FVector(0, 0, -9000), 0);
		}
		Now.Add(FTransform(FQuat::Identity, FVector(P), FVector(.03f + .13f * P.W)));
		Splashes->SetCustomDataValue(i, 0, P.W);
	}
	Splashes->BatchUpdateInstancesTransforms(0, Now, true, true, true);
}
