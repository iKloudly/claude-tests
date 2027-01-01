#include "NLSound.h"

#include "Cats.h"
#include "PlayerCat.h"
#include "Town.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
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

	/** Whose recordings somebody speaks with, and how far they are shifted. */
	struct FThroat
	{
		const TCHAR* Bank;
		float Pitch;
	};

	static FThroat ThroatOf(const UObject* World, const FString& Who)
	{
		static const TMap<FString, FThroat> Cast = {
			{ "Biscuit", { TEXT("Cat"), 1.04f } }, { "Duchess", { TEXT("Cat"), .92f } }, { "Shadow", { TEXT("Kit"), .8f } }, { "Tank", { TEXT("Tom"), .92f } }, { "Miso", { TEXT("Miso"), 1 } }, { "Pharaoh", { TEXT("Cat"), 1.1f } },
			{ "Munji", { TEXT("Munji"), 1 } }, { "Leo", { TEXT("Leo"), 1 } }, { "Matcha", { TEXT("Cat"), 1.08f } }, { "Latte", { TEXT("Kit"), .9f } },
			{ "Olive", { TEXT("Cat"), .85f } }, { "Mabel", { TEXT("Cat"), .97f } }, { "Wrench", { TEXT("Tom"), 1.1f } }, { "Bit", { TEXT("Kit"), .95f } }, { "Rocco", { TEXT("Tom"), .98f } },
			{ "Tin", { TEXT("Tom"), .88f } }, { "Fiddle", { TEXT("Cat"), 1.06f } }, { "Dime", { TEXT("Mouse"), 1.1f } }, { "Rookie", { TEXT("Yap"), .92f } }, { "Wax", { TEXT("Yap"), .85f } }, { "Button", { TEXT("Kit"), 1.18f } }, { "Mum", { TEXT("Cat"), .95f } },
			{ "Barks", { TEXT("Big"), .9f } }, { "Knuckles", { TEXT("Big"), .83f } },
			{ "Tofu", { TEXT("Cat"), 1.02f } }, { "Hotteok", { TEXT("Tom"), 1.04f } }, { "Mochi", { TEXT("Kit"), .88f } }, { "Tuna", { TEXT("Cat"), .89f } }, { "Sundae", { TEXT("Tom"), .86f } }, { "Barley", { TEXT("Dog"), 1.04f } }, { "Potato", { TEXT("Mouse"), .94f } },
			{ "TownCat", { TEXT("Cat"), 1 } }, { "Dog", { TEXT("Dog"), 1 } }, { "PoliceDog", { TEXT("Dog"), .94f } }, { "Bulldog", { TEXT("Big"), 1 } }, { "Mouse", { TEXT("Mouse"), 1 } }, { "Raccoon", { TEXT("Raccoon"), 1 } } };
		if (const FThroat* T = Cast.Find(Who))
		{
			return *T;
		}
		// Anybody else has the voice of their kind, at a pitch that comes from their name
		static TMap<FString, FThroat> Met;
		if (const FThroat* T = Met.Find(Who))
		{
			return *T;
		}
		for (TActorIterator<AFolk> F(World->GetWorld()); F; ++F)
		{
			if (F->Title == Who && Cast.Contains(F->Species))
			{
				FThroat T = Cast[F->Species];
				T.Pitch *= .88f + (GetTypeHash(Who) % 27) * .01f;
				return Met.Add(Who, T);
			}
		}
		return { TEXT("Cat"), 1 };
	}

	/** Every take of one mood. Loaded once and kept, so that nothing is read from disk in the middle of a fight. */
	static const TArray<USoundWave*>& Takes(const FString& Bank, const FString& Mood)
	{
		static TMap<FString, TArray<USoundWave*>> All;
		const FString Key = Bank + Mood;
		if (const TArray<USoundWave*>* T = All.Find(Key))
		{
			return *T;
		}
		TArray<USoundWave*> Found;
		for (int32 i = 1; i < 40 && FPackageName::DoesPackageExist(FString::Printf(TEXT("/Game/Audio/S_V_%s%d"), *Key, i)); ++i)
		{
			if (USoundWave* S = Find(FString::Printf(TEXT("V_%s%d"), *Key, i)))
			{
				S->AddToRoot();
				Found.Add(S);
			}
		}
		return All.Add(Key, Found);
	}

	static void Speak(const UObject* World, FString Who, const TCHAR* Mood, const FVector* Where, float Volume)
	{
		const UWorld* W = World ? World->GetWorld() : nullptr;
		const APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
		if (!PC)
		{
			return;
		}
		const bool bYou = Who == "You";
		if (bYou)
		{
			const APlayerCat* Cat = Cast<APlayerCat>(PC->GetPawn());
			Who = CatKinds[Cat ? Cat->CatIndex : 0].Name;
		}
		FVector Ear, Front, Right;
		PC->GetAudioListenerPosition(Ear, Front, Right);
		if (Where && FVector::Dist(*Where, Ear) > 3800)
		{
			return;
		}
		const FString M = Mood;
		const bool bUrgent = M == "Hurt" || M == "Angry" || M == "Scared";
		// One mouth cannot say two things, and a crowd is not a choir. Strangers of a kind are told apart by where they stand
		static TMap<FString, double> Quiet;
		static TArray<double> Busy;
		const double Now = FPlatformTime::Seconds();
		const FString Mouth = Where && !bYou ? FString::Printf(TEXT("%s %d %d"), *Who, int32(Where->X / 200), int32(Where->Y / 200)) : Who;
		Busy.RemoveAll([Now](double End) { return End < Now; });
		if (Now < Quiet.FindRef(Mouth) || (Busy.Num() >= (bUrgent ? 6 : 4) && Where && !bYou))
		{
			return;
		}
		const FThroat T = ThroatOf(World, Who);
		// Mice and raccoons have fewer moods, and the nearest one does
		static const TMap<FString, FString> Near = { { "Happy", "Greet" }, { "Sleepy", "Ask" }, { "Angry", "Annoyed" }, { "Hurt", "Scared" }, { "Greet", "Greet" }, { "Ask", "Ask" }, { "Annoyed", "Annoyed" }, { "Scared", "Scared" } };
		FString Key = M;
		if (Takes(T.Bank, Key).IsEmpty())
		{
			const FString* Next = Near.Find(M);
			Key = Next ? *Next : TEXT("Greet");
		}
		const TArray<USoundWave*>& Pool = Takes(T.Bank, Key);
		if (Pool.IsEmpty())
		{
			return;
		}
		// People with a shared bank keep to a few takes of their own, so two of them never sound alike for long
		const bool bOwn = Who == T.Bank || Who == "TownCat" || Who == "PoliceDog" || Who == "Bulldog";
		const int32 Few = bOwn ? Pool.Num() : FMath::Min(5, Pool.Num()), First = bOwn ? 0 : GetTypeHash(Who) % Pool.Num();
		static TMap<FString, int32> Before; // The last take of each pool, whoever said it
		int32& Last = Before.FindOrAdd(FString(T.Bank) + Key, -1);
		int32 i = 0;
		do
		{
			i = (First + FMath::RandHelper(Few)) % Pool.Num();
		} while (i == Last && Few > 1);
		Last = i;
		const float Pitch = T.Pitch * FMath::FRandRange(.96f, 1.04f);
		Volume *= 1.6f; // Over the music and the street
		const double Ends = Now + Pool[i]->Duration / Pitch;
		Busy.Add(Ends);
		if (Quiet.Num() > 200)
		{
			Quiet.Reset();
		}
		Quiet.Add(Mouth, bUrgent ? Now + .35 : Ends + (bYou ? .05 : .8));
		if (Where)
		{
			UGameplayStatics::PlaySoundAtLocation(World, Pool[i], *Where, Volume * Effects, Pitch, 0, Fade());
		}
		else
		{
			UGameplayStatics::PlaySound2D(World, Pool[i], Volume * Effects, Pitch, 0, nullptr, nullptr, true);
		}
		UE_LOG(LogTemp, Verbose, TEXT("NL3VOICE %s %s %s"), *Who, *M, *Pool[i]->GetName());
	}

	void Voice(const UObject* World, const FString& Who, const TCHAR* Mood, FVector Where, float Volume)
	{
		Speak(World, Who, Mood, &Where, Volume);
	}

	void Say(const UObject* World, const FString& Who, const TCHAR* Mood, float Volume)
	{
		Speak(World, Who, Mood, nullptr, Volume);
	}

	const TCHAR* MoodOf(const FString& Who, const FString& Line)
	{
		const FString L = Line.TrimEnd();
		const bool bGrumpy = Who == "Barks" || Who == "Knuckles";
		if (L.EndsWith(TEXT("?")) || L.EndsWith(TEXT("?)"))) { return TEXT("Ask"); }
		if (L.EndsWith(TEXT("!")) || L.EndsWith(TEXT("!)"))) { return bGrumpy ? TEXT("Angry") : TEXT("Happy"); }
		if (L.StartsWith(TEXT("...")) || L.EndsWith(TEXT("..."))) { return Who == "Leo" ? TEXT("Sleepy") : TEXT("Annoyed"); }
		return bGrumpy ? TEXT("Annoyed") : TEXT("Greet");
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
