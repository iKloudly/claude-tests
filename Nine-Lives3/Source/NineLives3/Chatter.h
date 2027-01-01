#pragma once

#include "CoreMinimal.h"

struct FLine;

/** Everything in Content/Data/chatter.json: small talk, what things do, and what the characters of the kindnesses say. */
namespace Chatter
{
	struct FSaid
	{
		FString Who, Text, Mood, Gives;
		TArray<FString> When; // All of these have to hold
		bool bRare = false;
	};
	const TArray<FSaid>& People();
	const TArray<FSaid>& Things();
	/** The lines of a scene, in order. */
	TArray<FLine> Scene(const FString& Key);
	/** One of the short things somebody calls out at such a moment. */
	FString Bit(const FString& Who, const FString& When);
}
