#include "NLHud.h"

#include "CanvasItem.h"
#include "Cats.h"
#include "City.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Rendering/SlateRenderer.h"
#include "Story.h"
#include "Styling/CoreStyle.h"
#include "Tongue.h"
#include "Town.h"

namespace
{
	const FLinearColor Cream(1, .92f, .78f), Gold(1, .60f, .12f), Coral(1, .20f, .14f), Teal(.10f, .62f, .56f), Ink(.018f, .010f, .040f), White(1, 1, 1);

	FLinearColor Dim(FLinearColor C, float A)
	{
		C.A = A;
		return C;
	}
}

int32 ANLHud::WordsDrawn = 0;
int32 ANLHud::WordsLost = 0;

const FSlateFontInfo ANLHud::Font(float Size, bool bTitle, bool bKorean) const
{
	const float Px = FMath::Max(4.f, FMath::RoundToFloat(Size * S * .75f));
	if (bKorean) // Neither of the other fonts has Korean letters
	{
		return FSlateFontInfo(bTitle ? TitleKo : PlainKo, Px);
	}
	return bTitle ? FSlateFontInfo(Title, Px) : FCoreStyle::GetDefaultFontStyle("Bold", Px);
}

FVector2D ANLHud::Measure(const FString& English, float Size, bool bTitle) const
{
	const FString T = Tongue::Tr(English);
	return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(T, Font(Size, bTitle, Tongue::HasHangul(T)))) / S;
}

float ANLHud::Words(const FString& English, float X, float Y, float Size, FLinearColor C, EAlign A, bool bTitle, bool bShadow)
{
	const FString T = Tongue::Tr(English);
	const float Wide = Measure(T, Size, bTitle).X;
	X -= A == EAlign::Centre ? Wide / 2 : A == EAlign::Right ? Wide : 0;
	FCanvasTextItem Item(FVector2D(X * S, Y * S), FText::FromString(T), Font(Size, bTitle, Tongue::HasHangul(T)), C);
	// The canvas skips text without a font object, even though the size and face come from Font() above
	if (!Carrier)
	{
		Carrier = NewObject<UFont>(this);
		Carrier->FontCacheType = EFontCacheType::Runtime;
	}
	Item.Font = Carrier;
	if (bShadow)
	{
		Item.EnableShadow(FLinearColor(0, 0, 0, .75f * C.A), FVector2D(FMath::Max(1.f, 2 * S)));
	}
	Canvas->DrawItem(Item);
	(Item.DrawnSize.X > 0 || T.IsEmpty() ? WordsDrawn : WordsLost)++;
	return Wide;
}

TArray<FString> ANLHud::Wrap(const FString& English, float Size, float Width) const
{
	TArray<FString> Parts, Out;
	Tongue::Tr(English).ParseIntoArray(Parts, TEXT(" "));
	FString Row;
	for (const FString& P : Parts)
	{
		const FString Try = Row.IsEmpty() ? P : Row + TEXT(" ") + P;
		if (!Row.IsEmpty() && Measure(Try, Size).X > Width)
		{
			Out.Add(Row);
			Row = P;
		}
		else
		{
			Row = Try;
		}
	}
	if (!Row.IsEmpty())
	{
		Out.Add(Row);
	}
	return Out;
}

void ANLHud::Panel(float X, float Y, float PW, float PH, FLinearColor C)
{
	FCanvasTileItem Item(FVector2D(X, Y) * S, FVector2D(PW, PH) * S, C);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ANLHud::Bar(float X, float Y, float BW, float BH, float Part, FLinearColor C)
{
	Panel(X - 3, Y - 3, BW + 6, BH + 6, Dim(Ink, .7f));
	Panel(X, Y, BW * FMath::Clamp(Part, 0.f, 1.f), BH, C);
}

void ANLHud::Disc(float X, float Y, float R, FLinearColor C, float From, float To)
{
	const int32 N = FMath::Max(3, FMath::CeilToInt((To - From) / 15));
	TArray<FCanvasUVTri> Tris;
	auto P = [&](float A) { return FVector2D(X + FMath::Sin(FMath::DegreesToRadians(A)) * R, Y - FMath::Cos(FMath::DegreesToRadians(A)) * R) * S; };
	for (int32 i = 0; i < N; ++i)
	{
		FCanvasUVTri T;
		T.V0_Pos = FVector2D(X, Y) * S;
		T.V1_Pos = P(From + (To - From) * i / N);
		T.V2_Pos = P(From + (To - From) * (i + 1) / N);
		T.V0_Color = T.V1_Color = T.V2_Color = C;
		Tris.Add(T);
	}
	FCanvasTriangleItem Item(Tris, GWhiteTexture);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ANLHud::Paw(float X, float Y, float R, FLinearColor C)
{
	Disc(X, Y + R * .30f, R * .55f, C);
	Disc(X - R * .62f, Y - R * .22f, R * .24f, C);
	Disc(X - R * .23f, Y - R * .58f, R * .26f, C);
	Disc(X + R * .23f, Y - R * .58f, R * .26f, C);
	Disc(X + R * .62f, Y - R * .22f, R * .24f, C);
}

void ANLHud::DrawHUD()
{
	Super::DrawHUD();
	Game = ANLGame::Get(this);
	if (!Canvas || !Game || !Game->Cat || !Game->Story || FParse::Param(FCommandLine::Get(), TEXT("NLTour")))
	{
		return;
	}
	if (!Title)
	{
		Title = MakeShared<FStandaloneCompositeFont>("Regular", FPaths::ProjectContentDir() / TEXT("Data/Fonts/LilitaOne-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		TitleKo = MakeShared<FStandaloneCompositeFont>("Regular", FPaths::ProjectContentDir() / TEXT("Data/Fonts/Jua-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		PlainKo = MakeShared<FStandaloneCompositeFont>("Regular", FPaths::ProjectContentDir() / TEXT("Data/Fonts/NanumGothic-Bold.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
	}
	S = Canvas->SizeY / 1080.f;
	W = Canvas->SizeX / S;
	H = 1080;
	if (Game->Story->InScene())
	{
		DrawScene();
	}
	else if (Game->Screen == EScreen::Play)
	{
		DrawPlay();
	}
	if (Game->Screen != EScreen::Play)
	{
		DrawMenu();
	}
	if (Game->BannerTime > 0 && Game->Screen == EScreen::Play && !Game->Story->InScene())
	{
		const float T = 4.2f - Game->BannerTime;
		const float A = FMath::Min(1.f, T * 3) * FMath::Min(1.f, Game->BannerTime * 2);
		const float Slide = 60 * FMath::Pow(1 - FMath::Min(1.f, T * 2.5f), 3);
		Panel(0, 300, W, 170, Dim(Ink, .62f * A));
		Panel(0, 300, W * FMath::Min(1.f, T * 2), 5, Dim(Game->bBannerGood ? Gold : Coral, A));
		Panel(W - W * FMath::Min(1.f, T * 2), 465, W, 5, Dim(Game->bBannerGood ? Gold : Coral, A));
		Words(Game->BannerTitle, W / 2 - Slide, 318, 84, Dim(Game->bBannerGood ? Gold : Coral, A), EAlign::Centre, true);
		Words(Game->BannerLine, W / 2 + Slide, 417, 28, Dim(Cream, A), EAlign::Centre);
	}
	if (Game->Fade > 0)
	{
		Panel(0, 0, W, H, FLinearColor(0, 0, 0, FMath::Clamp(Game->Fade / Game->FadeLength, 0.f, 1.f)));
	}
}

void ANLHud::DrawScene()
{
	const ANLStory* Story = Game->Story;
	const FLine& L = Story->Lines[Story->Line];
	Panel(0, 0, W, 96, FLinearColor::Black);
	Panel(0, H - 176, W, 176, FLinearColor::Black);
	float Y = H - 156;
	if (!L.Who.IsEmpty())
	{
		const bool bYou = L.Who == "You";
		Words(bYou ? CatKinds[Game->Cat->CatIndex].Name : *L.Who, W / 2, Y - 4, 34, bYou ? Teal * 1.5f : Gold, EAlign::Centre, true);
	}
	Y += 40;
	for (const FString& Row : Wrap(L.Text, 29, FMath::Min(W - 260, 1240.f)))
	{
		Words(Row, W / 2, Y, 29, L.Who.IsEmpty() ? FLinearColor(.75f, .80f, .95f) : White, EAlign::Centre);
		Y += 38;
	}
	Words(KeyName("Use") + TEXT("  next      Esc  skip scene"), W - 40, 36, 20, Dim(White, .55f), EAlign::Right);
}

void ANLHud::DrawNames()
{
	const APlayerController* PC = GetOwningPlayerController();
	for (const AFolk* F : Game->Town->Folk)
	{
		if (!IsValid(F) || F->IsDown())
		{
			continue;
		}
		const float D = FVector::Dist(F->GetActorLocation(), Game->Cat->Spot());
		const bool bTalk = F->BubbleTime > 0;
		const bool bHurt = F->IsFoe() && F->Health < F->MaxHealth;
		const bool bWatch = F->Alert > .05f && F->IsFoe() && F->Mind != EMind::Fight;
		const bool bPhone = F->Mind == EMind::Report;
		if (D > 2600 || !(bTalk || bHurt || bWatch || bPhone || (!F->Title.IsEmpty() && D < 1200)))
		{
			continue;
		}
		FVector2D P;
		if (!PC->ProjectWorldLocationToScreen(F->GetActorLocation() + FVector(0, 0, 78 * F->GetActorScale3D().Z), P, true))
		{
			continue;
		}
		P /= S;
		if (bPhone)
		{
			const float Wag = 4 * FMath::Sin(GetWorld()->GetTimeSeconds() * 22);
			Disc(P.X + Wag, P.Y - 34, 21, Coral);
			Words(TEXT("!"), P.X + Wag, P.Y - 57, 38, White, EAlign::Centre, true, false);
			P.Y -= 58;
		}
		else if (bWatch)
		{
			// Fills up as the guard makes up his mind
			Disc(P.X, P.Y - 24, 17, Dim(Ink, .8f));
			Disc(P.X, P.Y - 24, 14, F->Alert > .6f ? Coral : Gold, 0, 360 * FMath::Min(1.f, F->Alert));
			P.Y -= 42;
		}
		if (bHurt)
		{
			const float Wide = F->bBoss ? 220 : 76;
			Bar(P.X - Wide / 2, P.Y - 8, Wide, 7, F->Health / F->MaxHealth, Coral);
			P.Y -= 16;
		}
		if (bTalk)
		{
			const FVector2D Z = Measure(F->Bubble, 21);
			Panel(P.X - Z.X / 2 - 11, P.Y - 42, Z.X + 22, 34, Dim(Cream, .95f));
			Words(F->Bubble, P.X, P.Y - 39, 21, Ink, EAlign::Centre, false, false);
		}
		else if (!F->Title.IsEmpty() && D < 1200)
		{
			Words(F->Title, P.X, P.Y - 34, 23, F->IsFoe() ? Coral : Cream, EAlign::Centre, true);
		}
	}
}

/** The objective arrow. It slides round the edge of the screen when the target is out of view. */
void ANLHud::DrawMarker()
{
	FVector At;
	bool bNew = false;
	if (Game->InRun())
	{
		At = Game->RunGates[Game->RunAt];
	}
	else if (!Game->Story->Target(At))
	{
		if (!Game->Story->NextStart(At))
		{
			return;
		}
		bNew = true;
	}
	const float D = FVector::Dist(At, Game->Cat->Spot());
	if (D < 170)
	{
		return;
	}
	FVector Eye;
	FRotator Look;
	GetOwningPlayerController()->GetPlayerViewPoint(Eye, Look);
	const FVector Local = Look.UnrotateVector(At + FVector(0, 0, 90) - Eye);
	FVector2D P(W / 2, H / 2);
	FVector2D Screen;
	const bool bFront = Local.X > 20 && GetOwningPlayerController()->ProjectWorldLocationToScreen(At + FVector(0, 0, 90), Screen, true);
	if (bFront)
	{
		P = Screen / S;
	}
	const FBox2D Frame(FVector2D(70, 130), FVector2D(W - 70, H - 260));
	if (!bFront || !Frame.IsInside(P))
	{
		FVector2D Dir = bFront ? P - FVector2D(W / 2, H / 2) : FVector2D(Local.Y, -Local.Z + FMath::Abs(Local.X) * .15f);
		Dir = Dir.IsNearlyZero() ? FVector2D(0, 1) : Dir.GetSafeNormal();
		const float KX = FMath::Abs(Dir.X) > .001f ? (W / 2 - 80) / FMath::Abs(Dir.X) : 1e6f, KY = FMath::Abs(Dir.Y) > .001f ? 330 / FMath::Abs(Dir.Y) : 1e6f;
		P = FVector2D(W / 2, H / 2 - 40) + Dir * FMath::Min(KX, KY);
	}
	const FLinearColor C = bNew ? Teal * 1.6f : Gold;
	Disc(P.X, P.Y, 15, Dim(Ink, .75f));
	Disc(P.X, P.Y, 11, C);
	if (bNew)
	{
		Words(TEXT("!"), P.X, P.Y - 15, 24, Ink, EAlign::Centre, true, false);
	}
	const float Rise = At.Z - Game->Cat->Spot().Z;
	Words(FString::Printf(TEXT("%d m%s"), FMath::RoundToInt(D / 100), Rise > 300 ? TEXT("  up") : Rise < -300 ? TEXT("  down") : TEXT("")), P.X, P.Y + 17, 20, White, EAlign::Centre);
}

void ANLHud::DrawMap(float X, float Y, float MW, float MH, FVector2D Centre, float Scale, bool bBig)
{
	// World X runs right and world Y runs down, so north is the top of the page
	const FBox2D Frame(FVector2D(X, Y), FVector2D(X + MW, Y + MH));
	auto At = [&](FVector2D P) { return FVector2D(X + MW / 2, Y + MH / 2) + (P - Centre) * Scale; };
	auto Block = [&](FVector2D A, FVector2D B, FLinearColor C)
	{
		A = FVector2D::Max(At(A), Frame.Min);
		B = FVector2D::Min(At(B), Frame.Max);
		if (B.X > A.X && B.Y > A.Y)
		{
			Panel(A.X, A.Y, B.X - A.X, B.Y - A.Y, C);
		}
	};
	Panel(X - 4, Y - 4, MW + 8, MH + 8, Dim(Ink, .85f));
	Panel(X, Y, MW, MH, FLinearColor(.045f, .040f, .070f, .92f));
	Block(FVector2D(-30000, 11300), FVector2D(30000, 40000), FLinearColor(.40f, .30f, .17f));
	Block(FVector2D(-30000, 13800), FVector2D(30000, 40000), FLinearColor(.02f, .19f, .24f));
	Block(FVector2D(-400, 11300), FVector2D(400, 16900), FLinearColor(.24f, .12f, .06f));
	for (int32 i = 0; i < 5; ++i)
	{
		for (int32 j = 0; j < 4; ++j)
		{
			const FVector2D A(-15000 + i * 6000 + 500, -10400 + j * 5200 + 500);
			Block(A, A + FVector2D(5000, 4200), i == 2 && j == 2 ? FLinearColor(.06f, .22f, .07f) : FLinearColor(.17f, .15f, .19f));
		}
	}
	for (const FBox2D& R : Game->City->RoofBoxes())
	{
		Block(R.Min, R.Max, FLinearColor(.34f, .28f, .32f));
	}
	auto Pin = [&](FVector P, FLinearColor C, float R, const FString& Letter, bool bEdge)
	{
		FVector2D Q = At(FVector2D(P));
		if (!Frame.ExpandBy(-R).IsInside(Q))
		{
			if (!bEdge)
			{
				return;
			}
			Q = FVector2D(FMath::Clamp(Q.X, X + R, X + MW - R), FMath::Clamp(Q.Y, Y + R, Y + MH - R));
		}
		Disc(Q.X, Q.Y, R + 2, Ink);
		Disc(Q.X, Q.Y, R, C);
		if (!Letter.IsEmpty())
		{
			Words(Letter, Q.X, Q.Y - R * 1.02f, R * 1.55f, Ink, EAlign::Centre, true, false);
		}
	};
	if (bBig)
	{
		struct FLabel { const TCHAR* Text; float X, Y; };
		static const FLabel Labels[] = { { TEXT("Olive's Rooms"), -12200, -1900 }, { TEXT("Garage"), -1260, -1900 }, { TEXT("Milk Bar"), -6100, 1900 }, { TEXT("Nine Bit Arcade"), -5900, 8500 },
			{ TEXT("Litterbox Market"), -6000, -2600 }, { TEXT("First Fidelity Fur"), 6000, -2600 }, { TEXT("Fountain Park"), 0, 2600 }, { TEXT("The Pier"), 2300, 15400 }, { TEXT("Beach"), -9000, 12500 } };
		for (const FLabel& L : Labels)
		{
			const FVector2D Q = At(FVector2D(L.X, L.Y));
			Words(L.Text, Q.X, Q.Y - 13, 21, Cream, EAlign::Centre, true);
		}
	}
	const ATown* Town = Game->Town;
	if (Town->Paws() > 0 && Town->IsHidden())
	{
		const FVector2D Q = At(FVector2D(Town->SeenAt));
		const float R = FMath::Min(3200 * Scale, MW * .35f);
		if (Frame.ExpandBy(-R * .4f).IsInside(Q))
		{
			Disc(Q.X, Q.Y, R, FLinearColor(.1f, .25f, 1, .25f));
		}
	}
	for (const FSpot& Q : Game->Spots)
	{
		if (!Q.Letter.IsEmpty() && Q.Shown())
		{
			Pin(Q.At, Q.Colour, bBig ? 13 : 9, Q.Letter, false);
		}
	}
	for (const ACar* C : Town->Cars)
	{
		if (IsValid(C) && (C->bCop || (C->bOwned && !C->Driver)))
		{
			Pin(C->GetActorLocation(), C->bCop ? FLinearColor(.15f, .35f, 1) : Teal * 1.6f, C->bCop ? 7 : 8, FString(), C->bCop);
		}
	}
	for (const AFolk* F : Town->Folk)
	{
		if (IsValid(F) && !F->IsDown() && (F->Side == ESide::Police || F->Mind == EMind::Fight || (F->Side == ESide::Guard && F->bKeep)))
		{
			Pin(F->GetActorLocation(), F->Side == ESide::Police ? FLinearColor(.15f, .35f, 1) : Coral, 5, FString(), false);
		}
	}
	FVector Goal;
	if (Game->InRun())
	{
		Pin(Game->RunGates[Game->RunAt], Gold, 9, FString(), true);
	}
	else if (Game->Story->Target(Goal))
	{
		Pin(Goal, Gold, 9, FString(), true);
	}
	else if (Game->Story->NextStart(Goal))
	{
		Pin(Goal, Teal * 1.6f, bBig ? 14 : 11, TEXT("!"), true);
	}
	// The player, as an arrow
	const FVector2D Me = At(FVector2D(Game->Cat->Spot()));
	const float Yaw = (Game->Cat->Car ? Game->Cat->Car->GetActorRotation().Yaw : Game->Cat->GetActorRotation().Yaw);
	auto Tip = [&](float A, float R) { return (Me + FVector2D(FMath::Cos(FMath::DegreesToRadians(Yaw + A)), FMath::Sin(FMath::DegreesToRadians(Yaw + A))) * R) * S; };
	for (const float R : { 17.f, 13.f })
	{
		FCanvasTriangleItem Arrow(Tip(0, R), Tip(140, R), Tip(-140, R), GWhiteTexture);
		Arrow.SetColor(R > 15 ? Ink : White);
		Canvas->DrawItem(Arrow);
	}
}

void ANLHud::DrawPlay()
{
	const APlayerCat* Cat = Game->Cat;
	const ATown* Town = Game->Town;
	DrawNames();
	DrawMarker();

	// Health and stamina
	const float Low = H - 60;
	Bar(40, Low - 26, 300, 18, Cat->Health / Cat->MaxHealth, Cat->Health < Cat->MaxHealth * .3f ? Coral : FLinearColor(.32f, .72f, .22f));
	Bar(40, Low, 300, 10, Cat->Stamina / Cat->MaxStamina, Gold);
	const FCatKind& Kind = CatKinds[Cat->CatIndex];
	const float Ready = 1 - Cat->AbilityWait / Kind.Cooldown;
	Disc(384, Low - 9, 27, Dim(Ink, .75f));
	Disc(384, Low - 9, 23, Ready >= 1 ? Teal * 1.5f : Teal * .5f, 0, 360 * FMath::Clamp(Ready, .02f, 1.f));
	Words(KeyName("Ability"), 384, Low - 25, 24, White, EAlign::Centre, true);
	Words(Kind.Ability, 422, Low - 22, 21, Dim(White, Ready >= 1 ? 1 : .5f));
	if (Cat->bHas[Cat->Gadget] && !Cat->Car)
	{
		const FGadgetKind& G = GadgetKinds[Cat->Gadget];
		Words(G.Pack ? FString::Printf(TEXT("%s  %d"), G.Name, Cat->Ammo[Cat->Gadget]) : FString(G.Name), 40, Low - 70, 26, Cat->IsAiming() ? Gold : Cream, EAlign::Left, true);
	}
	// Lives and money
	Paw(W - 60, 58, 19, Coral);
	Words(FString::Printf(TEXT("%d"), Game->Save->Lives), W - 88, 38, 36, Cream, EAlign::Right, true);
	Words(FString::Printf(TEXT("$%d"), FMath::RoundToInt(Game->MoneyShown)), W - 118 - Measure(FString::FromInt(Game->Save->Lives), 36, true).X, 38, 36, Gold, EAlign::Right, true);
	const float T = GetWorld()->GetTimeSeconds();
	if (Town->Paws() > 0)
	{
		const bool bBlink = Town->IsHidden() && FMath::Fmod(T, .6f) < .3f;
		for (int32 i = 0; i < 5; ++i)
		{
			Paw(W - 60 - (4 - i) * 46, 118, 19, i < Town->Paws() ? (bBlink ? Dim(Gold, .35f) : Gold) : Dim(Ink, .55f));
		}
		if (Town->IsHidden())
		{
			Words(TEXT("Out of sight"), W - 40, 146, 20, Cream, EAlign::Right);
		}
	}
	DrawMap(W - 290, H - 290, 250, 250, FVector2D(Cat->Spot()), .0235f, false);

	// What to do, on a dark card. Its height comes from the frame before
	float Y = 40;
	FVector Next;
	if (GoalHeight > 0 && (Game->InRun() || Game->Story->Step() || Game->Story->NextStart(Next)))
	{
		Panel(24, 28, GoalWidth + 32, GoalHeight, Dim(Ink, .60f));
		Panel(24, 28, 5, GoalHeight, Gold);
	}
	GoalWidth = 420;
	if (Game->InRun())
	{
		Words(Game->RunName, 40, Y, 34, Gold, EAlign::Left, true);
		Words(FString::Printf(TEXT("%.1f s     %d of %d"), FMath::Max(0.f, Game->RunLeft), Game->RunAt, Game->RunGates.Num()), 40, Y + 42, 28, Game->RunLeft < 8 ? Coral : White);
		Y += 90;
	}
	else if (const FStep* Step = Game->Story->Step(); Step && !Step->Goal.IsEmpty())
	{
		Words(Game->Story->Missions[Game->Story->Mission].Title, 40, Y, 30, Gold, EAlign::Left, true);
		Y += 40;
		for (const FString& Row : Wrap(Step->Need ? Step->Goal + FString::Printf(TEXT("  (%d of %d)"), FMath::Clamp(Step->Got(), 0, Step->Need), Step->Need) : Step->Goal, 25, 620))
		{
			GoalWidth = FMath::Max(GoalWidth, Words(Row, 40, Y, 25, White));
			Y += 32;
		}
	}
	else if (FVector P; Game->Story->NextStart(P))
	{
		const FMission& M = Game->Story->Missions[Game->Save->Mission];
		Words(M.Giver.IsEmpty() ? FString(TEXT("Your story starts on the pier")) : FString::Printf(TEXT("%s wants a word"), *M.Giver), 40, Y, 28, Teal * 1.7f, EAlign::Left, true);
		Y += 40;
	}
	if (Game->ShowsHints())
	{
		Y += 14;
		GoalWidth = FMath::Max(GoalWidth, 540.f);
		struct FHint { FString Key, What; };
		const FString Move = KeyName("Forward") + TEXT(" ") + KeyName("Left") + TEXT(" ") + KeyName("Back") + TEXT(" ") + KeyName("Right");
		TArray<FHint> Hints;
		if (Cat->Car)
		{
			Hints = { { Move, TEXT("Drive and steer") }, { KeyName("Jump"), TEXT("Handbrake") }, { KeyName("Meow"), TEXT("Horn") }, { KeyName("Use"), TEXT("Get out") } };
		}
		else
		{
			Hints = { { Move, TEXT("Move") }, { KeyName("Sprint"), TEXT("Sprint") }, { KeyName("Sneak"), TEXT("Sneak, or let go of a wall") },
				{ KeyName("Jump"), TEXT("Jump. At a wall, hold ") + KeyName("Forward") + TEXT(" to climb") }, { KeyName("Claw"), TEXT("Claw, or pounce at speed") },
				{ KeyName("Dodge"), TEXT("Dodge") }, { KeyName("Use"), TEXT("Use, talk, drive") }, { KeyName("Ability"), TEXT("Special ability") }, { KeyName("Meow"), TEXT("Meow") } };
			if (Cat->bHas[0] || Cat->bHas[1] || Cat->bHas[2] || Cat->bHas[3])
			{
				Hints.Add({ KeyName("Aim"), TEXT("Aim, then ") + KeyName("Claw") + TEXT(" to fire") });
				Hints.Add({ KeyName("Gadget"), TEXT("Next gadget") });
			}
		}
		Hints.Add({ KeyName("Map"), TEXT("Map") });
		Hints.Add({ TEXT("Esc"), TEXT("Menu") });
		Hints.Add({ KeyName("Hints"), TEXT("Show or hide this list") });
		for (const FHint& Q : Hints)
		{
			Words(Q.Key, 40, Y, 20, Gold);
			Words(Q.What, 190, Y, 20, White);
			Y += 27;
		}
	}
	GoalHeight = Y > 41 ? Y - 20 : 0;
	if (Cat->Car)
	{
		Words(FString::Printf(TEXT("%d"), FMath::RoundToInt(FMath::Abs(Cat->Car->Forward()) * .036f * 1.6f)), W - 380, H - 118, 64, Cream, EAlign::Right, true);
		Words(TEXT("km/h"), W - 372, H - 84, 20, Cream);
		Bar(W - 470, H - 50, 150, 9, Cat->Car->Health / 100, Cat->Car->Health < 40 ? Coral : Cream);
	}
	if (Cat->IsAiming())
	{
		Disc(W / 2, H / 2, 5, Ink);
		Disc(W / 2, H / 2, 3, Gold);
	}
	if (!Cat->Prompt.IsEmpty())
	{
		const float Wide = Measure(Cat->Prompt, 27).X;
		Panel(W / 2 - Wide / 2 - 18, H - 236, Wide + 36, 46, Dim(Ink, .78f));
		Words(Cat->Prompt, W / 2, H - 231, 27, Cream, EAlign::Centre);
	}
	if (const FStep* Step = Game->Story->Step(); Step && Game->Story->HoldTime > 0)
	{
		Bar(W / 2 - 110, H - 178, 220, 10, Game->Story->HoldTime / Step->Hold, Gold);
	}
	if (Game->Story->bCracking)
	{
		const float X = W / 2, V = H / 2 - 20;
		Disc(X, V, 152, Dim(Ink, .85f));
		Disc(X, V, 140, FLinearColor(.16f, .15f, .20f));
		Disc(X, V, 140, Gold, Game->Story->Notch - 19, Game->Story->Notch + 19);
		Disc(X, V, 104, FLinearColor(.07f, .06f, .10f));
		Disc(X, V, 134, White, Game->Story->Needle - 2, Game->Story->Needle + 2);
		Words(FString::Printf(TEXT("%d / 4"), Game->Story->Pins), X, V - 34, 56, Cream, EAlign::Centre, true);
		Words(KeyName("Use") + TEXT("  when the needle is in the gap"), X, V + 172, 24, White, EAlign::Centre);
	}
	if (Game->PopTime > 0)
	{
		const float A = FMath::Min(1.f, Game->PopTime * 2);
		Words(Game->PopText, W / 2, 190 - 14 * (1 - A), 40, Dim(Gold, A), EAlign::Centre, true);
	}
	if (Cat->HurtTime < .5f)
	{
		Panel(0, 0, W, H, FLinearColor(.7f, .02f, .02f, .30f * (1 - Cat->HurtTime * 2)));
	}
	if (Cat->VanishTime > 0)
	{
		Panel(0, 0, W, H, FLinearColor(.03f, .01f, .12f, .28f));
	}
	if (Cat->IsKnockedOut())
	{
		Panel(0, 0, W, H, FLinearColor(0, 0, 0, .45f));
		Words(Town->Paws() > 0 ? TEXT("BUSTED") : TEXT("LIFE LOST"), W / 2, H / 2 - 100, 130, Coral, EAlign::Centre, true);
		Words(FString::Printf(TEXT("%d to go"), FMath::Max(0, Game->Save->Lives - 1)), W / 2, H / 2 + 50, 34, Cream, EAlign::Centre);
	}
}

void ANLHud::DrawMenu()
{
	const EScreen Scr = Game->Screen;
	const float T = GetWorld()->GetRealTimeSeconds();
	float X = 150, Y = 470, Size = 40, Step = 62;
	FString Head;
	const bool bOver = Scr != EScreen::Title;
	if (bOver)
	{
		Panel(0, 0, W, H, Dim(Ink, Scr == EScreen::Cats ? .35f : .72f));
	}
	switch (Scr)
	{
	case EScreen::Title:
		// Shade the left so the words stand out against any sky
		for (int32 i = 0; i < 48; ++i)
		{
			Panel(i * 26, 0, 26, H, Dim(Ink, .80f * FMath::Square(1 - i / 48.f)));
		}
		Words(TEXT("NINE LIVES"), 146, 92, 176, Cream, EAlign::Left, true);
		Words(TEXT("3"), 146 + Measure(TEXT("NINE LIVES"), 176, true).X + 26, 92, 176, Coral, EAlign::Left, true);
		Words(TEXT("The Crown Sardine"), 154, 278, 62, Cream, EAlign::Left, true);
		Words(TEXT("Demo"), 156, 352, 26, Cream);
		break;
	case EScreen::Slots: Head = TEXT("Choose a save"); Y = 330; Step = 88; break;
	case EScreen::Cats: Head = TEXT("Who fell off the truck?"); Y = 250; Step = 60; break;
	case EScreen::Pause: Head = TEXT("Paused"); Y = 330; break;
	case EScreen::Settings: Head = TEXT("Settings"); Y = 290; Step = 58; Size = 34; break;
	case EScreen::Keys: Head = TEXT("Controls"); Y = 230; Step = 45; Size = 27; break;
	case EScreen::Shop: Head = TEXT("Mabel's back room"); Y = 330; break;
	case EScreen::Choice: Head = Game->ChoiceTitle; Y = 430; Step = 86; break;
	case EScreen::Ending: Head = Game->Save->Ending == 1 ? TEXT("The alley owns itself") : TEXT("The landlord"); Y = 860; break;
	default: break;
	}
	if (!Head.IsEmpty())
	{
		Words(Head, X, 130, 84, Gold, EAlign::Left, true);
	}
	if (Scr == EScreen::Map)
	{
		const float Scale = FMath::Min((W - 520) / 33000, (H - 190) / 28500);
		DrawMap(60, 150, W - 480, H - 210, FVector2D(0, 3000), Scale, true);
		Words(TEXT("The Litterbox"), 60, 60, 60, Gold, EAlign::Left, true);
		float K = 170;
		for (const FSpot& Q : Game->Spots)
		{
			if (!Q.Letter.IsEmpty() && Q.Shown())
			{
				Disc(W - 385, K + 14, 13, Q.Colour);
				Words(Q.Letter, W - 385, K + 1, 20, Ink, EAlign::Centre, true, false);
				FString Name = Q.Prompt;
				Words(Name, W - 360, K, 22, White);
				K += 38;
			}
		}
		Words(FString::Printf(TEXT("Golden sardines   %d of %d"), FMath::CountBits(uint64(uint32(Game->Save->Sardines))), Game->City->Sardines.Num()), W - 398, K + 20, 22, Gold);
		X = W - 398;
		Y = H - 130;
	}
	if (Scr == EScreen::Choice)
	{
		float K = 250;
		for (const FString& Row : Wrap(Game->ChoiceText, 30, 1000))
		{
			Words(Row, X, K, 30, Cream);
			K += 40;
		}
	}
	if (Scr == EScreen::Shop)
	{
		Words(FString::Printf(TEXT("You have $%d"), Game->Save->Money), X, 240, 32, Cream);
	}
	if (Scr == EScreen::Keys)
	{
		Words(Game->Capture >= 0 ? TEXT("Press the new key. Esc cancels") : TEXT("Choose an action, then press the new key"), X, H - 100, 22, Gold);
	}
	if (Scr == EScreen::Ending)
	{
		const UNLSave* G = Game->Save;
		const FString Rows[] = {
			FString::Printf(TEXT("Played as %s for %d minutes"), CatKinds[G->CatIndex].Name, FMath::RoundToInt(G->Played / 60)),
			FString::Printf(TEXT("The bank job was %s"), G->bLoud ? TEXT("heard three streets away") : TEXT("quiet, until it wasn't")),
			FString::Printf(TEXT("$%d of other people's property broken"), G->Damage),
			FString::Printf(TEXT("%d opponents sent for a nap"), G->Defeated),
			FString::Printf(TEXT("%d of %d golden sardines found"), FMath::CountBits(uint64(uint32(G->Sardines))), Game->City->Sardines.Num()),
			FString(TEXT("Thank you for playing the demo. The street race, the rooftop trial and the sardines are still out there.")) };
		float K = 300;
		for (const FString& R : Rows)
		{
			Words(R, X, K, 32, Cream);
			K += 62;
		}
	}
	for (int32 i = 0; i < Game->Items.Num(); ++i)
	{
		FMenuItem& M = Game->Items[i];
		const bool bPick = i == Game->Pick;
		const float Push = bPick ? 14 + 3 * FMath::Sin(T * 6) : 0;
		const float Wide = FMath::Max(Measure(M.Label, Size, true).X, M.Value.IsEmpty() ? 0 : 640) + 40;
		M.Area = FBox2D(FVector2D(X - 20, Y - 6) * S, FVector2D(X + Wide + 20, Y + Step - 10) * S);
		if (bPick)
		{
			Panel(X - 20, Y - 6, Wide + 40, Size * 1.35f, Dim(Coral, .88f));
			Panel(X - 32, Y - 6, 7, Size * 1.35f, Gold);
		}
		Words(M.Label, X + Push, Y - 1, Size, !M.bOn ? Dim(White, .35f) : bPick ? White : Cream, EAlign::Left, true);
		if (!M.Value.IsEmpty())
		{
			Words(Game->Capture == i ? TEXT("press a key") : M.Value, X + 640, Y + Size * .12f, Size * .78f, bPick ? White : Gold, EAlign::Right);
		}
		Y += Step;
	}
	if (Scr == EScreen::Cats)
	{
		const FCatKind& K = CatKinds[FMath::Clamp(Game->PickedCat, 0, 5)];
		const float PX = W - 760;
		Panel(PX - 30, 600, 720, 400, Dim(Ink, .82f));
		Words(K.Name, PX, 612, 66, Gold, EAlign::Left, true);
		Words(K.Breed, PX, 688, 24, Teal * 1.8f);
		float Q = 724;
		for (const FString& Row : Wrap(K.Bio, 24, 660))
		{
			Words(Row, PX, Q, 24, White);
			Q += 31;
		}
		Words(K.Good, PX, 832, 24, FLinearColor(.45f, .85f, .35f));
		Words(K.Bad, PX + 340, 832, 24, Coral);
		Words(K.Ability, PX, 880, 32, Gold, EAlign::Left, true);
		Words(K.AbilityHelp, PX, 924, 23, Cream);
	}
	if (Scr != EScreen::Map && Scr != EScreen::Ending)
	{
		Words(Scr == EScreen::Title ? TEXT("Arrow keys or mouse to choose, Enter to confirm") : TEXT("Enter  choose        Esc  back"), 150, H - 64, 20, Dim(White, .6f));
	}
}
