#pragma once

#include "CoreMinimal.h"

class UAudioComponent;
class USoundWave;

/** Plays the sounds in /Game/Audio by name. */
namespace NLSound
{
	extern float Effects, Music; // Volumes from the settings screen

	USoundWave* Find(const FString& Name);
	void Play(const UObject* World, const FString& Name, float Volume = 1, float Pitch = 1);
	/** A sound in the world. A name ending in # picks one of the numbered versions 1 to 3. */
	void At(const UObject* World, const FString& Name, FVector Where, float Volume = 1, float Pitch = 1);
	/** Starts a looping sound at zero volume. Without an owner component it plays in both ears. */
	UAudioComponent* Loop(AActor* Owner, const FString& Name, USceneComponent* On);
}
