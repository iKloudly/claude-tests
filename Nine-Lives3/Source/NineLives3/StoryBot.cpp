// Plays the whole story with real key presses for the -NLPlay -Story self-test. Nothing here moves or heals the cat directly.
#include "Animal.h"
#include "Camera/PlayerCameraManager.h"
#include "City.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

namespace
{
	struct FRoom { const TCHAR* Name; float Half, Depth; };
	const FRoom Rooms[] = { { TEXT("Home"), 600, 1100 }, { TEXT("MilkBar"), 700, 1200 }, { TEXT("Garage"), 800, 1300 }, { TEXT("Arcade"), 700, 1200 }, { TEXT("Bank"), 1200, 2400 } };
}

/** Measures the ground everywhere a cat can stand, in squares of 80 cm. */
void ANLGame::MapGround()
{
	Ground.Init(-1, GridW * GridH);
	const FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Bot), false, Cat);
	for (int32 K = 0; K < Ground.Num(); ++K)
	{
		const FVector C = Square(K);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, C + FVector(0, 0, 230), C - FVector(0, 0, 150), Solid, Q) && !Hit.bStartPenetrating
			&& !GetWorld()->OverlapAnyTestByObjectType(Hit.ImpactPoint + FVector(0, 0, 52), FQuat::Identity, Solid, FCollisionShape::MakeSphere(38), Q))
		{
			Ground[K] = Hit.ImpactPoint.Z + 200; // Keeps every height above zero
		}
	}
}

FVector ANLGame::Square(int32 K) const
{
	return FVector(-17120 + (K % GridW) * 80, -12400 + (K / GridW) * 80, 0);
}

int32 ANLGame::SquareAt(FVector P) const
{
	// The nearest one that is clear
	const int32 X = FMath::RoundToInt((P.X + 17120) / 80), Y = FMath::RoundToInt((P.Y + 12400) / 80);
	int32 Best = -1;
	float Least = 1e12f;
	for (int32 J = -14; J <= 14; ++J)
	{
		for (int32 I = -14; I <= 14; ++I)
		{
			const int32 A = X + I, B = Y + J;
			if (A >= 0 && B >= 0 && A < GridW && B < GridH && Ground[B * GridW + A] >= 0 && I * I + J * J < Least)
			{
				Least = I * I + J * J;
				Best = B * GridW + A;
			}
		}
	}
	return Best;
}

bool ANLGame::StepOk(int32 A, int32 B) const
{
	return Ground[A] >= 0 && Ground[B] >= 0 && Ground[B] - Ground[A] < 58 && Ground[A] - Ground[B] < 70; // Two steps of a stair, or a short drop
}

/** A* over the ground, then straightened. */
void ANLGame::PlanRoute(FVector To)
{
	BotRoute.Reset();
	bNoWay = false;
	const FVector P = Cat->Spot(), Bank = City->Place("Bank").Pos;
	FVector End = To, Ledge = FVector::ZeroVector;
	// The bank's steps are too fine for the map, so go through the middle of its doors
	const FPlace Hall = City->Place("Bank");
	auto At = [&Hall](float X) { return Hall.Pos + FRotator(0, Hall.Yaw, 0).RotateVector(FVector(X, 0, 60)); };
	auto Deep = [&Hall](const FVector& Q) // 0 outside, 1 in the hall, 2 in the vault
	{
		const FVector L = FRotator(0, Hall.Yaw, 0).UnrotateVector(Q - Hall.Pos);
		return Q.Z > 400 || L.X > -20 || L.X < -3000 || FMath::Abs(L.Y) > 1200 ? 0 : L.X < -2400 ? 2 : 1;
	};
	const int32 Here = Deep(P), There = Deep(To);
	if (Here > 0 && Here != There)
	{
		if (Here == 2) { BotRoute.Add(At(-2550)); BotRoute.Add(At(-2150)); }
		if (There == 0) { BotRoute.Add(At(-350)); BotRoute.Add(At(480)); bNoWay = true; return; } // Plan again on the street
		if (There == 2) { BotRoute.Add(At(-2150)); BotRoute.Add(At(-2550)); }
		BotRoute.Add(To);
		return;
	}
	if (There > 0 && Here == 0 && P.Z < 400)
	{
		if (FVector::Dist2D(P, At(480)) < 200)
		{
			BotRoute.Add(At(-350));
			BotRoute.Add(To);
			return;
		}
		End = At(480);
		Ledge = At(-350);
	}
	// Olive's door is narrow for the map's squares too
	const FPlace Olive = City->Place("Home");
	auto Inside = [&Olive](const FVector& Q)
	{
		const FVector L = FRotator(0, Olive.Yaw, 0).UnrotateVector(Q - Olive.Pos);
		return Q.Z < 330 && L.X < -180 && L.X > -1280 && FMath::Abs(L.Y) < 600;
	};
	auto Door = [&Olive](float X) { return Olive.Pos + FRotator(0, Olive.Yaw, 0).RotateVector(FVector(X, 0, 60)); };
	if (P.Z < 330 && Inside(To) && !Inside(P))
	{
		if (FVector::Dist2D(P, Door(60)) < 110)
		{
			BotRoute.Add(Door(-380));
			BotRoute.Add(To);
			return;
		}
		End = Door(60);
		Ledge = Door(-380);
	}
	if (To.Z > 400)
	{
		if (P.Z > 400 && FVector::Dist2D(P, To) < 2200)
		{
			BotRoute.Add(To);
			return;
		}
		// Up a wall. The bank is easiest from the side, other buildings from the front
		End = FVector::Dist2D(To, Bank) < 3000 ? Bank + FVector(-1750, -1640, 60) : FVector(To.X, To.Y, 60);
		for (const FRoom& R : Rooms)
		{
			const FPlace L = City->Place(R.Name);
			const FVector Local = FRotator(0, L.Yaw, 0).UnrotateVector(To - L.Pos);
			if (R.Depth < 2000 && Local.X < 0 && Local.X > -1500 && FMath::Abs(Local.Y) < R.Half)
			{
				// Straight up beside the door, not through it
				End = L.Pos + FRotator(0, L.Yaw, 0).RotateVector(FVector(170, R.Half * .7f, 60));
				Ledge = L.Pos + FRotator(0, L.Yaw, 0).RotateVector(FVector(-300, R.Half * .7f, 0));
				Ledge.Z = To.Z;
			}
		}
	}
	else if (P.Z > 400 && FVector::Dist2D(P, To) < 1500)
	{
		// On the roof above somebody indoors: hop off the front, then look for the door
		for (const FRoom& R : Rooms)
		{
			const FPlace L = City->Place(R.Name);
			const FVector Local = FRotator(0, L.Yaw, 0).UnrotateVector(P - L.Pos);
			if (Local.X < 60 && Local.X > -1500 && FMath::Abs(Local.Y) < R.Half)
			{
				BotRoute.Add(L.Pos + FRotator(0, L.Yaw, 0).RotateVector(FVector(420, Local.Y, 60)));
				bNoWay = true; // Plan again on the ground
				return;
			}
		}
	}
	const int32 A = SquareAt(P), B = SquareAt(End);
	if (A < 0 || B < 0)
	{
		BotRoute.Add(To);
		return;
	}
	TArray<float> Cost;
	TArray<int32> Prev;
	Cost.Init(1e12f, Ground.Num());
	Prev.Init(-1, Ground.Num());
	struct FOpen { float F; int32 K; bool operator<(const FOpen& O) const { return F < O.F; } };
	TArray<FOpen> Open;
	auto Guess = [B](int32 K) -> float { return float(FVector2D::Distance(FVector2D(K % GridW, K / GridW), FVector2D(B % GridW, B / GridW))); };
	Cost[A] = 0;
	Open.HeapPush({ Guess(A), A });
	while (Open.Num())
	{
		FOpen O;
		Open.HeapPop(O);
		if (O.K == B) { break; }
		if (O.F > Cost[O.K] + Guess(O.K) + .01f) { continue; }
		for (int32 D = 0; D < 9; ++D)
		{
			const int32 I = D % 3 - 1, J = D / 3 - 1, X = O.K % GridW + I, Y = O.K / GridW + J, N = Y * GridW + X;
			if ((!I && !J) || X < 0 || Y < 0 || X >= GridW || Y >= GridH || !StepOk(O.K, N) || (I && J && (!StepOk(O.K, O.K + I) || !StepOk(O.K, O.K + J * GridW)))) { continue; }
			const float C = Cost[O.K] + (I && J ? 1.41f : 1);
			if (C < Cost[N])
			{
				Cost[N] = C;
				Prev[N] = O.K;
				Open.HeapPush({ C + float(Guess(N)), N });
			}
		}
	}
	TArray<int32> Way;
	bNoWay = Prev[B] < 0 && A != B;
	if (!bNoWay) { for (int32 K = B; K >= 0; K = Prev[K]) { Way.Insert(K, 0); } }
	else { UE_LOG(LogTemp, Display, TEXT("NL3 bot found no way from %s to %s, ground %.0f and %.0f, %d squares reached"), *P.ToCompactString(), *To.ToCompactString(), Ground[A] - 200, Ground[B] - 200, Prev.FilterByPredicate([](int32 K) { return K >= 0; }).Num()); }
	auto Straight = [this](int32 S, int32 E)
	{
		const FVector2D U(S % GridW, S / GridW), V(E % GridW, E / GridW);
		const int32 N = FMath::CeilToInt(FVector2D::Distance(U, V) * 2);
		int32 Was = S;
		for (int32 i = 1; i <= N; ++i)
		{
			const FVector2D W = FMath::Lerp(U, V, double(i) / N);
			const int32 K = FMath::RoundToInt(W.Y) * GridW + FMath::RoundToInt(W.X);
			if (!StepOk(Was, K)) { return false; }
			Was = K;
		}
		return true;
	};
	if (P.Z > 330 || Way.IsEmpty()) { BotRoute.Add(Square(A)); }
	for (int32 i = 0; i < Way.Num() - 1;)
	{
		int32 j = FMath::Min(i + 60, Way.Num() - 1);
		while (j > i + 1 && !Straight(Way[i], Way[j])) { --j; }
		BotRoute.Add(Square(Way[j]) + FVector(0, 0, Ground[Way[j]] - 140));
		i = j;
	}
	if (!Ledge.IsZero()) { BotRoute.Add(Ledge); }
	BotRoute.Add(To);
}

/** Heads for a point on foot. Returns true on arrival. */
bool ANLGame::MoveTo(FVector To, float Reach, float Dt)
{
	const FVector P = Cat->Spot();
	if (FVector::Dist2D(P, To) < Reach && FMath::Abs(P.Z - To.Z) < 150)
	{
		Press(EKeys::W, false);
		Press(EKeys::LeftShift, false);
		return true;
	}
	if (FVector::Dist2D(To, BotGoal) > 250 || BotRoute.IsEmpty() || (bNoWay && P.Z < 100 && Cat->GetCharacterMovement()->IsMovingOnGround()))
	{
		BotGoal = To;
		if (Ground.IsEmpty() || GroundStep != BotStep) { GroundStep = BotStep; MapGround(); }
		PlanRoute(To);
	}
	if (!bNoWay && P.Z > To.Z + 330 && To.Z < 400 && FVector::Dist2D(P, To) < 200) { PlanRoute(To); }
	while (BotRoute.Num() > 1 && FVector::Dist2D(P, BotRoute[0]) < 75) { BotRoute.RemoveAt(0); }
	// Somebody who walks into a bench goes round it
	Stuck = bRest || Cat->IsClimbing() || FVector::Dist(P, BotWas) > 25 ? 0 : Stuck + Dt;
	if ((BotWasTime -= Dt) < 0) { BotWasTime = .25f; BotWas = P; }
	if (Stuck > 1.1f)
	{
		Stuck = 0;
		Detour = .8f;
		DetourTurn = -DetourTurn;
		if (++Snags % 3 == 0) { PlanRoute(To); }
	}
	FVector Next = BotRoute[0];
	if (BotRoute.Num() > 1 && Next.Z < 400) { Next.Z = P.Z; }
	else if (To.Z < 330 && FMath::Abs(To.Z - P.Z) < 150) { Next.Z = P.Z; }
	if ((Detour -= Dt) > 0)
	{
		Next = P + (Next - P).GetSafeNormal2D().RotateAngleAxis(DetourTurn * 80, FVector::UpVector) * 400;
	}
	WalkTo(Next);
	return false;
}

/** Claws whoever is nearest. */
bool ANLGame::FightNear(float Range, float Dt, bool bAnyMind)
{
	const FVector P = Cat->Spot();
	AFolk* Best = nullptr;
	float Least = Range;
	for (AFolk* F : Town->Folk)
	{
		if (IsValid(F) && !F->IsDown() && F->IsFoe() && (bAnyMind || F->Mind == EMind::Fight) && FMath::Abs(F->GetActorLocation().Z - P.Z) < 260 && FVector::Dist(F->GetActorLocation(), P) < Least)
		{
			Least = FVector::Dist(F->GetActorLocation(), P);
			Best = F;
		}
	}
	if (!Best)
	{
		return false;
	}
	if (Least > 420)
	{
		MoveTo(Best->GetActorLocation(), 150, Dt);
		return true;
	}
	Cat->CameraYaw = (Best->GetActorLocation() - P).Rotation().Yaw;
	Press(EKeys::LeftShift, false);
	Press(EKeys::W, Least > 165);
	if ((ClickTime -= Dt) < 0 && Least < 240)
	{
		ClickTime = .26f;
		Tap(EKeys::LeftMouseButton);
	}
	if (Cat->Health < Cat->MaxHealth * .45f && Cat->HurtTime < .1f)
	{
		Tap(EKeys::C);
	}
	return true;
}

/** Drives by the street grid. */
bool ANLGame::Drive(FVector To, float Reach, float Dt)
{
	const FVector P = Cat->Spot();
	if (FVector::Dist2D(P, To) < Reach)
	{
		Press(EKeys::W, false);
		Press(EKeys::S, Cat->Car->Forward() > 120);
		return FMath::Abs(Cat->Car->Forward()) < 250;
	}
	if (FVector::Dist2D(To, BotGoal) > 500 || BotRoute.IsEmpty())
	{
		BotGoal = To;
		BotFrom = P;
		BotRoute.Reset();
		auto Nearest = [this](FVector A)
		{
			FIntPoint Best(0, 0);
			for (int32 i = 0; i < 6; ++i) { for (int32 j = 0; j < 5; ++j) { if (FVector::DistSquared2D(Town->Node(FIntPoint(i, j)), A) < FVector::DistSquared2D(Town->Node(Best), A)) { Best = FIntPoint(i, j); } } }
			return Best;
		};
		const FIntPoint A = Nearest(P), B = Nearest(To);
		for (const FIntPoint N : { A, FIntPoint(B.X, A.Y), B }) { BotRoute.Add(Town->Node(N)); }
		BotRoute.Add(To);
	}
	while (BotRoute.Num() > 1 && (FVector::Dist2D(P, BotRoute[0]) < 620 || (BotRoute.Num() > 2 && BotRoute[0].Equals(BotRoute[1])))) { BotFrom = BotRoute[0]; BotRoute.RemoveAt(0); }
	const FVector G = BotRoute[0];
	// Aim at the road ahead rather than the far junction, so that a car on the pavement comes back to it
	const FVector Along = (G - BotFrom).GetSafeNormal2D(), On = FMath::ClosestPointOnSegment(P, BotFrom, G);
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Along);
	float Lane = 170;
	for (const ACar* C : Town->Cars) // With a passenger, go round slower cars on the left
	{
		const FVector V = InRun() && IsValid(C) && C != Cat->Car ? C->GetActorLocation() - P : FVector::ZeroVector;
		const float Side = V.IsZero() ? 0 : (C->GetActorLocation() - BotFrom) | Right;
		if ((V | Along) > 100 && (V | Along) < 1500 && Side > 60 && Side < 420) { Lane = -110; }
	}
	DriveTo(BotRoute.Num() > 1 ? On + Along * FMath::Min(Lane > 0 ? 1300. : 800., FVector::Dist2D(On, G)) + Right * Lane : G, Dt);
	return false;
}

/** Gets away from the police: by car if there is one, and otherwise over the roofs. */
void ANLGame::Escape(float Dt)
{
	const FVector P = Cat->Spot();
	if (!Cat->Car && BotStepTime < 45)
	{
		for (ACar* C : Town->Cars)
		{
			if (IsValid(C) && C->bOwned && !C->IsWreck() && FVector::Dist(C->GetActorLocation(), P) < 3500)
			{
				if (MoveTo(C->DoorSpot(), 120, Dt) || FVector::Dist2D(P, C->GetActorLocation()) < 260) { Tap(EKeys::E); }
				return;
			}
		}
	}
	if (Cat->Car)
	{
		if (Hide.IsZero() || FVector::Dist2D(P, Hide) < 900)
		{
			float Far = 0;
			for (int32 i = 0; i < 6; ++i)
			{
				for (int32 j = 0; j < 5; ++j)
				{
					const FVector N = Town->Node(FIntPoint(i, j));
					const float D = FVector::Dist2D(N, P) + FMath::FRandRange(0.f, 3000.f);
					if (D > Far) { Far = D; Hide = N; }
				}
			}
		}
		Drive(Hide, 500, Dt);
		return;
	}
	if (Hide.Z < 1000) // Left over from the car
	{
		float Least = 1e12f;
		for (const FBox2D& R : City->RoofBoxes())
		{
			const FVector2D C = R.GetCenter();
			const float D = FVector2D::Distance(C, FVector2D(P));
			if (D < Least && D > 300) { Least = D; Hide = FVector(C, 1500); }
		}
	}
	if (FVector::Dist2D(P, Hide) > 260 || P.Z < 500) { WalkTo(FVector(Hide.X, Hide.Y, FMath::Max(1500., P.Z + 200))); }
	else { Press(EKeys::W, false); Press(EKeys::LeftShift, false); }
}

/** Breaks things in the market, by claw or from a distance. */
void ANLGame::Smash(FVector Around, bool bShoot, float Dt)
{
	const FVector P = Cat->Spot();
	if (FVector::Dist2D(P, Around) > 2600) { MoveTo(Around, 300, Dt); return; }
	AProp* Best = Target.Get();
	if ((TargetTime -= Dt) < 0 || (Best && bShoot && FVector::Dist(Best->GetActorLocation(), P) < 260)) { if (Best) { Skip.Add(Best); } Best = nullptr; }
	if (!Best)
	{
		float Least = 1e9f;
		for (TActorIterator<AProp> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist(It->GetActorLocation(), P);
			FHitResult Hit;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(Bot), false, Cat);
			Q.AddIgnoredActor(*It);
			if (Skip.Contains(*It) || FMath::Abs(It->GetActorLocation().Z - P.Z) > 150 || (bShoot && (D < 260 || GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 40), It->GetActorLocation() + FVector(0, 0, 25), ECC_WorldStatic, Q)))) { continue; }
			if (D < Least) { Least = D; Best = *It; }
		}
		Target = Best;
		TargetTime = bShoot ? 5 : 12;
	}
	const float Least = Best ? FVector::Dist(Best->GetActorLocation(), P) : 0;
	if (!Best) { MoveTo(Around, 200, Dt); return; }
	const FVector G = Best->GetActorLocation();
	if (!bShoot)
	{
		if (FVector::Dist2D(P, G) > 170) { MoveTo(G, 100, Dt); return; }
		Cat->CameraYaw = (G - P).Rotation().Yaw;
		Press(EKeys::LeftShift, false);
		Press(EKeys::W, FVector::Dist2D(P, G) > 85);
		if ((ClickTime -= Dt) < 0) { ClickTime = .35f; Tap(EKeys::LeftMouseButton); }
		return;
	}
	if (Least > 900) { MoveTo(G, 700, Dt); return; }
	Press(EKeys::W, false);
	Press(EKeys::LeftShift, false);
	Press(EKeys::RightMouseButton, true);
	const FRotator Aim = (G + FVector(0, 0, 25) - GetWorld()->GetFirstPlayerController()->PlayerCameraManager->GetCameraLocation()).Rotation();
	Cat->CameraYaw = Aim.Yaw;
	Cat->CameraPitch = FRotator::NormalizeAxis(Aim.Pitch);
	if ((ClickTime -= Dt) < 0) { ClickTime = .7f; Tap(EKeys::LeftMouseButton); }
}

void ANLGame::TickStoryBot(float Dt)
{
	static const bool bLoud = FParse::Param(FCommandLine::Get(), TEXT("Loud"));
	BotStepTime += Dt;
	if ((LogTime -= Dt) < 0)
	{
		LogTime = 3;
		const FVector At = Cat->Spot(), N = BotRoute.Num() ? BotRoute[0] : FVector::ZeroVector;
		UE_LOG(LogTemp, Display, TEXT("NL3 bot %d at %.0f %.0f %.0f to %.0f %.0f, %d legs, health %.0f, stamina %.0f, paws %d%s%s"), BotStep, At.X, At.Y, At.Z, N.X, N.Y, BotRoute.Num(), Cat->Health, Cat->Stamina, Town->Paws(), Cat->IsClimbing() ? TEXT(", climbing") : TEXT(""), Cat->Car ? TEXT(", driving") : TEXT(""));
	}
	if (BotStepTime > 168 && !bShot) { bShot = true; Shot(FString::Printf(TEXT("b_%d"), BotStep)); }
	if (Screen == EScreen::Choice)
	{
		if ((ClickTime -= Dt) < 0) { ClickTime = .4f; Tap(bLoud && Pick == 0 ? EKeys::Down : EKeys::Enter); }
		return;
	}
	if (Screen != EScreen::Play) { return; }
	if (Cat->IsKnockedOut())
	{
		Falls += !bWasOut;
		bWasOut = true;
		BotRoute.Reset();
		return;
	}
	bWasOut = false;
	const int32 Key = Story->InMission() ? Story->Mission * 100 + Story->At : 10000 + Save->Mission;
	if (Key != BotStep)
	{
		if (BotStep >= 0) { UE_LOG(LogTemp, Display, TEXT("NL3 story %d took %.0f s, health %.0f, knocked out %d times"), BotStep, BotStepTime, Cat->Health, Falls); }
		BotStep = Key;
		BotStepTime = Stuck = Detour = 0;
		bShot = false;
		BotRoute.Reset();
		Hide = FVector::ZeroVector;
		TArray<FKey> Keys;
		Down.GetKeys(Keys);
		for (const FKey& K : Keys) { Press(K, false); }
	}
	if (Story->InScene())
	{
		if (BotStepTime > .5f && (ClickTime -= Dt) < 0) { ClickTime = .3f; Tap(EKeys::E); }
		return;
	}
	FVector P = Cat->Spot(), To;
	const FStep* S = Story->Step();
	if (BotStepTime > 170)
	{
		Check(false, FString::Printf(TEXT("story bot is stuck at %d, %s, at %s, paws %d, knocked out %d times"), BotStep, S ? *S->Goal : TEXT("finding the next mission"), *P.ToCompactString(), Town->Paws(), Falls));
		if (S) { S->Cheat(); }
		else if (Story->NextStart(To)) { Town->ClearHeat(); Cat->Place(To + FVector(110, 0, 10), 180); }
		BotStepTime = 100;
		return;
	}
	if (!Story->InMission())
	{
		if (Town->Paws() > 0) { Escape(Dt); }
		else if (Story->NextStart(To) && MoveTo(To, 170, Dt)) { Tap(EKeys::E); }
		return;
	}
	const FString& G = S->Goal;
	if (G.StartsWith(TEXT("Lose the police"))) { Escape(Dt); return; }
	if (G.StartsWith(TEXT("Steal the red car")) || (G.StartsWith(TEXT("Drive the red car")) && !Cat->Car))
	{
		To = S->Where();
		ACar* Red = nullptr;
		for (ACar* C : Town->Cars) { if (IsValid(C) && FVector::Dist(C->GetActorLocation(), To) < 50) { Red = C; } }
		if (Red) { To = Red->DoorSpot(); }
		if (MoveTo(To, 70, Dt) && (ClickTime -= Dt) < 0) { ClickTime = .4f; Tap(EKeys::E); }
		return;
	}
	if (G.StartsWith(TEXT("Drive the red car")) && Cat->Car) { Drive(S->Where(), 430, Dt); return; }
	if (!S->Where)
	{
		return; // Between steps
	}
	if (Cat->Car)
	{
		if (G.StartsWith(TEXT("Take the deed home"))) { Drive(S->Where(), 600, Dt); }
		else { Tap(EKeys::E); }
		return;
	}
	if (G.StartsWith(TEXT("Teach")) || G.StartsWith(TEXT("Beat"))) { if (!FightNear(6000, Dt, true) && S->Where) { MoveTo(S->Where(), 100, Dt); } return; }
	if (G.StartsWith(TEXT("Pet")))
	{
		if (MoveTo(S->Where(), 130, Dt) && (ClickTime -= Dt) < 0) { ClickTime = .5f; Tap(EKeys::E); }
		return;
	}
	if (G.StartsWith(TEXT("Wreck"))) { Smash(S->Where(), false, Dt); return; }
	if (G.StartsWith(TEXT("Hold right click"))) { Smash(S->Where(), true, Dt); return; }
	Press(EKeys::RightMouseButton, false);
	if (Story->bCracking && !bLoud)
	{
		Press(EKeys::E, false);
		if (FMath::Abs(FMath::FindDeltaAngleDegrees(Story->Needle + (120 + Story->Pins * 38) * .02f, Story->Notch)) < 8 && (ClickTime -= Dt) < 0) { ClickTime = .25f; Tap(EKeys::E); }
		return;
	}
	if (FightNear(750, Dt, false)) { Press(EKeys::E, false); return; }
	To = S->Where();
	const bool bPlanted = G.StartsWith(TEXT("Reach the vault")) && bLoud && Story->HoldTime == 0 && BotPlant > 0;
	if (bPlanted) { BotPlant -= Dt; MoveTo(To + FVector(0, 900, 0), 150, Dt); return; }
	if (S->Hold > 0)
	{
		const bool bNear = FVector::Dist(P, To) < S->Reach * .85f;
		if (!bNear) { MoveTo(To, 90, Dt); }
		else { Press(EKeys::W, false); Press(EKeys::LeftShift, false); }
		if (bNear && Down.Contains(EKeys::E) && G.StartsWith(TEXT("Reach the vault")) && bLoud && Story->HoldTime > .28f) { BotPlant = 3; }
		Press(EKeys::E, bNear);
		return;
	}
	MoveTo(To, 90, Dt);
}
