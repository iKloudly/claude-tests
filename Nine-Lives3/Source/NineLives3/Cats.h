#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

/** The six playable cats. Biscuit is the baseline, so every multiplier is 1 for him. */
struct FCatKind
{
	const TCHAR *Name, *Breed, *Bio, *Good, *Bad, *Ability, *AbilityHelp;
	float Speed, Climb, Health, Claws, Stealth, Drive, Cooldown, Lasts;
};
extern const FCatKind CatKinds[6];

struct FGadgetKind
{
	const TCHAR *Name, *Help;
	int32 Pack; // How many a refill gives. 0 means it never runs out
	float Wait;
};
extern const FGadgetKind GadgetKinds[4];

/** What the milk bar serves. Each treat lasts a few minutes, one at a time. */
enum class ETreat : uint8 { None, Coffee, Matcha, Tteokbokki, Count };
struct FTreat
{
	const TCHAR *Name, *Help, *Short;
	int32 Price;
};
extern const FTreat Treats[int32(ETreat::Count)];

/** Food and drink, to eat now or to keep in the bag under its name. */
struct FGood
{
	const TCHAR *Name, *Help, *Lasts;
	int32 Price, Pic;
	ETreat Treat;
	float Seconds, Heal;
};
extern const TArray<FGood> Goods;

/** What the smith does. Saved by its Id, and read wherever it makes a difference. */
struct FUpgrade
{
	const TCHAR *Id, *Name, *Help;
	int32 Price, Pic;
};
extern const TArray<FUpgrade> Upgrades;

/** Clothes that go together, cheaper than one by one. */
struct FOutfit
{
	const TCHAR *Name, *Help;
	const TCHAR* Wear[3];
};
extern const TArray<FOutfit> Outfits;

/** Things to wear, one for the head, one for the eyes and one for the neck. */
struct FWear
{
	const TCHAR *Name, *Mesh; // The save remembers it by its mesh
	int32 Slot, Price;
};
extern const TArray<FWear> Wears;

/** Something to put on the roof at Olive's. In and Side are measured from the front of the building. */
struct FPiece
{
	const TCHAR *Name, *Mesh;
	int32 Price;
	float In, Side, Yaw, Reach;
	const TCHAR* Prompt; // What the Use key does beside it, if anything
};
extern const TArray<FPiece> Pieces;
extern const TArray<FPiece> RoomPieces; // For the room at Olive's, measured the same way

/** What bites off the pier. */
struct FCatch
{
	const TCHAR *Name, *Help;
	float Odds;
	int32 Price;
	float Speed; // How fast it swims about on the line
	bool bNight;
};
extern const TArray<FCatch> Catches;

/** A page of the travel album: a holiday photo, staged somewhere in town. */
struct FPage
{
	const TCHAR *Name, *Hint, *Caption;
	const TCHAR* Place; // Empty for any rooftop
	float Reach, From, To; // Hours, and To may be past midnight
	const TCHAR* Wear; // Something the cat has to have on
	const TCHAR* With; // Somebody who has to be near
};
extern const TArray<FPage> Pages;

struct FCarPaint
{
	const TCHAR* Name;
	FLinearColor Colour;
};
extern const TArray<FCarPaint> CarPaints;

/** Keyboard and mouse bindings, which the settings screen can change. */
struct FKeyBind
{
	FName Action;
	const TCHAR* Label;
	FKey Default, Key;
};
TArray<FKeyBind>& KeyBinds();
FKey KeyFor(FName Action);
/** The last thing pressed was on a gamepad, so prompts name its buttons. */
extern bool bPadLast;
FString KeyLabel(const FKey& K);
FString KeyName(FName Action);
