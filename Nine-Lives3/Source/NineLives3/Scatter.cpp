// Everything that only has to be looked at: paving, plants, market goods, boats. Content/Data/scatter.json says what goes where.
#include "City.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

void ACity::Scatter()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/scatter.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
	{
		return;
	}
	const bool bPlain = FParse::Param(FCommandLine::Get(), TEXT("NLPlain"));
	FString Without; // For finding out what costs how much, such as -Bare=Turf,Setts
	FParse::Value(FCommandLine::Get(), TEXT("Bare="), Without, false);
	TArray<FString> Bare;
	Without.ParseIntoArray(Bare, TEXT(","));
	const TSharedPtr<FJsonObject> Roots = Data->GetObjectField(TEXT("roots"));
	// "Kit:Setts0" is a model of our own. Models from the packs may be missing, and -NLPlain pretends that they are
	auto Load = [&](const FString& Short) -> UStaticMesh*
	{
		FString Root, Name;
		if (!Short.Split(TEXT(":"), &Root, &Name) || (bPlain && Root != TEXT("Kit")))
		{
			return nullptr;
		}
		const FString Path = Roots->GetStringField(Root) + Name;
		return LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetBaseFilename(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	// The plain trees and bushes keep their collision, and new ones stand in the same places
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("hide")))
	{
		for (UInstancedStaticMeshComponent* Set : { Sets.FindRef(V->AsString()).Get(), Skins.FindRef(V->AsString()).Get() })
		{
			if (Set)
			{
				Set->SetVisibility(false);
			}
		}
	}
	int32 Kinds = 0, Count = 0, Missing = 0;
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("sets")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		const FString Name = O->GetStringField(TEXT("model"));
		if (Bare.ContainsByPredicate([&](const FString& B) { return Name.Contains(B); }))
		{
			continue;
		}
		UStaticMesh* M = Load(Name);
		FString Other;
		if (!M && O->TryGetStringField(TEXT("or"), Other))
		{
			M = Load(Other);
		}
		if (!M)
		{
			++Missing;
			continue;
		}
		auto Number = [&O](const TCHAR* Key, double Or) { double N = Or; O->TryGetNumberField(Key, N); return N; };
		const bool bSolid = Number(TEXT("solid"), 0) > 0;
		const float Cull = Number(TEXT("cull"), 0);
		UInstancedStaticMeshComponent* Set = NewObject<UInstancedStaticMeshComponent>(this);
		Set->SetMobility(EComponentMobility::Static);
		Set->SetStaticMesh(M);
		Set->SetCollisionProfileName(bSolid ? TEXT("BlockAll") : TEXT("NoCollision"));
		Set->SetWorldPositionOffsetDisableDistance(1500); // Swaying leaves redraw their shadows every frame, so only those near the camera move
		Set->SetCastShadow(Number(TEXT("shadow"), 1) > 0);
		if (Cull > 0)
		{
			Set->SetCullDistances(Cull * .8f, Cull);
		}
		if (Cull > 0 && Cull <= 6000) // Too small to matter for bounced light
		{
			Set->SetAffectDistanceFieldLighting(false);
		}
		Set->SetupAttachment(RootComponent);
		Set->RegisterComponent();
		const TArray<TSharedPtr<FJsonValue>>* Tint = nullptr;
		if (O->TryGetArrayField(TEXT("tint"), Tint))
		{
			const FLinearColor C((*Tint)[0]->AsNumber(), (*Tint)[1]->AsNumber(), (*Tint)[2]->AsNumber(), 1);
			for (int32 i = 0; i < Set->GetNumMaterials(); ++i)
			{
				Set->CreateDynamicMaterialInstance(i)->SetVectorParameterValue("Tint", C);
			}
		}
		// Five numbers each: x, y, z, yaw, scale. Or nine: x, y, z, yaw, pitch, roll and a scale for every axis
		const TArray<TSharedPtr<FJsonValue>>& A = O->GetArrayField(TEXT("at"));
		const int32 Step = Number(TEXT("each"), 5);
		TArray<FTransform> At;
		At.Reserve(A.Num() / Step);
		for (int32 i = 0; i + Step <= A.Num(); i += Step)
		{
			auto N = [&A, i](int32 k) { return A[i + k]->AsNumber(); };
			At.Add(FTransform(Step == 9 ? FRotator(N(4), N(3), N(5)) : FRotator(0, N(3), 0), FVector(N(0), N(1), N(2)), Step == 9 ? FVector(N(6), N(7), N(8)) : FVector(N(4))));
		}
		Set->AddInstances(At, false, true);
		if (bSolid)
		{
			Sets.Add(FString::Printf(TEXT("%s~%d"), *M->GetName().Replace(TEXT("SM_"), TEXT("")), Kinds), Set); // So that cars can knock them over
		}
		++Kinds;
		Count += At.Num();
	}
	UE_LOG(LogTemp, Display, TEXT("NL3 scattered: %d kinds, %d things, %d kinds missing"), Kinds, Count, Missing);
}
