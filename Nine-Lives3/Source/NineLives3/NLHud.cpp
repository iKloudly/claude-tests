#include "NLHud.h"

#include "Cats.h"
#include "City.h"
#include "Engine/Canvas.h"
#include "Fx.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Tongue.h"
#include "Town.h"

using namespace Hue;

void ANLHud::DrawHUD()
{
	Super::DrawHUD();
	Game = ANLGame::Get(this);
	if (!Canvas || !Game || !Game->Cat || !Game->Story || FParse::Param(FCommandLine::Get(), TEXT("NLTour")) || FParse::Param(FCommandLine::Get(), TEXT("NLFaces")))
	{
		return;
	}
	if (!Title)
	{
		LoadLook();
	}
	S = Canvas->SizeY / 1080.f;
	W = Canvas->SizeX / S;
	H = 1080;
	const double Now = FPlatformTime::Seconds();
	Dt = FMath::Min(float(Now - LastTime), .1f);
	LastTime = Now;
	Age += Dt;
	LineAge += Dt;
	if (Game->Screen != Was)
	{
		Was = Game->Screen;
		Age = 0;
		PickY = -1;
		FirstRow = 0;
	}
	Caps.Reset();
	for (const FKeyBind& B : KeyBinds()) { Caps.Add(Tongue::Tr(KeyName(B.Action))); }
	for (const TCHAR* K : { TEXT("Esc"), TEXT("Enter"), TEXT("A"), TEXT("B"), TEXT("Menu") }) { Caps.Add(K); }
	Alpha = 1;
	Shift = FVector2D::ZeroVector;
	if (Game->Story->InScene())
	{
		DrawScene();
	}
	else if (Game->Screen == EScreen::Play)
	{
		SeenLine = -1;
		DrawPlay();
	}
	if (Game->Shutter > 0)
	{
		return;
	}
	if (Game->Screen == EScreen::Photo)
	{
		if (!Game->bPhotoBare)
		{
			// The corners of a viewfinder
			for (const float X : { 90.f, W - 90 })
			{
				for (const float Y : { 90.f, H - 150 })
				{
					Round(X < W / 2 ? X : X - 70, Y - 2, 70, 5, 2, Dim(Cream, .8f));
					Round(X - 2, Y < H / 2 ? Y : Y - 70, 5, 70, 2, Dim(Cream, .8f));
				}
			}
			const TCHAR* Styles[] = { TEXT("Natural"), TEXT("Warm film"), TEXT("Old print"), TEXT("Black and white"), TEXT("Winter"), TEXT("Neon") };
			const TArray<FKeyHint> Keys = bPadLast
				? TArray<FKeyHint>{ { TEXT("A"), TEXT("Take the photo") }, { TEXT("Left stick"), TEXT("Move") }, { TEXT("RT"), TEXT("Zoom") }, { TEXT("X"), Styles[Game->PhotoStyle] }, { TEXT("Y"), TEXT("Hide this") }, { TEXT("B"), TEXT("Done") } }
				: TArray<FKeyHint>{ { TEXT("Left click"), TEXT("Take the photo") }, { TEXT("W A S D"), TEXT("Move") }, { TEXT("Q E"), TEXT("Down and up") }, { TEXT("Wheel"), TEXT("Zoom") }, { TEXT("F"), Styles[Game->PhotoStyle] }, { TEXT("H"), TEXT("Hide this") }, { TEXT("Esc"), TEXT("Done") } };
			const float Wide = [&] { Alpha = 0; const float V = Hints(Keys, 0, 0, EAlign::Left, 22); Alpha = 1; return V; }();
			Glass(W / 2 - Wide / 2 - 34, H - 104, Wide + 68, 62, 31);
			Hints(Keys, W / 2, H - 87, EAlign::Centre, 22);
		}
	}
	else if (Game->Screen == EScreen::Arcade)
	{
		DrawArcade();
	}
	else if (Game->Screen != EScreen::Play)
	{
		DrawMenu();
	}
	Alpha = 1;
	Shift = FVector2D::ZeroVector;
	if (Game->BannerTime > 0 && Game->Screen == EScreen::Play && !Game->Story->InScene())
	{
		DrawBanner();
	}
	Alpha = 1;
	if (Game->Fade > 0)
	{
		Panel(0, 0, W, H, FLinearColor(0, 0, 0, FMath::Clamp(Game->Fade / Game->FadeLength, 0.f, 1.f)));
	}
}

/** Missions, wins and other news, on a soft band of dusk. */
void ANLHud::DrawBanner()
{
	const float T = 4.2f - Game->BannerTime, In = FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, T * 2.4f), 3.f);
	Alpha = FMath::Min(1.f, T * 4) * FMath::Min(1.f, Game->BannerTime * 2);
	const FLinearColor C = Game->bBannerGood ? Gold : Coral;
	const float Y = 236, Half = 900 * (.6f + .4f * In);
	Cell(EIcon::Fade, W / 2, Y - 20, Half, 196, Dim(Deep, .72f), FVector2D(.02f, .1f), FVector2D(.98f, .9f));
	Cell(EIcon::Fade, W / 2 - Half, Y - 20, Half, 196, Dim(Deep, .72f), FVector2D(.98f, .1f), FVector2D(.02f, .9f));
	for (const float Side : { -1.f, 1.f })
	{
		Round(W / 2 + (Side > 0 ? 34 : -34 - 190 * In), Y - 2, 190 * In, 4, 2, C);
	}
	Paws(W / 2, Y, 12, C);
	Words(Game->BannerTitle, W / 2, Y + 22 + 16 * (1 - In), 78, C, EAlign::Centre, true, true, W - 260);
	Words(Game->BannerLine, W / 2, Y + 122, 28, Cream, EAlign::Centre, false, true, W - 260);
}

/** Two people talking: a sheet of paper with the speaker's face beside it. */
void ANLHud::DrawScene()
{
	const ANLStory* Story = Game->Story;
	const FLine& L = Story->Lines[Story->Line];
	const int32 Key = GetTypeHash(L.Text) + Story->Line;
	if (Key != SeenLine)
	{
		SeenLine = Key;
		LineAge = 0;
	}
	// Soft dark edges keep the picture wide without black bars
	Cell(EIcon::Glow, -W * .1f, H - 420, W * 1.2f, 840, Dim(Deep, .80f));
	Cell(EIcon::Glow, -W * .1f, -190, W * 1.2f, 380, Dim(Deep, .55f));
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, LineAge * 6), 2.f);
	const float Wide = FMath::Min(W - 200, 1240.f), X = W / 2 - Wide / 2;
	TArray<FKeyHint> Keys = { { KeyName("Use"), TEXT("Next") } };
	if (Story->Line > 0) { Keys.Add({ bPadLast ? TEXT("B") : TEXT("Q"), TEXT("Back a line") }); }
	Keys.Add({ bPadLast ? TEXT("View") : TEXT("L"), TEXT("What was said") });
	Keys.Add({ bPadLast ? TEXT("Menu") : TEXT("Esc"), TEXT("Skip scene") });
	if (Story->bLog)
	{
		DrawLog();
		return;
	}
	int32 Left = Story->Typed();
	const bool bDone = Left >= Tongue::Tr(L.Text).Len();
	auto Letters = [&Left](const FString& Row) { const FString Now = Row.Left(FMath::Max(0, Left)); Left -= Row.Len() + 1; return Now; }; // The line writes itself
	if (L.Who.IsEmpty())
	{
		const TArray<FString> Rows = Wrap(L.Text, 30, Wide - 160);
		const float High = 60 + Rows.Num() * 42, Y = H - 96 - High;
		Glass(X, Y, Wide, High, 26, .80f);
		Alpha = In;
		for (int32 i = 0; i < Rows.Num(); ++i) { Words(Letters(Rows[i]), W / 2 - Measure(Rows[i], 30).X / 2, Y + 26 + i * 42, 30, Cream); }
		Alpha = 1;
		Hints(Keys, X + Wide - 8, H - 70, EAlign::Right);
		return;
	}
	const bool bYou = L.Who == "You";
	const FString Name = bYou ? FString(CatKinds[Game->Cat->CatIndex].Name) : L.Who;
	const FLinearColor C = ColourOf(Name);
	const float R = 92, TextX = bYou ? X + 56 : X + 236;
	const TArray<FString> Rows = Wrap(L.Text, 30, Wide - 300);
	const float High = FMath::Max(176.f, 84 + Rows.Num() * 42.f), Y = H - 92 - High;
	Sheet(X, Y, Wide, High, 34);
	Avatar(Name, bYou ? X + Wide - 116 : X + 116, Y + High / 2 - 24 + 10 * (1 - In), R * (.94f + .06f * In));
	// The name on a tab that sticks out of the paper
	const float Tab = FMath::Max(150.f, Measure(Name, 30, true).X + 56), TabX = bYou ? X + Wide - 236 - Tab : X + 236 - 28;
	Shade(TabX, Y - 22, Tab, 50, 20, .35f);
	Round(TabX, Y - 26, Tab, 52, 26, C);
	Words(Name, TabX + Tab / 2, Y - 20, 30, Cream, EAlign::Centre, true, false);
	Alpha = In;
	const float Top = Y + 14 + (High - Rows.Num() * 42) / 2;
	for (int32 i = 0; i < Rows.Num(); ++i) { Words(Letters(Rows[i]), TextX, Top + i * 42, 30, Script, EAlign::Left, false, false); }
	Alpha = 1;
	if (bDone)
	{
		Paws(bYou ? X + Wide - 250 : X + Wide - 44, Y + High - 34 + 4 * FMath::Sin(LineAge * 6), 12, C);
	}
	Hints(Keys, X + Wide - 8, H - 70, EAlign::Right);
}

/** Everything said in this scene so far, the newest at the bottom. */
void ANLHud::DrawLog()
{
	ANLStory* Story = Game->Story;
	const float LW = 1080, X = W / 2 - LW / 2, Top = 196, End = H - 170;
	Panel(0, 0, W, H, Dim(Ink, .55f));
	Sheet(X, 76, LW, H - 200, 34);
	Words(TEXT("Everything said so far"), X + 56, 104, 44, Script, EAlign::Left, true, false, LW - 112);
	struct FSaid { FString Name; TArray<FString> Rows; float Y; };
	TArray<FSaid> All;
	float Long = 0;
	for (int32 i = 0; i <= Story->Line; ++i)
	{
		const FLine& L = Story->Lines[i];
		All.Add({ L.Who == "You" ? FString(CatKinds[Game->Cat->CatIndex].Name) : L.Who, Wrap(L.Text, 26, LW - 220), Long });
		Long += All.Last().Rows.Num() * 37 + (L.Who.IsEmpty() ? 26 : 62);
	}
	const float Most = FMath::Max(0.f, Long - (End - Top));
	Story->LogUp = FMath::Clamp(Story->LogUp, 0.f, Most);
	const float From = Top - Most + Story->LogUp;
	auto Fits = [&](float Y, float High) { return Y >= Top - 4 && Y + High <= End + 4; };
	for (const FSaid& Q : All)
	{
		float Y = From + Q.Y;
		if (!Q.Name.IsEmpty())
		{
			if (Fits(Y, 58)) { Avatar(Q.Name, X + 92, Y + 32, 27); }
			if (Fits(Y, 34)) { Words(Q.Name, X + 146, Y, 26, FMath::Lerp(ColourOf(Q.Name), Script, .25f), EAlign::Left, true, false); }
			Y += 36;
		}
		for (const FString& R : Q.Rows)
		{
			if (Fits(Y, 32)) { Words(R, X + 146, Y, 26, Q.Name.IsEmpty() ? Dim(Script, .66f) : Script, EAlign::Left, false, false); }
			Y += 37;
		}
	}
	if (Most > 0) // How far along
	{
		const float Track = End - Top, Knob = FMath::Max(50.f, Track * Track / Long);
		Round(X + LW - 40, Top, 8, Track, 4, Dim(Script, .12f));
		Round(X + LW - 40, Top + (Track - Knob) * (1 - Story->LogUp / Most), 8, Knob, 4, Coral);
	}
	Hints({ { bPadLast ? TEXT("Left stick") : TEXT("Wheel"), TEXT("Scroll") }, { bPadLast ? TEXT("B") : TEXT("L"), TEXT("Close") } }, X + LW - 8, H - 92, EAlign::Right);
}

/** Munji or Leo, with a face so it is clear who is talking. */
void ANLHud::DrawRadio()
{
	const ANLStory* Story = Game->Story;
	if (Story->Air.IsEmpty() || Story->AirTime <= 0)
	{
		return;
	}
	const FLine& L = Story->Air[0];
	const float In = FMath::InterpEaseOut(0.f, 1.f, FMath::Clamp(Story->AirTime * 4, 0.f, 1.f), 3.f), Wide = 590, X = 40;
	const TArray<FString> Rows = Wrap(L.Text, 23, Wide - 176);
	const float High = FMath::Max(118.f, 72 + Rows.Num() * 31.f), Y = H - 190 - High;
	Alpha = In;
	Shift.X = -70 * (1 - In);
	Glass(X, Y, Wide, High, 30, .84f);
	Avatar(L.Who, X + 68, Y + High / 2 + 2 * FMath::Sin(Story->AirTime * 9), 47);
	const FLinearColor C = FMath::Lerp(ColourOf(L.Who), Cream, .25f);
	const float Name = Words(L.Who, X + 138, Y + 17, 26, C, EAlign::Left, true, false);
	if (!Story->IsHere(L.Who))
	{
		Icon(EIcon::Radio, X + 138 + Name + 22, Y + 33, 24, Dim(C, .5f + .5f * FMath::Abs(FMath::Sin(Story->AirTime * 4))));
	}
	for (int32 i = 0; i < Rows.Num(); ++i) { Words(Rows[i], X + 138, Y + 53 + i * 31, 23, Cream, EAlign::Left, false, false); }
	Alpha = 1;
	Shift.X = 0;
}

void ANLHud::DrawNames()
{
	const APlayerController* PC = GetOwningPlayerController();
	for (const AFolk* F : Game->Town->Folk)
	{
		if (!IsValid(F) || F->IsDown() || F->IsHidden())
		{
			continue;
		}
		const float D = FVector::Dist(F->GetActorLocation(), Game->Cat->Spot());
		const bool bTalk = F->BubbleTime > 0;
		const bool bHurt = F->IsFoe() && F->Health < F->MaxHealth;
		const bool bWatch = F->Alert > .05f && F->IsFoe() && F->Mind != EMind::Fight;
		const bool bPhone = F->Mind == EMind::Report;
		if (D > 2600 || !(bTalk || bHurt || bWatch || bPhone || (!F->Title.IsEmpty() && D < 1000)))
		{
			continue;
		}
		FVector2D P;
		if (!PC->ProjectWorldLocationToScreen(F->GetActorLocation() + FVector(0, 0, 78 * F->GetActorScale3D().Z), P, true))
		{
			continue;
		}
		P /= S;
		if (P.X < -250 || P.X > W + 250 || P.Y < -100 || P.Y > H + 400)
		{
			continue; // Beside the camera, where the sums throw it miles away
		}
		const float Near = FMath::GetMappedRangeValueClamped(FVector2D(400, 2600), FVector2D(1, .78f), D); // Further away, a little smaller
		if (bPhone)
		{
			const float Wag = 4 * FMath::Sin(GetWorld()->GetTimeSeconds() * 22);
			Disc(P.X + Wag, P.Y - 32, 23, Cream);
			Disc(P.X + Wag, P.Y - 32, 20, Coral);
			Icon(EIcon::Exclaim, P.X + Wag, P.Y - 32, 28, Cream);
			P.Y -= 60;
		}
		else if (bWatch)
		{
			// Fills up as the guard makes up his mind
			Disc(P.X, P.Y - 26, 21, Dim(Ink, .82f));
			Arc(P.X, P.Y - 26, 16, 6, 0, 360 * FMath::Min(1.f, F->Alert), F->Alert > .6f ? Coral : Gold);
			Icon(EIcon::Eye, P.X, P.Y - 26, 17, Cream);
			P.Y -= 52;
		}
		if (bHurt)
		{
			const float Wide = F->bBoss ? 230 : 84;
			Bar(P.X - Wide / 2, P.Y - 10, Wide, 9, F->Health / F->MaxHealth, Coral, Dim(Ink, .75f));
			P.Y -= 20;
		}
		if (bTalk)
		{
			const float Size = 22 * Near;
			const TArray<FString> Rows = Wrap(F->Bubble, Size, 420);
			float Wide = 0;
			for (const FString& Q : Rows) { Wide = FMath::Max(Wide, float(Measure(Q, Size).X)); }
			const float High = Rows.Num() * Size * 1.32f + 20, Pop = FMath::Min(1.f, F->BubbleTime * 5);
			Alpha = Pop;
			P.X = FMath::Clamp(P.X, Wide / 2 + 40, W - Wide / 2 - 40);
			P.Y = FMath::Clamp(P.Y, High + 40, H - 60);
			const float X = P.X - Wide / 2 - 18, Y = P.Y - High - 14;
			Shade(X, Y + 5, Wide + 36, High, 26, .40f);
			Icon(EIcon::Arrow, P.X, P.Y - 9, -26, Paper); // Turned over, it makes the tail
			Round(X, Y, Wide + 36, High, 19, Paper);
			for (int32 i = 0; i < Rows.Num(); ++i) { Words(Rows[i], P.X, Y + 8 + i * Size * 1.32f, Size, Script, EAlign::Centre, false, false); }
			Alpha = 1;
		}
		else if (!F->Title.IsEmpty() && D < 1000)
		{
			Alpha = FMath::GetMappedRangeValueClamped(FVector2D(760, 1000), FVector2D(1, 0), D);
			const float Wide = Measure(F->Title, 22, true).X;
			if (P.X < Wide / 2 + 20 || P.X > W - Wide / 2 - 20 || P.Y < 50 || P.Y > H)
			{
				Alpha = 1;
				continue;
			}
			Round(P.X - Wide / 2 - 15, P.Y - 40, Wide + 30, 34, 17, Dim(F->IsFoe() ? Of(0x8A2F33) : Ink, .62f));
			Words(F->Title, P.X, P.Y - 37, 22, Cream, EAlign::Centre, true, false);
			Alpha = 1;
		}
	}
}

/** Where to go: the story, and Wrench with a spare when the car has given up. */
void ANLHud::DrawMarker()
{
	FVector At;
	bool bNew = false;
	if (!Game->Town->Help.IsZero())
	{
		Pointer(Game->Town->Help, Of(0xE08A3C), EIcon::Wrench, Cream);
	}
	if (Game->InRun())
	{
		At = Game->RunGates[Game->RunAt];
	}
	else if (Game->Thief.IsValid())
	{
		At = Game->Thief->GetActorLocation();
	}
	else if (!Game->Story->Target(At))
	{
		if (!Game->Story->Lead(At))
		{
			return;
		}
		bNew = true;
	}
	const bool bThief = Game->Thief.IsValid() && !Game->InRun();
	Pointer(At, bThief ? Coral : bNew ? Teal : Gold, Game->InRun() ? EIcon::Flag : bNew ? EIcon::Exclaim : bThief ? EIcon::Paw : EIcon::Star, bNew || bThief ? Cream : Script);
}

/** A marker over a place. It slides round the edge of the screen when the place is out of view. */
void ANLHud::Pointer(FVector At, FLinearColor C, EIcon I, FLinearColor On)
{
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
	FVector2D Dir = FVector2D::ZeroVector;
	if (!bFront || !Frame.IsInside(P))
	{
		Dir = bFront ? P - FVector2D(W / 2, H / 2) : FVector2D(Local.Y, -Local.Z + FMath::Abs(Local.X) * .15f);
		Dir = Dir.IsNearlyZero() ? FVector2D(0, 1) : Dir.GetSafeNormal();
		const float KX = FMath::Abs(Dir.X) > .001f ? (W / 2 - 80) / FMath::Abs(Dir.X) : 1e6f, KY = FMath::Abs(Dir.Y) > .001f ? 330 / FMath::Abs(Dir.Y) : 1e6f;
		P = FVector2D(W / 2, H / 2 - 40) + Dir * FMath::Min(KX, KY);
	}
	const float Beat = 1 + .06f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 4);
	if (!Dir.IsZero())
	{
		// A nose that points the way
		const float A = FMath::RadiansToDegrees(FMath::Atan2(Dir.X, -Dir.Y));
		Arc(P.X, P.Y, 27, 5, A - 28, A + 28, C);
	}
	Cell(EIcon::Glow, P.X - 34, P.Y - 30, 68, 68, Dim(Deep, .6f));
	Disc(P.X, P.Y, 19 * Beat, Cream);
	Disc(P.X, P.Y, 16 * Beat, C);
	Icon(I, P.X, P.Y, 21 * Beat, On);
	const float Rise = At.Z - Game->Cat->Spot().Z;
	Words(FString::Printf(TEXT("%d m%s"), FMath::RoundToInt(D / 100), Rise > 300 ? TEXT("  up") : Rise < -300 ? TEXT("  down") : TEXT("")), P.X, P.Y + 25, 20, Cream, EAlign::Centre);
}

/** The cat's face with its health around it, and beside it only what is in use. */
void ANLHud::DrawVitals()
{
	const APlayerCat* Cat = Game->Cat;
	const FCatKind& Kind = CatKinds[Cat->CatIndex];
	const float Ready = FMath::Clamp(1 - Cat->AbilityWait / Kind.Cooldown, 0.f, 1.f), Part = Cat->Health / Cat->MaxHealth;
	SeenHealth = SeenHealth <= 0 ? Part : FMath::FInterpTo(SeenHealth, Part, Dt, 5); // The loss drains away behind the bar
	const bool bChange = Part < .995f || Cat->Stamina < Cat->MaxStamina * .98f || Ready < 1 || Cat->IsAiming() || Cat->Treat != ETreat::None || Cat->Car || Game->Save->Lives != SeenLives || Game->Town->Paws() > 0 || Game->ShowsHints() || Age < 4;
	SeenLives = Game->Save->Lives;
	Alpha = Show(Vital, bChange, 3.5f);
	Shift.X = -40 * (1 - Alpha);
	if (Alpha < .01f)
	{
		Alpha = 1;
		Shift.X = 0;
		return;
	}
	const float X = 104, Y = H - 108, R = 46;
	const bool bLow = Part < .3f;
	Avatar(Kind.Name, X, Y, R);
	Arc(X, Y, R + 13, 11, -148, 148, Dim(Ink, .78f));
	Arc(X, Y, R + 13, 7, -148, -148 + 296 * SeenHealth, Dim(Cream, .75f));
	Arc(X, Y, R + 13, 7, -148, -148 + 296 * Part, bLow ? FMath::Lerp(Coral, Cream, .3f + .3f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 9)) : Leaf);
	Round(X - 34, Y + R + 1, 68, 30, 15, Ink);
	Icon(EIcon::Heart, X - 14, Y + R + 16, 19, Coral);
	Words(FString::FromInt(Game->Save->Lives), X + 11, Y + R + 1, 23, Cream, EAlign::Centre, true, false);
	const float BX = X + R + 34;
	float BY = Y + 30;
	if (!Cat->Car)
	{
		// The ability, with its own small clock
		const float Wide = Measure(Kind.Ability, 21).X + 106;
		Round(BX, BY - 21, Wide, 42, 21, Dim(Ink, .66f));
		Arc(BX + 21, BY, 15, 4, 0, 360, Dim(Cream, .18f));
		Arc(BX + 21, BY, 15, 4, 0, 360 * Ready, Ready >= 1 ? Mint : Dim(Mint, .7f));
		Icon(EIcon::Bolt, BX + 21, BY, 19, Ready >= 1 ? Gold : Dim(Cream, .45f));
		KeyCap(KeyName("Ability"), BX + 46, BY - 11, 18);
		Words(Kind.Ability, BX + 88, BY - 14, 21, Dim(Cream, Ready >= 1 ? 1 : .55f), EAlign::Left, false, false);
		if (Cat->bHas[Cat->Gadget])
		{
			static const EIcon Tools[] = { EIcon::Slingshot, EIcon::Hairball, EIcon::Yarn, EIcon::Laser };
			const FGadgetKind& G = GadgetKinds[Cat->Gadget];
			const FString T = G.Pack ? FString::Printf(TEXT("%s  %d"), G.Name, Cat->Ammo[Cat->Gadget]) : FString(G.Name);
			const float GX = BX + Wide + 10, GW = Measure(T, 21).X + 62;
			Round(GX, BY - 21, GW, 42, 21, Cat->IsAiming() ? Dim(Coral, .92f) : Dim(Ink, .66f));
			Icon(Tools[Cat->Gadget], GX + 24, BY, 26, Cream);
			Words(T, GX + 44, BY - 14, 21, Cream, EAlign::Left, false, false);
		}
	}
	BY -= 40;
	const float Breath = Cat->Stamina / Cat->MaxStamina;
	if (Breath < .985f)
	{
		Bar(BX + 4, BY, 210, 9, Breath, Breath < .25f ? Coral : Gold, Dim(Ink, .7f));
	}
	if (Cat->Treat != ETreat::None)
	{
		const int32 Left = FMath::CeilToInt(Cat->TreatTime);
		const FString Clock = FString::Printf(TEXT("%d:%02d"), Left / 60, Left % 60);
		const float Wide = Measure(Treats[int32(Cat->Treat)].Short, 21).X + Measure(Clock, 21).X + 74;
		Round(BX, BY - 46, Wide, 38, 19, Dim(Ink, .66f));
		Icon(EIcon::Cup, BX + 22, BY - 27, 24, Gold);
		const float End = Words(Treats[int32(Cat->Treat)].Short, BX + 42, BY - 40, 21, Cream, EAlign::Left, false, false);
		Words(Clock, BX + 56 + End, BY - 40, 21, Gold, EAlign::Left, false, false);
	}
	Alpha = 1;
	Shift.X = 0;
}

void ANLHud::Money(float X, float Y, EAlign A)
{
	const FString T = FString::Printf(TEXT("$%d"), FMath::RoundToInt(Game->MoneyShown));
	const float Wide = Measure(T, 30, true).X + 78;
	X -= A == EAlign::Right ? Wide : 0;
	Glass(X, Y, Wide, 54, 27, .74f);
	Icon(EIcon::Coin, X + 30, Y + 27, 36, Gold);
	Words(T, X + 54, Y + 9, 30, Cream, EAlign::Left, true, false);
}

/** Money when it changes, and the paws of the police while they are after you. */
void ANLHud::DrawPurse()
{
	const ATown* Town = Game->Town;
	const bool bMoney = Game->Save->Money != SeenMoney;
	SeenMoney = Game->Save->Money;
	Alpha = Show(Purse, bMoney || Age < 3 || Game->Cat->Prompt.Contains(TEXT("$")), 4);
	if (Alpha > .01f)
	{
		Shift.X = 40 * (1 - Alpha);
		Money(W - 40, 36, EAlign::Right);
		Shift.X = 0;
	}
	Alpha = 1;
	if (Town->Paws() != SeenPaws)
	{
		PawAge = 0;
		SeenPaws = Town->Paws();
	}
	PawAge += Dt;
	if (Town->Paws() > 0)
	{
		const float Y = 36 + 66 * Purse.A, Wide = 5 * 42 + 40, X = W - 40 - Wide;
		const bool bBlink = Town->IsHidden() && FMath::Fmod(GetWorld()->GetTimeSeconds(), .6f) < .3f;
		Glass(X, Y, Wide, 60, 30, .74f);
		for (int32 i = 0; i < 5; ++i)
		{
			const bool bOn = i < Town->Paws();
			const float Pop = bOn && i == Town->Paws() - 1 ? 1 + .7f * FMath::Exp(-PawAge * 6) : 1;
			Paws(X + 41 + i * 42, Y + 30, 16 * Pop, bOn ? (bBlink ? Dim(Gold, .35f) : Gold) : Dim(Cream, .14f));
		}
		if (Town->IsHidden())
		{
			Words(TEXT("Out of sight"), W - 60, Y + 66, 20, Cream, EAlign::Right);
		}
	}
}

/** What to do. After a while the card fades and only the words stay. */
void ANLHud::DrawGoal()
{
	FString Head, Goal, Clock, Face;
	FLinearColor C = Gold;
	bool bLate = false;
	EIcon I = EIcon::Star;
	const FStep* Step = Game->Story->Step();
	FVector At;
	if (Game->InRun())
	{
		Head = Game->RunName;
		Goal = FString::Printf(TEXT("%d of %d"), Game->RunAt, Game->RunGates.Num());
		Clock = FString::Printf(TEXT("%.1f s"), FMath::Max(0.f, Game->RunLeft));
		bLate = Game->RunLeft < 8;
		I = EIcon::Flag;
	}
	else if (Step && !Step->Goal.IsEmpty())
	{
		Head = Game->Story->Current()->Title;
		Goal = Step->Need ? Step->Goal + FString::Printf(TEXT("  (%d of %d)"), FMath::Clamp(Step->Got(), 0, Step->Need), Step->Need) : Step->Goal;
		if (Step->Limit > 0)
		{
			const float Left = FMath::Max(0.f, Step->Limit * (Game->Prefs->bGentle ? 1.4f : 1) - Game->Story->StepTime);
			Clock = FString::Printf(TEXT("%.0f s left"), Left);
			bLate = Left < 15;
		}
	}
	else if (!Step && Game->Story->Lead(At))
	{
		Face = Game->Story->LeadName();
		Goal = Face.IsEmpty() ? FString(TEXT("Your story starts on the pier")) : FString::Printf(TEXT("%s wants a word"), *Face);
		C = Mint;
	}
	GoalAge += Dt;
	if (Goal != SeenGoal)
	{
		SeenGoal = Goal;
		GoalAge = 0;
	}
	float Y = 36;
	if (!Goal.IsEmpty())
	{
		const float Card = Show(Busy, GoalAge < 9 || !Clock.IsEmpty() || Game->ShowsHints(), .1f), In = FMath::InterpEaseOut(0.f, 1.f, FMath::Min(1.f, GoalAge * 3), 3.f);
		const TArray<FString> Rows = Wrap(Goal, 25, 520);
		float Wide = Head.IsEmpty() ? 0 : Measure(Head, 27, true).X;
		for (const FString& R : Rows) { Wide = FMath::Max(Wide, float(Measure(R, 25).X)); }
		Wide += 116;
		const float High = 34 + (Head.IsEmpty() ? 0 : 38) + Rows.Num() * 34 + (Clock.IsEmpty() ? 0 : 44);
		Alpha = In * (.74f + .26f * Card); // Never without its dark back, or it is lost on a sunny roof
		Glass(36, Y, Wide, High, 26, .74f);
		Alpha = In * (.82f + .18f * Card);
		Shift.X = -30 * (1 - In);
		if (Face.IsEmpty())
		{
			Disc(74, Y + 38, 22, Dim(C, .95f));
			Icon(I, 74, Y + 38, 28, Script);
		}
		else
		{
			Avatar(Face, 74, Y + High / 2, 25);
		}
		float K = Y + 17;
		if (!Head.IsEmpty())
		{
			Words(Head, 112, K - 3, 27, C, EAlign::Left, true);
			K += 38;
		}
		for (const FString& R : Rows)
		{
			Words(R, 112, K, 25, Cream);
			K += 34;
		}
		if (!Clock.IsEmpty())
		{
			Icon(EIcon::Clock, 124, K + 20, 26, bLate ? Coral : Gold);
			Words(Clock, 146, K + 4, 28, bLate ? Coral : Gold, EAlign::Left, true);
		}
		Alpha = 1;
		Shift.X = 0;
		Y += High + 14;
	}
	if (Game->ShowsHints())
	{
		DrawHints(Y);
	}
}

void ANLHud::DrawHints(float Y)
{
	const APlayerCat* Cat = Game->Cat;
	const FString Move = bPadLast ? KeyName("Forward") : KeyName("Forward") + TEXT(" ") + KeyName("Left") + TEXT(" ") + KeyName("Back") + TEXT(" ") + KeyName("Right");
	TArray<FKeyHint> L;
	if (Cat->Car)
	{
		L = { { Move, TEXT("Drive and steer") }, { KeyName("Jump"), TEXT("Handbrake") }, { KeyName("Meow"), TEXT("Horn") }, { KeyName("Radio"), TEXT("Radio") }, { KeyName("Use"), TEXT("Get out") } };
	}
	else
	{
		L = { { Move, TEXT("Move") }, { KeyName("Sprint"), TEXT("Sprint") }, { KeyName("Sneak"), TEXT("Sneak, or let go of a wall") },
			{ KeyName("Jump"), TEXT("Jump. At a wall, hold ") + KeyName("Forward") + TEXT(" to climb") }, { KeyName("Claw"), TEXT("Claw, or pounce at speed") },
			{ KeyName("Dodge"), TEXT("Dodge") }, { KeyName("Use"), TEXT("Use, talk, drive") }, { KeyName("Ability"), CatKinds[Cat->CatIndex].AbilityHelp }, { KeyName("Meow"), TEXT("Meow") } };
		if (Cat->bHas[0] || Cat->bHas[1] || Cat->bHas[2] || Cat->bHas[3])
		{
			L.Add({ KeyName("Aim"), TEXT("Aim, then ") + KeyName(bPadLast ? "Fire" : "Claw") + TEXT(" to fire") });
			L.Add({ KeyName("Gadget"), TEXT("Next gadget") });
		}
	}
	L.Add({ KeyName("Map"), TEXT("Map") });
	L.Add({ KeyName("Quests"), TEXT("Quest list") });
	L.Add({ KeyName("Bag"), TEXT("Bag") });
	if (!bPadLast) { L.Add({ KeyName("Photo"), TEXT("Take a photo") }); }
	L.Add({ bPadLast ? TEXT("Menu") : TEXT("Esc"), TEXT("Menu") });
	L.Add({ KeyName("Hints"), TEXT("Show or hide this list") });
	float Keys = 0, Wide = 0;
	for (const FKeyHint& Q : L)
	{
		Keys = FMath::Max(Keys, KeyCap(Q.Key, 0, 0, 18, false));
		Wide = FMath::Max(Wide, float(Measure(Q.What, 20).X));
	}
	Glass(36, Y, Keys + Wide + 66, L.Num() * 33 + 26, 24, .62f);
	for (const FKeyHint& Q : L)
	{
		KeyCap(Q.Key, 58, Y + 19, 18);
		Words(Q.What, 58 + Keys + 18, Y + 17, 20, Dim(Cream, .92f), EAlign::Left, false, false);
		Y += 33;
	}
}

void ANLHud::DrawPrompt(const FString& T)
{
	const float Wide = Keyed(T, 0, 0, 27, Cream, EAlign::Left, false, false) + 60;
	Glass(W / 2 - Wide / 2, H - 252, Wide, 64, 32, .80f);
	Keyed(T, W / 2, H - 238, 27, Cream, EAlign::Centre, false);
}

void ANLHud::DrawCar()
{
	const ACar* Car = Game->Cat->Car;
	const float X = W - 420, Y = H - 104, Part = FMath::Abs(Car->Forward()) / (Car->TopSpeed * 1.25f), Well = Car->Health / Car->MaxHealth;
	Cell(EIcon::Glow, X - 110, Y - 104, 220, 220, Dim(Deep, .6f));
	Disc(X, Y, 68, Dim(Ink, .80f));
	Arc(X, Y, 58, 8, -130, 130, Dim(Cream, .14f));
	Arc(X, Y, 58, 8, -130, -130 + 260 * FMath::Min(1.f, Part), Part > .8f ? Coral : Gold);
	Words(FString::Printf(TEXT("%d"), FMath::RoundToInt(FMath::Abs(Car->Forward()) * .036f * 1.6f)), X, Y - 32, 46, Cream, EAlign::Centre, true, false);
	Words(TEXT("km/h"), X, Y + 16, 18, Dim(Cream, .7f), EAlign::Centre, false, false);
	// How much more it will take. Red comes at the same third as the smoke
	const bool bBad = Well < 1 / 3.f;
	const FLinearColor C = bBad ? Coral : Well < .55f ? Gold : Mint;
	const float BX = X - 330, Beat = bBad ? .5f + .5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 6) : 0;
	Glass(BX, Y - 26, 244, 52, 26, .78f);
	Icon(EIcon::Wrench, BX + 32, Y, 30 + 4 * Beat, bBad ? Coral : Dim(Cream, .85f));
	Bar(BX + 58, Y - 8, 164, 16, Well, C, Dim(Cream, .16f));
}

/** The vault: stop the needle in the gap four times. */
void ANLHud::DrawLock()
{
	const ANLStory* Story = Game->Story;
	const float X = W / 2, Y = H / 2 - 20;
	Cell(EIcon::Glow, X - 290, Y - 280, 580, 580, Dim(Deep, .85f));
	Disc(X, Y, 158, Of(0x3A3346));
	Disc(X, Y, 148, Of(0x241D30));
	Arc(X, Y, 128, 26, 0, 360, Of(0x3A3346));
	for (int32 i = 0; i < 24; ++i) { Arc(X, Y, 128, 14, i * 15 - .6f, i * 15 + .6f, Dim(Cream, .25f)); }
	Arc(X, Y, 128, 26, Story->Notch - 19, Story->Notch + 19, Gold);
	Arc(X, Y, 122, 48, Story->Needle - 1.6f, Story->Needle + 1.6f, Cream);
	Disc(X, Y, 92, Of(0x17111F));
	for (int32 i = 0; i < 4; ++i)
	{
		Disc(X - 48 + i * 32, Y + 34, 9, i < Story->Pins ? Mint : Dim(Cream, .16f));
	}
	Icon(EIcon::Lock, X, Y - 22, 62, Cream);
	const FString T = KeyName("Use") + TEXT("  when the needle is in the gap");
	const float Wide = Keyed(T, 0, 0, 25, Cream, EAlign::Left, false, false) + 56;
	Glass(X - Wide / 2, Y + 186, Wide, 60, 30, .8f);
	Keyed(T, X, Y + 199, 25, Cream, EAlign::Centre, false);
}

void ANLHud::DrawPlay()
{
	Fx::Draw(Canvas, S);
	const APlayerCat* Cat = Game->Cat;
	const ATown* Town = Game->Town;
	const float T = GetWorld()->GetTimeSeconds();
	if (Cat->HurtTime < .5f)
	{
		Cell(EIcon::Vignette, 0, 0, W, H, Of(0xC4281E, .75f * (1 - Cat->HurtTime * 2)), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	}
	else if (Cat->Health < Cat->MaxHealth * .3f && !Cat->IsKnockedOut())
	{
		Cell(EIcon::Vignette, 0, 0, W, H, Of(0xC4281E, .22f + .10f * FMath::Sin(T * 5)), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	}
	if (Cat->VanishTime > 0)
	{
		Cell(EIcon::Vignette, 0, 0, W, H, Of(0x2B1B55, .9f), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
	}
	DrawNames();
	DrawMarker();
	DrawVitals();
	DrawPurse();
	DrawRadio();
	DrawMap(W - 284, H - 284, 244, 244, FVector2D(Cat->Spot()), .0235f, false);
	DrawGoal();
	if (Cat->Car)
	{
		DrawCar();
	}
	if (Cat->IsAiming())
	{
		Arc(W / 2, H / 2, 13, 2.5f, 0, 360, Dim(Cream, .8f));
		Disc(W / 2, H / 2, 4.5f, Ink);
		Disc(W / 2, H / 2, 3, Gold);
	}
	if (!Cat->Prompt.IsEmpty() && !Game->FishState)
	{
		DrawPrompt(Cat->Prompt);
	}
	if (const FStep* Step = Game->Story->Step(); Step && Game->Story->HoldTime > 0)
	{
		Bar(W / 2 - 120, H - 176, 240, 12, Game->Story->HoldTime / Step->Hold, Gold, Dim(Ink, .75f));
	}
	if (Game->Story->bCracking)
	{
		DrawLock();
	}
	DrawFishing();
	if (Game->PopTime > 0)
	{
		const float Fade = FMath::Min(1.f, Game->PopTime * 2);
		Alpha = Fade;
		Shift.Y = -14 * (1 - Fade);
		const float Size = 27;
		const TArray<FString> Lines = Wrap(Game->PopText, Size, 860);
		float Wide = 0;
		for (const FString& L : Lines) { Wide = FMath::Max(Wide, float(Measure(L, Size).X)); }
		Wide += 92;
		Glass(W / 2 - Wide / 2, 146, Wide, 24 + Lines.Num() * 36, 30, .78f);
		Paws(W / 2 - Wide / 2 + 34, 176, 12, Gold);
		for (int32 i = 0; i < Lines.Num(); ++i) { Words(Lines[i], W / 2 + 18, 158 + i * 36, Size, Cream, EAlign::Centre, false, false); }
		Shift.Y = 0;
		Alpha = 1;
	}
	if (Game->SaveShown > 0) // A paw that turns while the game is saved
	{
		Alpha = FMath::Min(1.f, Game->SaveShown * 2) * FMath::Min(1.f, (2 - Game->SaveShown) * 5);
		const float Wide = Measure(TEXT("Saved"), 20).X + 62, X = W - 304 - Wide;
		Round(X, H - 74, Wide, 38, 19, Dim(Ink, .66f));
		Arc(X + 22, H - 55, 13, 3, 0, 360, Dim(Cream, .18f));
		Arc(X + 22, H - 55, 13, 3, 0, 360 * FMath::Min(1.f, 2 - Game->SaveShown), Mint);
		Paws(X + 22, H - 55, 6, Cream);
		Words(TEXT("Saved"), X + 42, H - 68, 20, Cream, EAlign::Left, false, false);
		Alpha = 1;
	}
	if (Game->RecapTime > 0 && Game->BannerTime <= 0) // Where was I?
	{
		const float In = FMath::Min(1.f, (9 - Game->RecapTime) * 1.5f) * FMath::Min(1.f, Game->RecapTime * 2);
		const float Wide = FMath::Max3(float(Measure(Game->Recap[0], 27).X), float(Measure(Game->Recap[1], 27).X), 300.f) + 150, X = W / 2 - Wide / 2, Y = 264;
		Alpha = In;
		Shift.Y = -18 * (1 - In);
		Glass(X, Y, Wide, 156, 32, .82f);
		Disc(X + 56, Y + 78, 32, Coral);
		Icon(EIcon::Book, X + 56, Y + 78, 40, Cream);
		Words(TEXT("Where were we?"), X + 108, Y + 18, 26, Gold, EAlign::Left, true, false);
		Words(Game->Recap[0], X + 108, Y + 58, 27, Cream, EAlign::Left, false, false);
		Words(Game->Recap[1], X + 108, Y + 98, 27, Mint, EAlign::Left, false, false);
		Shift.Y = 0;
		Alpha = 1;
	}
	if (Cat->IsKnockedOut())
	{
		Panel(0, 0, W, H, Dim(Deep, .55f));
		Cell(EIcon::Vignette, 0, 0, W, H, Dim(Deep, .9f), FVector2D(.02f, .02f), FVector2D(.98f, .98f));
		Sticker(Town->Paws() > 0 ? TEXT("BUSTED") : TEXT("LIFE LOST"), W / 2, H / 2 - 130, 136, Coral, EAlign::Centre, 7);
		const int32 Left = FMath::Max(0, Game->Save->Lives - 1);
		for (int32 i = 0; i < 9; ++i)
		{
			Icon(EIcon::Heart, W / 2 + (i - 4) * 46, H / 2 + 66, 38, i < Left ? Coral : Dim(Cream, .18f));
		}
		Words(FString::Printf(TEXT("%d to go"), Left), W / 2, H / 2 + 100, 30, Cream, EAlign::Centre);
	}
}

void ANLHud::DrawFishing()
{
	if (!Game->FishState)
	{
		return;
	}
	const float T = GetWorld()->GetRealTimeSeconds(), X = W / 2;
	if (Game->FishState == 2)
	{
		Sticker(TEXT("A bite!"), X, 350 + 6 * FMath::Sin(T * 30), 100, Gold, EAlign::Centre, 6);
	}
	DrawPrompt(Game->FishState == 1 ? FString(TEXT("Wait for a bite...")) : Game->FishState == 2 ? KeyName("Use") + TEXT("  now!") : TEXT("Hold ") + KeyName("Use") + TEXT(" to pull. Stay with the fish"));
	if (Game->FishState < 3)
	{
		return;
	}
	const float L = X + 330, Top = 260, High = 480, Half = Game->PullReach() * High;
	auto At = [&](float V) { return Top + (1 - V) * High; };
	const bool bOn = FMath::Abs(Game->Pull - Game->Swim) < Game->PullReach();
	Glass(L - 18, Top - 18, 146, High + 36, 34, .82f);
	Round(L, Top, 70, High, 24, Of(0x1E5563));
	for (int32 i = 0; i < 7; ++i) // Bubbles
	{
		const float Up = FMath::Frac(T * (.10f + .02f * i) + i * .37f);
		Disc(L + 14 + FMath::Frac(i * .618f) * 42, Top + High - 14 - Up * (High - 28), 3 + i % 3, Dim(Cream, .22f * (1 - Up)));
	}
	const float From = FMath::Max(Top, At(Game->Pull) - Half), To = FMath::Min(Top + High, At(Game->Pull) + Half);
	Round(L, From, 70, To - From, 20, bOn ? Dim(Leaf, .92f) : Dim(Cream, .40f));
	Icon(EIcon::Fish, L + 35, At(Game->Swim), 54, bOn ? Cream : Gold);
	Round(L + 84, Top, 26, High, 13, Dim(Deep, .7f));
	const float Reel = FMath::Max(26.f, High * Game->Reeled);
	Round(L + 84, Top + High - Reel, 26, Reel, 13, Game->Reeled < .25f ? Coral : Gold);
}

void ANLHud::DrawArcade()
{
	const float T = GetWorld()->GetRealTimeSeconds(), FW = 720, FH = 800, X0 = W / 2 - FW / 2, Y0 = 150;
	const FLinearColor Cyan(.10f, .85f, .95f), Hot(1, .16f, .55f), Dark(.012f, .010f, .040f);
	Panel(0, 0, W, H, Dim(Deep, .55f));
	Cell(EIcon::Glow, X0 - 400, -200, FW + 800, H + 400, Dim(Hot, .18f));
	Sheet(X0 - 40, Y0 - 126, FW + 80, FH + 232, 46, FLinearColor(.075f, .035f, .14f));
	Round(X0 - 10, Y0 - 10, FW + 20, FH + 20, 22, Hot);
	Round(X0, Y0, FW, FH, 14, Dark);
	for (int32 i = 0; i < 46; ++i) // Stars
	{
		const float SX = FMath::Frac(i * .6180f), SY = FMath::Frac(i * .381f + T * (.010f + .008f * (i % 3)));
		Panel(X0 + 8 + SX * (FW - 16), Y0 + 8 + SY * (FH - 16), 3, 3, FLinearColor(.4f, .4f, .8f, .25f + .25f * (i % 3)));
	}
	Sticker(TEXT("SARDINE DROP"), W / 2, Y0 - 104, 66, Cyan, EAlign::Centre, 4);
	Words(FString::Printf(TEXT("%05d"), Game->ArcadeScore), X0 + 20, Y0 + 12, 42, Cream, EAlign::Left, true);
	Words(FString::Printf(TEXT("Best  %05d"), FMath::Max(Game->ArcadeScore, Game->Save->ArcadeBest)), X0 + FW - 20, Y0 + 18, 27, Gold, EAlign::Right, true);
	for (int32 i = 0; i < Game->ArcadeLives; ++i)
	{
		Icon(EIcon::Heart, X0 + 36 + i * 38, Y0 + 86, 32, Hot);
	}
	for (const ANLGame::FDrop& D : Game->Drops)
	{
		const float X = X0 + D.X * FW, Y = Y0 + D.Y * FH;
		if (Y < Y0 + 24 || Y > Y0 + FH - 24)
		{
			continue;
		}
		if (D.Kind == 2) // A cucumber
		{
			Round(X - 36, Y - 14, 72, 28, 14, FLinearColor(.10f, .55f, .12f));
			Round(X - 30, Y - 11, 60, 7, 3, FLinearColor(.35f, .8f, .25f, .7f));
			for (int32 i = -1; i < 2; ++i) { Disc(X + i * 18, Y + 3, 3, FLinearColor(.5f, .9f, .3f)); }
		}
		else
		{
			if (D.Kind) { Cell(EIcon::Glow, X - 60, Y - 60, 120, 120, Dim(Gold, .45f + .2f * FMath::Sin(T * 12))); }
			Icon(EIcon::Fish, X, Y, 64, D.Kind ? Gold : FLinearColor(.55f, .72f, .90f));
		}
	}
	// The cat, with its mouth open
	{
		const float X = X0 + Game->ArcadeX * FW, Y = Y0 + .91f * FH;
		const FLinearColor C = Game->ArcadeHurt > 0 && FMath::Fmod(T, .12f) < .06f ? White : FLinearColor(1, .42f, .08f);
		for (const float Side : { -1.f, 1.f })
		{
			Icon(EIcon::Arrow, X + Side * 25, Y - 34, 40, C); // Ears
		}
		Disc(X, Y, 42, C);
		for (const float Side : { -1.f, 1.f })
		{
			Disc(X + Side * 16, Y - 10, 9, Cream);
			Disc(X + Side * 16, Y - 11, 5, Dark);
		}
		Disc(X, Y + 16, 11, Dark);
	}
	const FString Go = bPadLast ? TEXT("A") : TEXT("Enter"), Out = bPadLast ? TEXT("B") : TEXT("Esc");
	if (Game->bArcadeOver)
	{
		Round(X0 + 30, Y0 + 240, FW - 60, 300, 30, Dim(Deep, .92f));
		Words(Game->bArcadeBest ? TEXT("NEW BEST") : TEXT("GAME OVER"), W / 2, Y0 + 268, 90, Game->bArcadeBest ? Gold : Hot, EAlign::Centre, true);
		Words(FString::Printf(TEXT("Tickets paid out   +$%d"), Game->ArcadeScore / 20), W / 2, Y0 + 390, 30, Cream, EAlign::Centre);
		Hints({ { Go, TEXT("Again for $2") }, { Out, TEXT("Leave") } }, W / 2, Y0 + 462, EAlign::Centre, 26);
	}
	else if (Game->ArcadeTime < 5)
	{
		Words(TEXT("Catch the sardines. Not the cucumbers"), W / 2, Y0 + 330, 32, Cream, EAlign::Centre);
	}
	Hints({ { bPadLast ? KeyName("Left") : KeyName("Left") + TEXT(" ") + KeyName("Right"), TEXT("Move") }, { Out, TEXT("Leave") } }, W / 2, Y0 + FH + 36, EAlign::Centre, 24);
}
