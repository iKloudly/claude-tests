// Furnishes the rooms the player can walk into, from Content/Data/rooms.json. tools/make_rooms.py writes that file.
#include "City.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	using FNumbers = TArray<TSharedPtr<FJsonValue>>;

	float Num(const FNumbers& A, int32 i, float Or = 0) { return A.IsValidIndex(i) ? float(A[i]->AsNumber()) : Or; }

	/** "Sofa" is one of our own models. Anything with a slash is a full path. */
	UStaticMesh* RoomModel(const FString& Name)
	{
		const FString Path = Name.StartsWith(TEXT("/")) ? Name : TEXT("/Game/City/Rooms/SM_") + Name;
		return LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

/** Everything is placed from the middle of the front door, with X pointing out into the street, Y to the right and centimetres above the pavement. */
void ACity::Furnish()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/rooms.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 cannot read rooms.json"));
		return;
	}
	const bool bPlain = FParse::Param(FCommandLine::Get(), TEXT("NLPlain"));
	int32 Models = 0, Lights = 0, Boxes = 0;
	for (const auto& [Key, V] : Data->Values)
	{
		const FString Name(Key);
		UInstancedStaticMeshComponent* House = Sets.FindRef(Name);
		FTransform Room;
		if (!House || !House->GetInstanceTransform(0, Room, true))
		{
			continue;
		}
		const TSharedPtr<FJsonObject> R = V->AsObject();
		for (const TSharedPtr<FJsonValue>& L : R->GetArrayField(TEXT("lights")))
		{
			RoomLight(Room, *L->AsObject());
			++Lights;
		}
		bool bFine = !bPlain;
		for (const TSharedPtr<FJsonValue>& N : R->GetArrayField(TEXT("needs")))
		{
			bFine = bFine && RoomModel(N->AsString());
		}
		if (!bFine)
		{
			// The old furniture, which needs nothing from the packs
			UInstancedStaticMeshComponent* Set = NewObject<UInstancedStaticMeshComponent>(this);
			Set->SetMobility(EComponentMobility::Static);
			Set->SetStaticMesh(Kit(TEXT("Fit") + Name));
			Set->SetCollisionProfileName("BlockAll");
			Set->SetupAttachment(RootComponent);
			Set->RegisterComponent();
			Set->AddInstance(Room, true);
			continue;
		}
		for (const TSharedPtr<FJsonValue>& W : R->GetArrayField(TEXT("set")))
		{
			const TSharedPtr<FJsonObject> O = W->AsObject();
			UStaticMesh* M = RoomModel(O->GetStringField(TEXT("mesh")));
			if (!M)
			{
				UE_LOG(LogTemp, Display, TEXT("NL3 rooms: %s has no %s"), *Name, *O->GetStringField(TEXT("mesh")));
				continue;
			}
			double Cull = 4200;
			bool bShadow = true, bSolid = false;
			O->TryGetNumberField(TEXT("cull"), Cull);
			O->TryGetBoolField(TEXT("shadow"), bShadow);
			O->TryGetBoolField(TEXT("solid"), bSolid);
			auto Make = [&](UStaticMesh* Mesh, bool bCast)
			{
				UInstancedStaticMeshComponent* S = NewObject<UInstancedStaticMeshComponent>(this);
				S->SetMobility(EComponentMobility::Static);
				S->SetStaticMesh(Mesh);
				S->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				S->SetCastShadow(bCast);
				S->SetCullDistances(Cull * .85f, Cull);
				S->SetupAttachment(RootComponent);
				S->RegisterComponent();
				return S;
			};
			UInstancedStaticMeshComponent* Set = Make(M, bShadow);
			UStaticMesh* ClearModel = RoomModel(O->GetStringField(TEXT("mesh")) + TEXT("_Clear")); // Glass and fire, which Nanite cannot draw
			UInstancedStaticMeshComponent* Clear = ClearModel ? Make(ClearModel, false) : nullptr;
			const TSharedPtr<FJsonObject>* Tints = nullptr;
			if (O->TryGetObjectField(TEXT("tint"), Tints)) // Material name: parameter, r, g, b
			{
				for (int32 i = 0; i < Set->GetNumMaterials(); ++i)
				{
					for (const auto& [Part, C] : (*Tints)->Values)
					{
						if (GetNameSafe(Set->GetMaterial(i)).Contains(FString(Part)))
						{
							const FNumbers& A = C->AsArray();
							Set->CreateDynamicMaterialInstance(i)->SetVectorParameterValue(*A[0]->AsString(), FLinearColor(Num(A, 1), Num(A, 2), Num(A, 3), 1));
						}
					}
				}
			}
			for (const TSharedPtr<FJsonValue>& P : O->GetArrayField(TEXT("at")))
			{
				const FNumbers& A = P->AsArray(); // x y z, yaw, scale x y z, pitch, roll
				const float S = Num(A, 4, 1);
				const FTransform T = FTransform(FRotator(Num(A, 7), Num(A, 3), Num(A, 8)), FVector(Num(A, 0), Num(A, 1), Num(A, 2)), FVector(S, Num(A, 5, S), Num(A, 6, S))) * Room;
				Set->AddInstance(T, true);
				if (Clear)
				{
					Clear->AddInstance(T, true);
				}
				++Models;
				if (bSolid)
				{
					const FBox B = M->GetBoundingBox();
					RoomBox(FTransform(T.GetRotation(), T.TransformPosition(B.GetCenter())), B.GetExtent() * T.GetScale3D().GetAbs());
					++Boxes;
				}
			}
		}
		for (const TSharedPtr<FJsonValue>& W : R->GetArrayField(TEXT("boxes")))
		{
			const FNumbers& A = W->AsArray(); // Middle, full size, yaw
			RoomBox(FTransform(FRotator(0, Num(A, 6), 0), FVector(Num(A, 0), Num(A, 1), Num(A, 2))) * Room, FVector(Num(A, 3), Num(A, 4), Num(A, 5)) / 2);
			++Boxes;
		}
	}
	if (UStaticMesh* Door = bPlain ? nullptr : RoomModel(TEXT("VaultDoor")); Door && Sets.Contains("VaultDoor"))
	{
		Sets["VaultDoor"]->SetStaticMesh(Door);
	}
	UE_LOG(LogTemp, Display, TEXT("NL3 rooms: %d models, %d lights, %d boxes"), Models, Lights, Boxes);
}

void ACity::RoomBox(const FTransform& At, FVector Extent)
{
	UBoxComponent* B = NewObject<UBoxComponent>(this);
	B->SetupAttachment(RootComponent);
	B->SetMobility(EComponentMobility::Static);
	B->SetBoxExtent(Extent.ComponentMax(FVector(1)));
	B->SetWorldLocationAndRotation(At.GetLocation(), At.GetRotation());
	B->SetCollisionProfileName("BlockAll");
	B->RegisterComponent();
}

void ACity::RoomLight(const FTransform& Room, const FJsonObject& O)
{
	const FNumbers &P = O.GetArrayField(TEXT("at")), &C = O.GetArrayField(TEXT("colour"));
	const FNumbers* Spot = nullptr; // pitch, yaw, half the angle of the cone
	const float Power = O.GetNumberField(TEXT("power"));
	double Reach = 900, Size = 12, Flicker = 0, Day = 1;
	bool bShadow = false;
	O.TryGetNumberField(TEXT("reach"), Reach);
	O.TryGetNumberField(TEXT("size"), Size);
	O.TryGetNumberField(TEXT("flicker"), Flicker);
	O.TryGetNumberField(TEXT("day"), Day);
	O.TryGetBoolField(TEXT("shadow"), bShadow);
	UPointLightComponent* L;
	if (O.TryGetArrayField(TEXT("spot"), Spot))
	{
		USpotLightComponent* S = NewObject<USpotLightComponent>(this);
		S->SetOuterConeAngle(Num(*Spot, 2, 40));
		S->SetInnerConeAngle(Num(*Spot, 2, 40) * .55f);
		L = S;
	}
	else
	{
		L = NewObject<UPointLightComponent>(this);
	}
	L->SetupAttachment(RootComponent);
	L->SetMobility(EComponentMobility::Movable);
	L->SetIntensityUnits(ELightUnits::Candelas);
	L->SetIntensity(Power);
	L->SetLightColor(FLinearColor(Num(C, 0), Num(C, 1), Num(C, 2)));
	L->SetAttenuationRadius(Reach);
	L->SetSourceRadius(Size);
	L->SetSoftSourceRadius(Size * 1.5f);
	L->SetCastShadows(bShadow);
	const FRotator Aim = Spot ? FRotator(Num(*Spot, 0), Num(*Spot, 1), 0) : FRotator::ZeroRotator;
	L->SetWorldLocationAndRotation(Room.TransformPosition(FVector(Num(P, 0), Num(P, 1), Num(P, 2))), Room.GetRotation() * Aim.Quaternion());
	L->RegisterComponent();
	Rooms.Add(L);
	RoomState.Add({ Power, float(Flicker), float(Day) });
}

/** Lights the rooms near the camera. The others cost nothing. */
void ACity::TickRooms()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC)
	{
		return;
	}
	FVector Eye;
	FRotator Look;
	PC->GetPlayerViewPoint(Eye, Look);
	const float T = GetWorld()->GetTimeSeconds();
	for (int32 i = 0; i < Rooms.Num(); ++i)
	{
		const FRoomState& S = RoomState[i];
		const float Far = FVector::Dist(Rooms[i]->GetComponentLocation(), Eye);
		const float Near = 1 - FMath::SmoothStep(2600.f, 3400.f, Far);
		const float Daylight = S.Day < 1 ? FMath::Lerp(1.f, S.Day, NightAmount) : 1; // Light from a window goes with the sun
		const float Power = S.Power * Near * Daylight * FMath::Lerp(1.f, .3f, NightAmount); // The exposure opens up at night
		Rooms[i]->SetVisibility(Power > .01f);
		if (Power > .01f)
		{
			Rooms[i]->SetIntensity(Power * (1 + S.Flicker * (FMath::PerlinNoise1D(T * 3.1f + i * 7) + .5f * FMath::PerlinNoise1D(T * 8.3f + i * 3))));
		}
	}
}
