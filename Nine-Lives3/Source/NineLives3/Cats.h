#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** The six playable cats. Biscuit is the baseline, so every multiplier is 1 for him. */
struct FCatKind
{
	const TCHAR *Name, *Breed, *Bio, *Good, *Bad, *Ability, *AbilityHelp;
	float Speed, Climb, Health, Claws, Stealth, Drive, Cooldown, Lasts, Voice;
};
extern const FCatKind CatKinds[6];

struct FGadgetKind
{
	const TCHAR *Name, *Help;
	int32 Pack; // How many a refill gives. 0 means it never runs out
	float Wait;
};
extern const FGadgetKind GadgetKinds[4];

/** Keyboard and mouse bindings, which the settings screen can change. */
struct FKeyBind
{
	FName Action;
	const TCHAR* Label;
	FKey Default, Key;
};
TArray<FKeyBind>& KeyBinds();
FKey KeyFor(FName Action);
FString KeyName(FName Action);
