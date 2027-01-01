#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USoundWave;

/** A record from the music stall. Id is the piece, for ANLGame::PlayRecord and Save->Playing. */
struct FRecord
{
	const TCHAR *Id, *Name, *Help;
	int32 Price;
};
extern const TArray<FRecord> Records;

/** Plays the sounds in /Game/Audio by name. */
namespace NLSound
{
	extern float Effects, Music; // Volumes from the settings screen

	USoundWave* Find(const FString& Name);
	void Play(const UObject* World, const FString& Name, float Volume = 1, float Pitch = 1);
	/** A sound in the world. A name ending in # picks one of the numbered versions 1 to 3. */
	void At(const UObject* World, const FString& Name, FVector Where, float Volume = 1, float Pitch = 1);
	/** An animal says something without words. Who is a character, the player ("You") or a species, such as Leo or Dog. Mood is Greet, Ask, Annoyed, Scared, Happy, Sleepy, Angry or Hurt. One animal has to finish before it speaks again. */
	void Voice(const UObject* World, const FString& Who, const TCHAR* Mood, FVector Where, float Volume = 1);
	/** The same in both ears, for scenes, the radio and menus. */
	void Say(const UObject* World, const FString& Who, const TCHAR* Mood, float Volume = 1);
	/** Guesses the mood of a written line from how it ends. */
	const TCHAR* MoodOf(const FString& Who, const FString& Line);
	/** Starts a looping sound at zero volume. Without an owner component it plays in both ears. */
	UAudioComponent* Loop(AActor* Owner, const FString& Name, USceneComponent* On);
}
