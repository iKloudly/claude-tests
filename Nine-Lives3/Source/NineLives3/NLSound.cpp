#include "NLSound.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace NLSound
{
	float Effects = .8f, Music = .55f;

	static USoundAttenuation* Fade()
	{
		static TWeakObjectPtr<USoundAttenuation> A;
		if (!A.IsValid())
		{
			A = NewObject<USoundAttenuation>();
			A->AddToRoot();
			A->Attenuation.AttenuationShapeExtents = FVector(260);
			A->Attenuation.FalloffDistance = 3600;
			A->Attenuation.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		}
		return A.Get();
	}

	USoundWave* Find(const FString& Name)
	{
		FString N = Name;
		if (N.EndsWith(TEXT("#")))
		{
			N = N.LeftChop(1) + FString::FromInt(FMath::RandRange(1, 3));
		}
		USoundWave* S = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/S_%s.S_%s"), *N, *N));
		if (!S)
		{
			UE_LOG(LogTemp, Error, TEXT("NL3 missing sound: %s"), *N);
		}
		return S;
	}

	void Play(const UObject* World, const FString& Name, float Volume, float Pitch)
	{
		if (USoundWave* S = Find(Name))
		{
			UGameplayStatics::PlaySound2D(World, S, Volume * Effects, Pitch);
		}
	}

	void At(const UObject* World, const FString& Name, FVector Where, float Volume, float Pitch)
	{
		if (USoundWave* S = Find(Name))
		{
			UGameplayStatics::PlaySoundAtLocation(World, S, Where, Volume * Effects, Pitch * FMath::FRandRange(.94f, 1.06f), 0, Fade());
		}
	}

	UAudioComponent* Loop(AActor* Owner, const FString& Name, USceneComponent* On)
	{
		UAudioComponent* A = NewObject<UAudioComponent>(Owner);
		A->SetSound(Find(Name));
		A->bAutoActivate = false;
		A->bAllowSpatialization = On != nullptr;
		if (On)
		{
			A->SetupAttachment(On);
			A->AttenuationSettings = Fade();
		}
		else
		{
			A->bIsUISound = true; // keeps music going while the game is paused
		}
		A->RegisterComponent();
		A->SetVolumeMultiplier(.001f);
		A->Play();
		return A;
	}
}
