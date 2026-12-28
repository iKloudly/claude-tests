#pragma once

#include "CoreMinimal.h"

/** Languages, in the order Settings offers them. */
enum class ETongue : uint8 { English, Korean, Count };

/**
 * Translates on-screen text just before it is measured or drawn, so the game's own logic only ever sees English.
 * Content/Data/ko.json holds whole lines, names, and patterns such as "Fined ${0}".
 */
namespace Tongue
{
	void Choose(ETongue Wanted);
	bool IsKorean();
	/** Text in the chosen language. Anything without a translation comes back unchanged. */
	FString Tr(const FString& English);
	bool HasHangul(const FString& T);
	/** Lines drawn in Korean mode that had no translation, for the self-tests. */
	const TSet<FString>& Missing();
}
