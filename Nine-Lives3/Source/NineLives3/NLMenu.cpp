// Everything drawn while the game waits: the title, saves, lists, the big map, the album and the ending.
#include "NLHud.h"

#include "CanvasItem.h"
#include "Cats.h"
#include "City.h"
#include "Engine/Canvas.h"
#include "Engine/Texture2D.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Tongue.h"
#include "Town.h"

using namespace Hue;

namespace
{
	float Ease(float T, float Power = 3) { return FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(T, 0.f, 1.f), Power); }

	FString HoursPlayed(float Seconds)
	{
		const int32 Minutes = FMath::FloorToInt(Seconds / 60);
		return FString::Printf(TEXT("%d:%02d"), Minutes / 60, Minutes % 60);
	}
}

void ANLHud::Heading(const FString& T, EIcon I, const FString& Under)
{
	const float In = Ease(Age * 3.5f);
	Alpha = In;
	Shift.X = -36 * (1 - In);
	Disc(152, 108, 40, Coral);
	Icon(I, 152, 108, 50, Cream);
	Words(T, 214, Under.IsEmpty() ? 68 : 38, 64, Cream, EAlign::Left, true, true, W - 300);
	if (!Under.IsEmpty())
	{
		Words(Under, 217, 131, 25, Dim(Cream, .78f));
	}
	Alpha = 1;
	Shift.X = 0;
}

/** The list of things to choose from, with a pill that glides to the chosen one. Tells the game where each row is, for the mouse. */
void ANLHud::Rows(float X, float Y, float RW, float Step, float Size, int32 From)
{
	if (Game->HasCards()) { From = FirstRow; }
	TArray<FMenuItem>& Items = Game->Items;
	const int32 Pick = Game->Pick;
	const float High = Step - 6, T = GetWorld()->GetRealTimeSeconds();
	if (Pick < From || !Items.IsValidIndex(Pick))
	{
		PickY = -1;
	}
	else
	{
		const float To = Y + (Pick - From) * Step;
		PickY = PickY < 0 ? To : FMath::FInterpTo(PickY, To, Dt, 24);
		const float In = Ease(Age * 4);
		Alpha = In * (Items[Pick].bOn ? 1 : .45f);
		Shade(X, PickY + 5, RW, High, 26, .45f);
		Round(X, PickY, RW, High, FMath::Min(High / 2, 22.f), Coral);
		Round(X + 6, PickY + 5, RW - 12, High * .40f, FMath::Min(High / 4, 14.f), Dim(White, .10f)); // A little light from above
		Alpha = 1;
	}
	const bool bCards = Game->HasCards();
	const int32 End0 = bCards ? FMath::Min(Items.Num(), FirstRow + (Game->Screen == EScreen::Wardrobe ? 13 : 12)) : Items.Num();
	if (bCards)
	{
		for (FMenuItem& M : Items) { M.Area.Init(); }
		if (End0 < Items.Num()) { Icon(EIcon::Arrow, X + RW / 2, Y + (End0 - From) * Step + 8, -20, Dim(Cream, .7f)); }
		if (From > 0) { Icon(EIcon::Arrow, X + RW / 2, Y - 9, 20, Dim(Cream, .7f)); }
	}
	for (int32 i = From; i < End0; ++i)
	{
		FMenuItem& M = Items[i];
		const float Top = Y + (i - From) * Step, Mid = Top + High / 2, In = Ease(Age * 4 - (i - From) * .07f);
		const bool bPick = i == Pick;
		M.Area = FBox2D(FVector2D(X, Top) * S, FVector2D(X + RW, Top + High) * S);
		Alpha = In;
		Shift.X = -26 * (1 - In);
		const bool bFull = M.bOn && !M.bDim;
		const FLinearColor C = bFull ? Cream : Dim(Cream, bPick ? .8f : .42f), Soft = bPick ? Cream : bFull ? Gold : Dim(Gold, .4f);
		float TextX = X + 24;
		if (!M.Face.IsEmpty())
		{
			Avatar(M.Face, X + 16 + High * .40f, Mid, High * .39f);
			TextX = X + 32 + High * .82f;
		}
		else if (M.Swatch.A > 0)
		{
			Disc(X + 36, Mid, High * .32f, Cream);
			Disc(X + 36, Mid, High * .27f, M.Swatch);
			TextX = X + 68;
		}
		else if (M.Pic >= 0)
		{
			DrawGood(M, X + 18 + Size * .62f, Mid, High * .92f);
			TextX = X + 34 + Size * 1.25f;
		}
		else if (M.Icon != EIcon::None)
		{
			Icon(M.Icon, X + 18 + Size * .62f, Mid, Size * 1.25f, bPick ? Cream : M.bOn ? Dim(Cream, .72f) : Dim(Cream, .30f));
			TextX = X + 34 + Size * 1.25f;
		}
		const float End = X + RW - 24, ValueSize = Size * .86f;
		float Taken = 0;
		if (M.Switch >= 0)
		{
			const float SW = High * .92f, SH = High * .52f, SX = End - SW;
			Round(SX, Mid - SH / 2, SW, SH, SH / 2, M.Switch ? (bPick ? Ink : Teal) : Dim(Deep, .55f));
			Disc(M.Switch ? SX + SW - SH / 2 : SX + SH / 2, Mid, SH * .38f, M.Switch ? Cream : Dim(Cream, .55f));
			Taken = SW + 20;
		}
		else if (M.Part >= 0)
		{
			Words(M.Value, End, Mid - ValueSize * .62f, ValueSize, C, EAlign::Right, false, false);
			Bar(End - 300, Mid - 5, 210, 10, M.Part, bPick ? Cream : Gold, Dim(Deep, .5f));
			Disc(End - 300 + FMath::Max(5.f, 210 * M.Part), Mid, 11, Cream);
			Taken = 320;
		}
		else if (!M.Value.IsEmpty())
		{
			const bool bKeys = Game->Screen == EScreen::Keys, bWait = Game->Capture == i;
			if (bWait)
			{
				Taken = Words(TEXT("press a key"), End, Mid - ValueSize * .62f, ValueSize, Dim(Cream, .6f + .4f * FMath::Sin(T * 7)), EAlign::Right) + 20;
			}
			else if (bKeys)
			{
				const float KW = KeyCap(M.Value, 0, 0, Size * .92f, false);
				KeyCap(M.Value, End - KW, Mid - Size * .56f, Size * .92f);
				Taken = KW + 20;
			}
			else
			{
				const float Push = M.Nudge ? 30 : 0;
				const float VW = Words(M.Value, End - Push, Mid - ValueSize * .62f, ValueSize, Soft, EAlign::Right, false, false, RW * .45f);
				if (M.Nudge)
				{
					Icon(EIcon::Next, End - 8, Mid, 24, Dim(Cream, bPick ? 1 : .4f));
					Icon(EIcon::Back, End - Push - VW - 22, Mid, 24, Dim(Cream, bPick ? 1 : .4f));
				}
				Taken = VW + Push * 2 + 20;
			}
		}
		Words(M.Label, TextX, Mid - Size * .62f, Size, C, EAlign::Left, false, false, End - Taken - TextX);
	}
	Alpha = 1;
	Shift.X = 0;
}

/** What the chosen thing is, on paper beside the list. */
void ANLHud::DrawHelp(float X, float Y, float HW)
{
	if (!Game->Items.IsValidIndex(Game->Pick))
	{
		return;
	}
	const FMenuItem& M = Game->Items[Game->Pick];
	if (M.Help.IsEmpty())
	{
		return;
	}
	const float In = Ease(Age * 3.5f - .3f);
	Alpha = In;
	Shift.X = 40 * (1 - In);
	const bool bFace = !M.Face.IsEmpty();
	const float Left = X + (bFace ? 190 : 126), Inner = X + HW - 40 - Left;
	const TArray<FString> Lines = Wrap(M.Help, 27, Inner);
	const float High = FMath::Max(bFace ? 210.f : 150.f, 112 + Lines.Num() * 37.f);
	Sheet(X, Y, HW, High, 32);
	if (bFace)
	{
		Avatar(M.Face, X + 104, Y + High / 2, 68);
	}
	else if (M.Swatch.A > 0)
	{
		Disc(X + 68, Y + 66, 34, White);
		Disc(X + 68, Y + 66, 30, M.Swatch);
	}
	else
	{
		Disc(X + 68, Y + 66, 34, Coral);
		Icon(M.Icon == EIcon::None ? EIcon::Paw : M.Icon, X + 68, Y + 66, 42, Cream);
	}
	Words(M.Label, Left, Y + 28, 36, Script, EAlign::Left, true, false, Inner);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		Words(Lines[i], Left, Y + 80 + i * 37, 27, Dim(Script, .88f), EAlign::Left, false, false);
	}
	Alpha = 1;
	Shift.X = 0;
}

/** A picture of something on the shelves, or its icon if it has none. */
void ANLHud::DrawGood(const FMenuItem& M, float X, float Y, float Size)
{
	if (M.Pic < 0 || !Wares || !Wares->GetResource())
	{
		Icon(M.Icon == EIcon::None ? EIcon::Paw : M.Icon, X, Y, Size * .62f, Cream);
		return;
	}
	const FVector2D Part(1 / 8.f, 1 / 4.f), At((M.Pic % 8) * Part.X, M.Pic / 8 * Part.Y);
	FCanvasTileItem Item((FVector2D(X - Size / 2, Y - Size / 2) + Shift) * S, Wares->GetResource(), FVector2D(Size, Size) * S, At, At + Part, FLinearColor(1, 1, 1, Alpha * (M.bDim ? .72f : 1)));
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

/** Everything worth knowing before the money is gone: what it does, how long, where it goes, and how many there are already. */
void ANLHud::DrawCard(float X, float Y, float CW)
{
	if (!Game->Items.IsValidIndex(Game->Pick)) { return; }
	FMenuItem& M = Game->Items[Game->Pick];
	if (M.Help.IsEmpty() && M.Goes.IsEmpty()) { return; }
	const float In = Ease(Age * 3.5f - .3f);
	Alpha = In;
	Shift.X = 40 * (1 - In);
	const bool bSlim = CW < 700;
	const float Pic = bSlim ? 112 : 190, Left = X + Pic + 72, Inner = X + CW - 40 - Left;
	const TArray<FString> Lines = Wrap(M.Help, 26, Inner);
	struct FFact { EIcon I; FString T; FLinearColor C; };
	TArray<FFact> Facts;
	if (!M.Lasts.IsEmpty()) { Facts.Add({ EIcon::Clock, M.Lasts, Teal }); }
	if (!M.Goes.IsEmpty()) { Facts.Add({ EIcon::Present, M.Goes, Of(0x8F74BF) }); }
	if (M.Own >= 0) { Facts.Add({ EIcon::Paw, FString::Printf(TEXT("You own %d"), M.Own), Of(0xE08A3C) }); }
	const float Head = FMath::Max(Pic + 76, 116 + Lines.Num() * 36.f), Buttons = M.Do1.IsEmpty() ? 0 : 92, High = Head + Facts.Num() * 48 + Buttons + 18;
	Sheet(X, Y, CW, High, 34);
	Round(X + 36, Y + 36, Pic, Pic, 30, Of(0x4A3B5C));
	Cell(EIcon::Glow, X + 36, Y + 36, Pic, Pic, Dim(Gold, .30f));
	DrawGood(M, X + 36 + Pic / 2, Y + 36 + Pic / 2, Pic * .92f);
	Words(M.Label, Left, Y + 32, 38, Script, EAlign::Left, true, false, Inner);
	for (int32 i = 0; i < Lines.Num(); ++i) { Words(Lines[i], Left, Y + 98 + i * 36, 26, Dim(Script, .88f), EAlign::Left, false, false); }
	float K = Y + Head;
	for (const FFact& F : Facts)
	{
		Disc(X + 60, K + 19, 19, F.C);
		Icon(F.I, X + 60, K + 19, 24, Cream);
		Words(F.T, X + 94, K + 3, 25, Script, EAlign::Left, false, false, CW - 130);
		K += 48;
	}
	M.Area1.Init();
	M.Area2.Init();
	if (!M.Do1.IsEmpty())
	{
		// The two keys are buttons as well
		const bool bTwo = bool(M.Act2), bPoor = M.Price > Game->Save->Money;
		const float BW = bTwo ? (CW - 88) / 2 : CW - 72, BY = K + 12;
		auto Button = [&](float BX, const FString& Cap, const FString& T, FLinearColor C, FBox2D& Area, bool bGrey)
		{
			Round(BX, BY + 4, BW, 62, 24, Dim(Script, .28f));
			Round(BX, BY, BW, 62, 24, bGrey ? Of(0x9B8F9F) : C);
			const float CapW = KeyCap(Cap, BX + 18, BY + 18, 21);
			const float Cost = M.Price > 0 && !bGrey && &Area == &M.Area1 ? Words(FString::Printf(TEXT("$%d"), M.Price), BX + BW - 22, BY + 15, 25, Cream, EAlign::Right, false, false) + 14 : 0;
			Words(T, BX + 34 + CapW, BY + 15, 25, Cream, EAlign::Left, false, false, BW - CapW - 52 - Cost);
			Area = FBox2D(FVector2D(BX, BY) * S, FVector2D(BX + BW, BY + 62) * S);
		};
		Button(X + 36, bPadLast ? TEXT("A") : TEXT("Enter"), bPoor ? FString::Printf(TEXT("$%d short"), M.Price - Game->Save->Money) : M.Do1, Coral, M.Area1, bPoor);
		const bool bPoor2 = bPoor && Game->Screen != EScreen::Music; // Listening costs nothing
		if (bTwo) { Button(X + 52 + BW, bPadLast ? TEXT("X") : TEXT("F"), bPoor2 ? FString::Printf(TEXT("$%d short"), M.Price - Game->Save->Money) : M.Do2, Teal, M.Area2, bPoor2); }
	}
	Alpha = 1;
	Shift.X = 0;
}

/** Whoever minds the shop has something to say about it. */
void ANLHud::DrawKeeper(float X, float Y, float KW)
{
	const float In = Ease(Age * 3 - .5f), Pop0 = Ease(Game->RemarkAge * 5);
	const bool bFace = !Game->Keeper.IsEmpty();
	const float Left = bFace ? 150 : 34;
	const TArray<FString> Lines = Wrap(Game->Remark, 26, KW - Left - 40);
	const float High = FMath::Max(112.f, (bFace ? 62 : 34) + Lines.Num() * 36.f);
	Alpha = In;
	Shift.Y = 24 * (1 - In);
	Glass(X, Y, KW, High, 32, .84f);
	if (bFace)
	{
		Avatar(Game->Keeper, X + 80, Y + High / 2, 46 + 3 * (1 - Pop0));
		Words(Game->Keeper, X + Left, Y + 14, 25, FMath::Lerp(ColourOf(Game->Keeper), Cream, .3f), EAlign::Left, true, false);
	}
	Alpha = In * Pop0;
	for (int32 i = 0; i < Lines.Num(); ++i) { Words(Lines[i], X + Left, Y + (bFace ? 50 : High / 2 - Lines.Num() * 18) + i * 36, 26, Cream, EAlign::Left, false, false); }
	Alpha = 1;
	Shift.Y = 0;
}

/** How far this save has come, beside the pause menu. */
void ANLHud::DrawProgress(float X, float Y, float PW)
{
	const UNLSave* G = Game->Save;
	const float In = Ease(Age * 3.5f - .2f);
	Alpha = In;
	Shift.X = 40 * (1 - In);
	Sheet(X, Y, PW, 606, 34);
	const FString Name = CatKinds[FMath::Clamp(G->CatIndex, 0, 5)].Name;
	Avatar(Name, X + 100, Y + 100, 60);
	Words(Name, X + 188, Y + 46, 48, Script, EAlign::Left, true, false);
	Icon(EIcon::Heart, X + 202, Y + 126, 28, Coral);
	Words(FString::FromInt(G->Lives), X + 224, Y + 110, 26, Script, EAlign::Left, false, false);
	Icon(EIcon::Coin, X + 284, Y + 126, 28, Of(0xD9962A));
	const float Cash = Words(FString::Printf(TEXT("$%d"), G->Money), X + 306, Y + 110, 26, Script, EAlign::Left, false, false);
	Icon(EIcon::Clock, X + 346 + Cash, Y + 126, 28, Teal);
	Words(HoursPlayed(G->Played), X + 368 + Cash, Y + 110, 26, Script, EAlign::Left, false, false);
	struct FCount { EIcon I; const TCHAR* Name; int32 Got, All; FLinearColor C; };
	int32 Side = 0;
	for (int32 i = 0; i < Game->Story->Quests.Num(); ++i) { Side += Game->Story->QuestDone(i); }
	const FCount Counts[] = {
		{ EIcon::Star, TEXT("Story"), FMath::Min(G->Mission, int32(Tale::Count)), int32(Tale::Count), Of(0xE39A24) },
		{ EIcon::Friends, TEXT("Side quests"), Side, Game->Story->Quests.Num(), Pink },
		{ EIcon::Fish, TEXT("Golden sardines"), FMath::CountBits(uint64(uint32(G->Sardines))), Game->City->Sardines.Num(), Gold },
		{ EIcon::Book, TEXT("Travel album"), G->Album.Num(), Pages.Num(), Of(0x8F74BF) },
		{ EIcon::Flag, TEXT("Kinds of fish caught"), G->Caught.Num(), Catches.Num(), Teal } };
	float K = Y + 206;
	for (const FCount& Q : Counts)
	{
		const float Part = Q.All ? float(Q.Got) / Q.All : 0;
		Disc(X + 66, K + 20, 25, Q.C);
		Icon(Part >= 1 ? EIcon::Tick : Q.I, X + 66, K + 20, 31, Cream);
		Words(Q.Name, X + 108, K - 7, 26, Script, EAlign::Left, false, false);
		Words(FString::Printf(TEXT("%d of %d"), Q.Got, Q.All), X + PW - 44, K - 5, 24, Dim(Script, .72f), EAlign::Right, false, false);
		Bar(X + 108, K + 31, PW - 152, 10, Part * Ease(Age * 1.4f - .3f), Q.C, Dim(Script, .13f));
		K += 76;
	}
	Alpha = 1;
	Shift.X = 0;
}

void ANLHud::DrawTitle()
{
	// Shade the left so the words stand out against any sky
	Cell(EIcon::Fade, 0, 0, FMath::Min(W * .72f, 1350.f), H, Dim(Deep, .86f), FVector2D(.02f, .1f), FVector2D(.98f, .9f));
	Cell(EIcon::Vignette, 0, 0, W, H, Dim(Deep, .5f), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	const float T = GetWorld()->GetRealTimeSeconds(), In = Ease(Age * 1.3f);
	const float Size = FMath::Min(178.f, 178 * W / 1920);
	Alpha = In;
	Shift.Y = -30 * (1 - In);
	const float Wide = Measure(TEXT("NINE LIVES"), Size, true).X;
	Sticker(TEXT("NINE LIVES"), 124, 124, Size, Cream, EAlign::Left, 8);
	Sticker(TEXT("3"), 124 + Wide + 40, 112 + 5 * FMath::Sin(T * 1.6f), Size * 1.16f, Coral, EAlign::Left, 9);
	Words(TEXT("The Crown Sardine"), 134, 330, 52, Gold, EAlign::Left, true);
	const float Demo = Measure(TEXT("Demo"), 22).X + 34, After = 134 + Measure(TEXT("The Crown Sardine"), 52, true).X + 24;
	Round(After, 343, Demo, 38, 19, Teal);
	Words(TEXT("Demo"), After + Demo / 2, 348, 22, Cream, EAlign::Centre, false, false);
	Shift.Y = 0;
	Alpha = 1;
	Rows(124, 520, 420, 84, 38);
	if (bPadLast)
	{
		Hints({ { TEXT("A"), TEXT("Choose") } }, 134, H - 88, EAlign::Left);
	}
	else
	{
		Hints({ { TEXT("Enter"), TEXT("Choose") } }, 134, H - 88, EAlign::Left);
	}
}

void ANLHud::DrawSlots()
{
	Heading(TEXT("Choose a save"), EIcon::Book);
	if (Peeked.Num() != 3 || Age < Dt * 1.5f)
	{
		Peeked.Reset();
		for (int32 i = 0; i < 3; ++i) { Peeked.Add(ANLGame::Peek(i)); }
	}
	const float X = 112, CW = FMath::Min(W - 224, 980.f), High = 164;
	for (int32 i = 0; i < 3 && i < Game->Items.Num(); ++i)
	{
		FMenuItem& M = Game->Items[i];
		const UNLSave* G = Peeked[i];
		const float Y = 204 + i * (High + 18), In = Ease(Age * 4 - i * .3f);
		const bool bPick = i == Game->Pick;
		M.Area = FBox2D(FVector2D(X, Y) * S, FVector2D(X + CW, Y + High) * S);
		Alpha = In;
		Shift.X = -40 * (1 - In);
		if (bPick)
		{
			Shade(X, Y + 8, CW, High, 60, .7f);
			Round(X - 6, Y - 6, CW + 12, High + 12, 34, Coral);
			Round(X, Y, CW, High, 28, Of(0x2B2036));
		}
		else
		{
			Glass(X, Y, CW, High, 28, .72f);
		}
		if (!G)
		{
			Disc(X + 92, Y + High / 2, 52, Dim(Cream, .12f));
			Icon(EIcon::Paw, X + 92, Y + High / 2, 58, Dim(Cream, bPick ? .9f : .4f));
			Words(M.Label, X + 176, Y + High / 2 - 25, 38, Dim(Cream, bPick ? 1 : .75f), EAlign::Left, true, false);
			continue;
		}
		const FString Name = CatKinds[FMath::Clamp(G->CatIndex, 0, 5)].Name;
		Avatar(Name, X + 92, Y + High / 2, 58);
		Words(Name, X + 176, Y + 24, 42, Cream, EAlign::Left, true, false);
		Words(G->Mission >= Tale::Count ? FString(TEXT("Story finished")) : FString::Printf(TEXT("Mission %d of 9"), G->Mission + 1), X + CW - 36, Y + 34, 27, Gold, EAlign::Right, false, false);
		for (int32 k = 0; k < Tale::Count; ++k)
		{
			const float SW = (CW - 212 - 8 * (Tale::Count - 1)) / Tale::Count;
			Round(X + 176 + k * (SW + 8), Y + 84, SW, 10, 5, k < G->Mission ? Gold : Dim(Cream, .16f));
		}
		Icon(EIcon::Heart, X + 189, Y + 126, 27, Coral);
		Words(FString::FromInt(G->Lives), X + 211, Y + 111, 24, Cream, EAlign::Left, false, false);
		Icon(EIcon::Coin, X + 275, Y + 126, 27, Gold);
		const float Cash = Words(FString::Printf(TEXT("$%d"), G->Money), X + 297, Y + 111, 24, Cream, EAlign::Left, false, false);
		Icon(EIcon::Clock, X + 341 + Cash, Y + 126, 27, Mint);
		Words(HoursPlayed(G->Played), X + 363 + Cash, Y + 111, 24, Cream, EAlign::Left, false, false);
	}
	Alpha = 1;
	Shift.X = 0;
	Rows(X, 204 + 3 * (High + 18) + 10, 520, 58, 27, 3);
}

void ANLHud::DrawWholeMap()
{
	const float In = Ease(Age * 4), Side = 412, Scale = FMath::Min(H / 31400, (W - Side - 20) / 34600) * (.94f + .06f * In);
	const FVector2D Centre(-Side / 2 / Scale, 2800);
	Alpha = In;
	DrawMap(0, 0, W, H, Centre, Scale, true);
	auto At = [&](float X, float Y) { return FVector2D(W / 2, H / 2) + (FVector2D(X, Y) - Centre) * Scale; };
	struct FLabel { const TCHAR *Text, *Place; float X, Y; }; // Beside the place, so that it does not cover the door
	static const FLabel Labels[] = { { TEXT("Olive's Rooms"), TEXT("Home"), 0, -1700 }, { TEXT("Garage"), TEXT("Garage"), 0, -1700 }, { TEXT("Milk Bar"), TEXT("MilkBar"), 0, 900 }, { TEXT("Nine Bit Arcade"), TEXT("Arcade"), 0, -1000 },
		{ TEXT("Litterbox Market"), TEXT("Market"), 0, -500 }, { TEXT("First Fidelity Fur"), TEXT("Bank"), 0, -900 }, { TEXT("Fountain Park"), TEXT("Park"), -600, 1300 }, { TEXT("The Pier"), TEXT("Pier"), 2300, -900 }, { TEXT("Beach"), TEXT("Beach"), -3300, -150 } };
	for (const FLabel& L : Labels)
	{
		const FVector Door = Game->City->Place(L.Place).Pos;
		const FVector2D Q = At(Door.X + L.X, Door.Y + L.Y);
		const float Wide = Measure(L.Text, 23, true).X + 30;
		Shade(Q.X - Wide / 2, Q.Y - 13, Wide, 36, 18, .40f);
		Round(Q.X - Wide / 2, Q.Y - 18, Wide, 37, 18, Dim(Paper, .95f));
		Words(L.Text, Q.X, Q.Y - 14, 23, Script, EAlign::Centre, true, false);
	}
	Cell(EIcon::Vignette, 0, 0, W, H, Dim(Script, .55f), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	Shift.X = -40 * (1 - In);
	Sheet(30, 30, Side - 40, H - 60, 34);
	Words(TEXT("The Litterbox"), 64, 58, 46, Script, EAlign::Left, true, false, Side - 110);
	float K = 142;
	TArray<const FSpot*> Shown;
	for (const FSpot& Q : Game->Spots)
	{
		if (!Q.Letter.IsEmpty() && Q.Shown()) { Shown.Add(&Q); }
	}
	const float Row = FMath::Min(46.f, 600.f / FMath::Max(1, Shown.Num()));
	for (const FSpot* Q : Shown)
	{
		Disc(80, K + 15, 17, Q->Colour);
		Icon(Q->Icon, 80, K + 15, 23, Cream);
		Words(Q->Prompt, 110, K, 23, Script, EAlign::Left, false, false, Side - 156);
		K += Row;
	}
	Icon(EIcon::Fish, 84, H - 186, 40, Of(0xD9962A));
	Words(TEXT("Golden sardines"), 116, H - 214, 23, Script, EAlign::Left, false, false, Side - 162);
	Words(FString::Printf(TEXT("%d of %d"), FMath::CountBits(uint64(uint32(Game->Save->Sardines))), Game->City->Sardines.Num()), 116, H - 184, 23, Dim(Script, .7f), EAlign::Left, false, false);
	Shift.X = 0;
	Alpha = 1;
	Rows(54, H - 122, Side - 88, 64, 27);
}

void ANLHud::DrawEnding()
{
	const UNLSave* G = Game->Save;
	const float CW = FMath::Min(1180.f, W - 160), X = W / 2 - CW / 2, Y = 214;
	Sticker(G->Ending == 1 ? TEXT("The alley owns itself") : TEXT("The landlord"), W / 2, 70 - 20 * (1 - Ease(Age * 2)), 92, Gold, EAlign::Centre, 6);
	struct FRow { EIcon I; FString T; FLinearColor C; };
	const FRow List[] = {
		{ EIcon::Paw, FString::Printf(TEXT("Played as %s for %d minutes"), CatKinds[G->CatIndex].Name, FMath::RoundToInt(G->Played / 60)), Coral },
		{ EIcon::Lock, FString::Printf(TEXT("The bank job was %s"), G->bLoud ? TEXT("heard three streets away") : TEXT("quiet, until it wasn't")), Of(0x8F74BF) },
		{ EIcon::Coin, FString::Printf(TEXT("$%d of other people's property broken"), G->Damage), Of(0xE39A24) },
		{ EIcon::Bolt, FString::Printf(TEXT("%d opponents sent for a nap"), G->Defeated), Teal },
		{ EIcon::Fish, FString::Printf(TEXT("%d of %d golden sardines found"), FMath::CountBits(uint64(uint32(G->Sardines))), Game->City->Sardines.Num()), Of(0xE39A24) } };
	Sheet(X, Y, CW, 580, 38);
	float K = Y + 44;
	int32 i = 0;
	for (const FRow& R : List)
	{
		const float In = Ease(Age * 2 - .6f - i++ * .5f); // One after the other
		Alpha = In;
		Shift.X = -24 * (1 - In);
		Disc(X + 78, K + 24, 29, R.C);
		Icon(R.I, X + 78, K + 24, 36, Cream);
		Words(R.T, X + 132, K + 5, 31, Script, EAlign::Left, false, false, CW - 180);
		K += 80;
	}
	Alpha = Ease(Age * 2 - 3.4f);
	Shift.X = 0;
	Block(TEXT("Thank you for playing the demo. The street race, the rooftop trial and the sardines are still out there."), X + 52, K + 12, 26, CW - 104, Dim(Script, .75f));
	Alpha = 1;
	Rows(W / 2 - 230, Y + 612, 460, 72, 33);
}

void ANLHud::DrawChoice()
{
	const TArray<FString> Lines = Wrap(Game->ChoiceText, 30, 820);
	const float CW = 980, High = 176 + Lines.Num() * 42 + 2 * 82, In = Ease(Age * 5), X = W / 2 - CW / 2, Y = H / 2 - High / 2 + 26 * (1 - In);
	Alpha = In;
	Glass(X, Y, CW, High, 40, .92f);
	Words(Game->ChoiceTitle, W / 2, Y + 38, 56, Gold, EAlign::Centre, true, true, CW - 100);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		Words(Lines[i], W / 2, Y + 124 + i * 42, 30, Cream, EAlign::Centre, false, false);
	}
	Alpha = 1;
	Rows(W / 2 - 330, Y + 146 + Lines.Num() * 42, 660, 82, 32);
}

void ANLHud::DrawAlbum()
{
	int32 Got = 0;
	for (const FPage& P : Pages) { Got += Game->Save->Album.Contains(P.Name); }
	Heading(TEXT("Travel album"), EIcon::Book, FString::Printf(TEXT("%d of %d"), Got, Pages.Num()));
	Glass(88, 196, 548, Game->Items.Num() * 62 + 34, 34, .60f);
	Rows(108, 216, 508, 62, 29);
	if (Game->Pick == Pages.Num())
	{
		DrawKindnesses();
		return;
	}
	if (!Pages.IsValidIndex(Game->Pick))
	{
		return;
	}
	// The page lies open on the right
	const FPage& P = Pages[Game->Pick];
	const float PX = 720, PW = FMath::Min(W - PX - 110, 1090.f), Pic = PW * 9 / 16, PY = FMath::Max(150.f, H / 2 - (Pic + 190) / 2), In = Ease(Age * 3.5f - .2f);
	const bool bGot = Game->Save->Album.Contains(P.Name);
	Alpha = In;
	Shift.X = 40 * (1 - In);
	Sheet(PX - 32, PY, PW + 64, Pic + 200, 22, Of(0xFDF6E8));
	Panel(PX, PY + 32, PW, Pic, Of(0x3A3346));
	if (UTexture2D* Print = Game->AlbumPhoto(P.Name))
	{
		Picture(Print, PX, PY + 32, PW, Pic);
	}
	else
	{
		Icon(EIcon::Camera, PX + PW / 2, PY + 10 + Pic / 2, 110, Dim(Cream, .22f));
		Words(bGot ? TEXT("The photo has gone missing") : TEXT("No photo yet"), PX + PW / 2, PY + 74 + Pic / 2, 28, Dim(Cream, .55f), EAlign::Centre, false, false);
	}
	// Two strips of tape hold it down
	for (const float TX : { PX - 14, PX + PW - 96 }) { Panel(TX, PY + 18, 110, 34, Of(0xF2D58A, .72f)); }
	Words(P.Name, PX + 8, PY + Pic + 50, 54, Script, EAlign::Left, true, false);
	Icon(bGot ? EIcon::Heart : EIcon::Pin, PX + 24, PY + Pic + 146, 30, Coral);
	Words(bGot ? P.Caption : P.Hint, PX + 50, PY + Pic + 129, 27, Dim(Script, .85f), EAlign::Left, false, false, PW - 60);
	Alpha = 1;
	Shift.X = 0;
}

/** Good deeds come back sooner or later. The ones not yet done stay a secret. */
void ANLHud::DrawKindnesses()
{
	const TArray<ANLGame::FKindness> All = Game->Kindnesses();
	const float X = 700, PW = FMath::Min(W - X - 88, 1130.f), CW = (PW - 104) / 2, CH = 206, In = Ease(Age * 3.5f - .2f), High = 138 + (All.Num() + 1) / 2 * (CH + 20) + 20, Y = FMath::Max(150.f, H / 2 - High / 2);
	Alpha = In;
	Shift.X = 40 * (1 - In);
	Sheet(X, Y, PW, High, 22, Of(0xFDF6E8));
	Words(TEXT("Small kindnesses"), X + 42, Y + 24, 46, Script, EAlign::Left, true, false);
	Words(TEXT("They come back, one way or another"), X + 44, Y + 94, 24, Dim(Script, .7f), EAlign::Left, false, false, PW - 88);
	for (int32 i = 0; i < All.Num(); ++i)
	{
		const ANLGame::FKindness& K = All[i];
		const float CX = X + 42 + i % 2 * (CW + 20), CY = Y + 142 + i / 2 * (CH + 20);
		Round(CX, CY, CW, CH, 22, K.bFound ? Of(0xF6E3C4) : Of(0xEDE4D6));
		Disc(CX + 48, CY + 48, 28, K.bRepaid ? Coral : K.bFound ? Teal : Of(0xCBBFB4));
		Icon(K.bRepaid ? EIcon::Heart : K.bFound ? EIcon::Paw : EIcon::Pin, CX + 48, CY + 48, 34, Cream);
		Words(K.bFound ? K.Title : FString(TEXT("???")), CX + 92, CY + 28, 29, Dim(Script, K.bFound ? 1 : .45f), EAlign::Left, true, false, CW - 112);
		const TArray<FString> Lines = Wrap(K.bFound ? K.Line : FString(TEXT("Somebody in town could do with a paw")), 23, CW - 52);
		for (int32 j = 0; j < Lines.Num(); ++j) { Words(Lines[j], CX + 28, CY + 92 + j * 32, 23, Dim(Script, K.bFound ? .85f : .45f), EAlign::Left, false, false); }
	}
	Alpha = 1;
	Shift.X = 0;
}

void ANLHud::DrawCatCard()
{
	const FCatKind& K = CatKinds[FMath::Clamp(Game->PickedCat, 0, 5)];
	const float CW = 640, X = W - CW - 72, In = Ease(Age * 3.5f - .2f);
	const TArray<FString> Bio = Wrap(K.Bio, 25, CW - 88);
	const float High = 506 + Bio.Num() * 35, Y = H - 72 - High;
	Alpha = In;
	Shift.X = 50 * (1 - In);
	Sheet(X, Y, CW, High, 36);
	Words(K.Name, X + 44, Y + 26, 62, Script, EAlign::Left, true, false);
	const float Breed = Measure(K.Breed, 23).X + 36;
	Round(X + CW - 40 - Breed, Y + 46, Breed, 40, 20, Teal);
	Words(K.Breed, X + CW - 40 - Breed / 2, Y + 51, 23, Cream, EAlign::Centre, false, false);
	for (int32 i = 0; i < Bio.Num(); ++i)
	{
		Words(Bio[i], X + 44, Y + 110 + i * 35, 25, Dim(Script, .85f), EAlign::Left, false, false);
	}
	float Q = Y + 126 + Bio.Num() * 35;
	struct FStat { const TCHAR* Name; float V, Lo, Hi; };
	const FStat Stats[] = { { TEXT("Speed"), K.Speed, .88f, 1.07f }, { TEXT("Climbing"), K.Climb, .75f, 1.28f }, { TEXT("Health"), K.Health, .65f, 1.55f }, { TEXT("Claws"), K.Claws, .75f, 1.45f }, { TEXT("Stealth"), K.Stealth, .60f, 1.75f }, { TEXT("Driving"), K.Drive, .90f, 1.28f } };
	const FLinearColor Tones[] = { Gold, Leaf, Pink, Coral, Of(0x8F74BF), Teal };
	for (int32 i = 0; i < 6; ++i)
	{
		const float Part = .14f + .86f * FMath::Clamp((Stats[i].V - Stats[i].Lo) / (Stats[i].Hi - Stats[i].Lo), 0.f, 1.f);
		StatShown[i] = FMath::FInterpTo(StatShown[i], Part, Dt, 9);
		const float SX = X + 44 + (i % 2) * 284, SY = Q + i / 2 * 58;
		Words(Stats[i].Name, SX, SY, 22, Dim(Script, .75f), EAlign::Left, false, false);
		Bar(SX, SY + 31, 256, 11, StatShown[i], Tones[i], Dim(Script, .13f));
	}
	Q += 190;
	Icon(EIcon::Tick, X + 58, Q + 14, 27, Of(0x5E9A3A));
	Words(K.Good, X + 80, Q, 22, Script, EAlign::Left, false, false, 236);
	Icon(EIcon::Exclaim, X + 342, Q + 14, 27, Coral);
	Words(K.Bad, X + 364, Q, 22, Script, EAlign::Left, false, false, 236);
	Q += 52;
	Round(X + 28, Q, CW - 56, 92, 24, Script);
	Disc(X + 76, Q + 46, 28, Gold);
	Icon(EIcon::Bolt, X + 76, Q + 46, 36, Script);
	Words(K.Ability, X + 122, Q + 12, 31, Gold, EAlign::Left, true, false);
	Words(K.AbilityHelp, X + 122, Q + 52, 22, Cream, EAlign::Left, false, false, CW - 170);
	Alpha = 1;
	Shift.X = 0;
}

void ANLHud::DrawMenu()
{
	const EScreen Scr = Game->Screen;
	const float In = Ease(Age * 5);
	Panel(0, 0, W, H, FLinearColor(0, 0, 0, FMath::Clamp(Game->Dip, 0.f, 1.f))); // Between two pictures of the title
	if (Scr == EScreen::Title)
	{
		DrawTitle();
		return;
	}
	if (Scr == EScreen::Map)
	{
		DrawWholeMap();
		return;
	}
	if (Scr == EScreen::Cats || Scr == EScreen::Wardrobe) // Leave the cat to be looked at
	{
		Cell(EIcon::Fade, 0, 0, W * .44f, H, Dim(Deep, .78f), FVector2D(.02f, .1f), FVector2D(.98f, .9f));
		Cell(EIcon::Vignette, 0, 0, W, H, Dim(Deep, .45f), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	}
	else
	{
		Panel(0, 0, W, H, Dim(Ink, .58f * In));
		Cell(EIcon::Vignette, 0, 0, W, H, Dim(Deep, .70f * In), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	}
	const int32 N = Game->Items.Num();
	auto List = [&](float Y, float LW, float Step, float Size)
	{
		Alpha = In;
		Glass(88, Y - 20, LW + 40, N * Step + 34, 34, .60f);
		Alpha = 1;
		Rows(108, Y, LW, Step, Size);
	};
	const float Beside = 108 + 760 + 72, Rest = FMath::Min(W - Beside - 88, 860.f);
	const bool bShop = Game->HasCards() || Scr == EScreen::Garage;
	switch (Scr)
	{
	case EScreen::Slots: DrawSlots(); break;
	case EScreen::Cats:
		Heading(TEXT("Who fell off the truck?"), EIcon::Paw);
		Rows(108, 218, 400, 100, 36);
		DrawCatCard();
		break;
	case EScreen::Pause:
		Heading(TEXT("Paused"), EIcon::Paw);
		List(222, 560, 72, 32);
		DrawProgress(FMath::Min(780.f, W - 780), 202, FMath::Min(700.f, W - 860));
		break;
	case EScreen::Settings:
		Heading(TEXT("Settings"), EIcon::Gear);
		List(204, 760, FMath::Min(59.f, 800.f / N), 26);
		DrawHelp(Beside, 192, Rest);
		break;
	case EScreen::Keys:
		Heading(TEXT("Controls"), EIcon::Pad, Game->Capture >= 0 ? TEXT("Press the new key. Esc cancels") : TEXT("Choose an action, then press the new key"));
		List(198, 760, 39, 21);
		break;
	case EScreen::Quests:
		Heading(TEXT("Quest list"), EIcon::List, TEXT("Choose what the marker follows"));
		List(222, 760, 62, 28);
		DrawHelp(Beside, 202, Rest);
		break;
	case EScreen::Shop: Heading(TEXT("Mabel's back room"), EIcon::Slingshot); break;
	case EScreen::Cafe: Heading(TEXT("What can I get you?"), EIcon::Cup); break;
	case EScreen::Garage: Heading(TEXT("Wrench's workshop"), EIcon::Wrench); break;
	case EScreen::Wardrobe: Heading(TEXT("Mochi's clothes rack"), EIcon::Hanger); break;
	case EScreen::Roof: Heading(TEXT("The roof at Olive's"), EIcon::Sofa); break;
	case EScreen::Smith: Heading(TEXT("Rivet's smithy"), EIcon::Wrench); break;
	case EScreen::Music: Heading(TEXT("Wax's records"), EIcon::Note); break;
	case EScreen::Furniture: Heading(TEXT("Cushion's furniture"), EIcon::Sofa); break;
	case EScreen::Night: Heading(TEXT("The night market"), EIcon::Moon, TEXT("Different every night")); break;
	case EScreen::Bag: Heading(TEXT("Bag"), EIcon::Present); break;
	case EScreen::Stops:
		Heading(TEXT("Where to?"), EIcon::Map, TEXT("The bus goes to every stop you have found"));
		List(222, 760, 68, 28);
		DrawStopMap(Beside, 202, Rest);
		break;
	case EScreen::Album: DrawAlbum(); break;
	case EScreen::Choice: DrawChoice(); break;
	case EScreen::Ending: DrawEnding(); break;
	default: break;
	}
	if (bShop)
	{
		// Long lists scroll, and keep the chosen row in view
		const int32 Room = Scr == EScreen::Wardrobe ? 13 : 12, Seen = FMath::Min(N, Room);
		const float Step = Scr == EScreen::Garage ? FMath::Min(68.f, 740.f / N) : FMath::Min(68.f, 780.f / Seen);
		if (Scr != EScreen::Garage)
		{
			FirstRow = FMath::Clamp(FMath::Clamp(FirstRow, Game->Pick - Seen + 1, Game->Pick), 0, FMath::Max(0, N - Seen));
			if (Scr != EScreen::Bag) { DrawKeeper(Scr == EScreen::Wardrobe ? W - 88 - 620 : Beside, H - 250, Scr == EScreen::Wardrobe ? 620 : Rest); }
			else if (!Game->Remark.IsEmpty()) { DrawKeeper(Beside, H - 250, Rest); }
		}
		const float LW = Scr == EScreen::Wardrobe ? 580 : 760;
		Alpha = In;
		Glass(88, 202, LW + 40, (Scr == EScreen::Garage ? N : Seen) * Step + 34, 34, .60f);
		Alpha = 1;
		Rows(108, 222, LW, Step, FMath::Min(28.f, Step * .48f), 0);
		if (Scr == EScreen::Garage) { DrawHelp(Beside, 202, Rest); }
		else if (Scr != EScreen::Wardrobe) { DrawCard(Beside, 202, Rest); }
		else { DrawCard(W - 88 - 620, 202, 620); }
		Money(W - 60, 80, EAlign::Right);
	}
	if (Scr != EScreen::Ending && Scr != EScreen::Choice)
	{
		TArray<FKeyHint> L = { { bPadLast ? TEXT("A") : TEXT("Enter"), TEXT("Choose") }, { bPadLast ? TEXT("B") : TEXT("Esc"), TEXT("Back") } };
		Hints(L, W - 72, Scr == EScreen::Cats ? 60 : H - 62, EAlign::Right);
	}
}
