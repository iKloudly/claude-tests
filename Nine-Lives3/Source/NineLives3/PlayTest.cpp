// The -NLPlay self-test. It plays through the same input system as a person: real key, mouse and gamepad events.
#include "Cats.h"
#include "City.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

void ANLGame::Press(const FKey& K, bool bDown)
{
	if (bDown == Down.Contains(K))
	{
		return;
	}
	bDown ? (void)Down.Add(K, 1e9f) : (void)Down.Remove(K);
	GetWorld()->GetFirstPlayerController()->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
}

void ANLGame::Tap(const FKey& K)
{
	if (!Down.Contains(K))
	{
		Press(K, true);
		Down[K] = .07f;
	}
}

void ANLGame::Axis(const FKey& K, float V)
{
	GetWorld()->GetFirstPlayerController()->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, K, V, FApp::GetDeltaTime(), 1, FPlatformTime::Cycles64()));
}

/** Runs, jumps and climbs towards a point with W, Shift and Space, looking where it goes. */
void ANLGame::WalkTo(FVector To)
{
	for (const FKey& K : { EKeys::S, EKeys::A, EKeys::D }) { Press(K, false); } // Left over from the car
	const FVector P = Cat->Spot(), D = To - P;
	Cat->CameraYaw = D.Rotation().Yaw;
	const FVector F = D.GetSafeNormal2D();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(PlayTest), false, Cat);
	const bool bWall = GetWorld()->LineTraceSingleByChannel(Hit, P, P + F * 130, ECC_WorldStatic, Q);
	const bool bGround = !Cat->IsClimbing() && !Cat->GetCharacterMovement()->IsFalling();
	// Get your breath back before a wall, as anyone would
	bRest = bGround && bWall && To.Z > P.Z + 150 && Cat->Stamina < Cat->MaxStamina * (bRest ? .98f : .9f);
	Press(EKeys::W, !bRest);
	Press(EKeys::LeftShift, bGround && !bRest && Cat->Stamina > 12);
	if (bRest)
	{
		return;
	}
	const bool bEdge = !GetWorld()->LineTraceSingleByChannel(Hit, P + F * 70, P + F * 70 - FVector(0, 0, 160), ECC_WorldStatic, Q);
	if (bGround && (bWall || (bEdge && To.Z > P.Z - 250)))
	{
		Tap(EKeys::SpaceBar);
	}
}

void ANLGame::DriveTo(FVector To, float Dt)
{
	const float Speed = Cat->Car->Forward();
	if ((LogTime -= Dt) < 0)
	{
		LogTime = 1;
		UE_LOG(LogTemp, Display, TEXT("NL3 race gate %d, %.0f s left, at %.0f %.0f, speed %.0f, car %.0f"), RunAt, RunLeft, Cat->Spot().X, Cat->Spot().Y, Speed, Cat->Car->Health);
	}
	float Off = FMath::FindDeltaAngleDegrees(Cat->Car->GetActorRotation().Yaw, (To - Cat->Spot()).Rotation().Yaw);
	// After backing off, go round whatever was in the way instead of straight at it again
	if (Backing <= 0 && (Swerve -= Dt) > 0) { Off = FMath::FindDeltaAngleDegrees(Cat->Car->GetActorRotation().Yaw, (To - Cat->Spot()).Rotation().Yaw + SwerveTurn * 50); }
	Stuck = FMath::Abs(Speed) < 90 ? Stuck + Dt : FMath::Max(0.f, Stuck - Dt * .5f);
	if (Stuck > 1.2f)
	{
		Backing = 1.3f;
		SwerveTurn = Swerve > -4 ? -SwerveTurn : SwerveTurn;
		Swerve = 1.1f;
		Stuck = 0;
	}
	Backing -= Dt;
	// Brake for the corner at each gate
	const float Limit = FMath::Abs(Off) > 28 ? 700 : FVector::Dist2D(To, Cat->Spot()) < 2600 ? 1200 : 1900;
	const bool bBack = Backing > 0, bSlow = !bBack && Speed > Limit;
	Press(EKeys::W, !bBack && !bSlow);
	Press(EKeys::S, bBack || bSlow);
	Press(EKeys::D, bBack ? Off < 0 : Off > 5);
	Press(EKeys::A, bBack ? Off > 0 : Off < -5);
}

void ANLGame::WritePlayTest()
{
	auto Add = [this](const FString& What, float Limit, TFunction<void()> First, TFunction<bool()> Done, TFunction<void(float)> Each = nullptr) { Play.Add({ What, Limit, First, Done, Each }); };
	auto SpotAt = [this](const TCHAR* Prompt) { for (const FSpot& S : Spots) { if (S.Prompt == Prompt) { return S.At; } } return FVector::ZeroVector; };
	auto OnScreen = [this](EScreen S) { return [this, S] { return Screen == S; }; };
	Add(TEXT("opens on the title screen"), 5, [] {}, [this] { return Screen == EScreen::Title && StageTime > 1.5f; });
	Add(TEXT("Enter opens the save slots"), 2, [this] { Tap(EKeys::Enter); }, OnScreen(EScreen::Slots));
	Add(TEXT("an empty slot leads to choosing a cat"), 2, [this] { Tap(EKeys::Enter); }, OnScreen(EScreen::Cats));
	Add(TEXT("Down picks the next cat"), 2, [this] { Tap(EKeys::Down); }, [this] { return PickedCat == 1 && Cat->CatIndex == 1; });
	Add(TEXT("Enter starts the story with that cat"), 3, [this] { Tap(EKeys::Enter); }, [this] { return Story->InScene() && Save->CatIndex == 1; });
	Add(TEXT("E moves a scene on"), 3, [] {}, [this] { return Story->Line == 1; }, [this](float) { if (StageTime > .5f && Story->Line == 0) { Tap(EKeys::E); } });
	Add(TEXT("Esc skips the scene"), 2, [this] { Tap(EKeys::Escape); }, [this] { return !Story->InScene() && Screen == EScreen::Play; });
	Add(TEXT("W walks forward"), 3, [this] { Mark = Cat->Spot(); Press(EKeys::W, true); }, [this] { return FVector::Dist2D(Mark, Cat->Spot()) > 250; });
	Add(TEXT("the mouse turns the camera"), 2, [this] { Yaw = Cat->CameraYaw; }, [this] { return FMath::FindDeltaAngleDegrees(Yaw, Cat->CameraYaw) > 30; }, [this](float) { Axis(EKeys::MouseX, 2); });
	Add(TEXT("Space jumps"), 2, [this] { Tap(EKeys::SpaceBar); }, [this] { return Cat->GetCharacterMovement()->IsFalling(); });
	Add(TEXT("the gamepad stick walks"), 4, [this] { Mark = FVector::ZeroVector; }, [this] { return !Mark.IsZero() && FVector::Dist2D(Mark, Cat->Spot()) > 200; }, [this](float)
	{
		if (!Cat->GetCharacterMovement()->IsFalling() && Mark.IsZero()) { Mark = Cat->Spot(); }
		Axis(EKeys::Gamepad_LeftY, -1);
	});
	Add(TEXT("the gamepad jumps"), 2, [this] { Axis(EKeys::Gamepad_LeftY, 0); Tap(EKeys::Gamepad_FaceButton_Bottom); }, [this] { return Cat->GetCharacterMovement()->IsFalling(); });
	Add(TEXT("H hides the list of controls"), 2, [this] { Mark.X = ShowsHints(); Tap(EKeys::H); }, [this] { return Mark.X > 0 && !ShowsHints(); });
	Add(TEXT("H shows it again"), 2, [this] { Tap(EKeys::H); }, [this] { return ShowsHints(); });
	Add(TEXT("M opens the map"), 2, [this] { Tap(EKeys::M); }, OnScreen(EScreen::Map));
	Add(TEXT("Esc closes the map"), 2, [this] { Tap(EKeys::Escape); }, OnScreen(EScreen::Play));
	Add(TEXT("Esc pauses"), 2, [this] { Tap(EKeys::Escape); }, OnScreen(EScreen::Pause));
	Add(TEXT("the gamepad resumes"), 2, [this] { Tap(EKeys::Gamepad_FaceButton_Right); }, OnScreen(EScreen::Play));
	Add(TEXT("a key can be changed"), 3, [this] { Open(EScreen::Keys); Tap(EKeys::Enter); }, [this] { return KeyBinds()[0].Key == EKeys::P; }, [this](float) { if (Capture == 0 && StageTime > .3f) { Tap(EKeys::P); } });
	Add(TEXT("the changed key works"), 3, [this] { Open(EScreen::Play); Mark = Cat->Spot(); }, [this] { return FVector::Dist2D(Mark, Cat->Spot()) > 200; }, [this](float) { Press(EKeys::P, StageTime > .3f); });

	// The rest of the town, as it is once the story is over
	Add(TEXT("a finished save loads with its car"), 4, [this]
	{
		KeyBinds()[0].Key = EKeys::W;
		Story->Quit();
		Save->Mission = 6;
		Save->Money = 1000;
		Save->bOwnsCar = true;
		SaveGame();
		LoadGame(PickedSlot);
		Town->bNoPolice = true;
	}, [this] { bool bCar = false; for (ACar* C : Town->Cars) { bCar |= IsValid(C) && C->bOwned; } return bCar && Save->Money == 1000 && !Story->InMission(); });
	Add(TEXT("E opens Mabel's shop"), 3, [this, SpotAt] { Cat->Place(SpotAt(TEXT("Mabel's shop")) + FVector(0, 0, 10), 0); }, OnScreen(EScreen::Shop), [this](float) { if (StageTime > .5f) { Tap(EKeys::E); } });
	Add(TEXT("the shop sells a gadget"), 3, [this] { Mark.X = Save->Money; Pick = 1; }, [this] { return Cat->bHas[1] && Save->Money < Mark.X; }, [this](float) { if (StageTime > .3f && !Cat->bHas[1]) { Tap(EKeys::Enter); } });
	Add(TEXT("the gadget fires"), 4, [this] { Open(EScreen::Play); Cat->Place(City->Place("Market").Pos + FVector(0, 0, 60), 0); Cat->Gadget = 1; Mark.X = Cat->Ammo[1]; }, [this] { return Cat->Ammo[1] < Mark.X; },
		[this](float) { Press(EKeys::RightMouseButton, true); if (StageTime > .8f) { Press(EKeys::LeftMouseButton, true); } });
	Add(TEXT("climbs the bank from the street to the top"), 120, [this] { Cat->Place(City->Place("Bank").Pos + FVector(-1700, -1640, 60), 0); }, [this]
	{
		const FVector Top = Story->RoofOf("Bank", 1640, 160);
		return FVector::Dist(Cat->Spot(), Top) < 230 && !Cat->IsClimbing();
	}, [this](float) { WalkTo(Story->RoofOf("Bank", 1640, 160)); });
	Add(TEXT("the street race can be won"), 100, [this, SpotAt] { Cat->Place(SpotAt(TEXT("Street race")), 0); }, [this] { return Save->RaceBest > 0; }, [this](float Dt)
	{
		if (InRun() && Cat->Car) { bRan = true; 
			// Keep to the right, like the traffic
			const FVector G = RunGates[RunAt], From = RunAt ? RunGates[RunAt - 1] : FVector(600, 0, 60);
			const FVector Along = (G - From).GetSafeNormal2D(), On = FMath::ClosestPointOnSegment(Cat->Spot(), From, G);
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Along);
			float Lane = 190;
			for (const ACar* C : Town->Cars) // Overtake on the left
			{
				const FVector V = IsValid(C) && C != Cat->Car ? C->GetActorLocation() - Cat->Spot() : FVector::ZeroVector;
				if ((V | Along) > 100 && (V | Along) < 1500 && ((C->GetActorLocation() - From) | Right) > 60 && ((C->GetActorLocation() - From) | Right) < 420) { Lane = -110; }
			}
			DriveTo(On + Along * FMath::Min(Lane > 0 ? 1500. : 800., FVector::Dist2D(On, G)) + Right * Lane, Dt);
		}
		else if (StageTime > .6f && !bRan) { Tap(EKeys::E); }
	});
	Add(TEXT("the milk round can be won"), 200, [this, SpotAt] { BotGate = -1; Cat->LeaveCar(); Cat->Place(SpotAt(TEXT("Milk round")), 0); }, [this] { return Save->Deliveries > 0; }, [this](float)
	{
		if (InRun())
		{
			bRan = true;
			const FVector P = Cat->Spot();
			Stuck = Cat->GetVelocity().Size2D() < 60 ? Stuck + FApp::GetDeltaTime() : 0;
			if (BotGate != RunAt || BotRoute.IsEmpty() || Stuck > 3)
			{
				BotGate = RunAt;
				Stuck = 0;
				BotRoute = Town->FindRoute(P, RunGates[RunAt]);
			}
			if (BotRoute.Num() > 1 && FVector::Dist2D(P, BotRoute[0]) < 150) { BotRoute.RemoveAt(0); }
			WalkTo(FVector(BotRoute[0].X, BotRoute[0].Y, P.Z));
		}
		else if (StageTime > .6f && !bRan) { Tap(EKeys::E); }
	});
	Add(TEXT("the rooftop trial starts on a roof"), 1, [] {}, [SpotAt] { return SpotAt(TEXT("Rooftop trial")).Z > 900; });
	Add(TEXT("the rooftop trial can be won"), 140, [this, SpotAt] { Cat->Place(SpotAt(TEXT("Rooftop trial")), 0); }, [this] { return Save->RoofBest > 0; }, [this](float)
	{
		if (InRun()) { bRan = true; WalkTo(RunGates[RunAt]); }
		else if (StageTime > .6f && !bRan) { Tap(EKeys::E); }
	});
}

void ANLGame::TickPlayTest(float Dt)
{
	if (bStoryBot && Stage == 0 && !bDid)
	{
		// Straight from the opening scene to the credits, or from mission -From=3 for a shorter run
		Play.SetNum(6);
		Play.Add({ TEXT("plays the whole story with real keys"), 1500, [this]
		{
			int32 From = 1;
			if (FParse::Value(FCommandLine::Get(), TEXT("From="), From) && From > 1)
			{
				Story->Quit();
				Save->Mission = From - 1;
				Save->bOwnsCar = From > 3;
				Cat->bHas[0] = From > 2;
				Cat->Ammo[0] = 40;
				SaveGame();
				LoadGame(PickedSlot);
			}
			else { Story->SkipScene(); }
		}, [this] { return Screen == EScreen::Ending; }, [this](float D) { TickStoryBot(D); } });
	}
	// -Only=race keeps the opening, the finished save and the steps whose names contain "race"
	FString Only;
	if (Stage == 0 && !bDid && FParse::Value(FCommandLine::Get(), TEXT("Only="), Only))
	{
		for (int32 i = Play.Num() - 1; i > 6; --i)
		{
			if (!Play[i].What.Contains(TEXT("finished save")) && !Play[i].What.Contains(Only)) { Play.RemoveAt(i); }
		}
	}
	FrameSum += FApp::GetDeltaTime();
	++Frames;
	for (auto It = Down.CreateIterator(); It; ++It)
	{
		if ((It.Value() -= Dt) <= 0)
		{
			const FKey K = It.Key();
			Press(K, false);
			break;
		}
	}
	if (!Play.IsValidIndex(Stage))
	{
		StopTest();
		return;
	}
	if (!bStoryBot)
	{
		Cat->Health = Cat->MaxHealth;
	}
	FPlayStep& S = Play[Stage];
	if (!bDid)
	{
		bDid = true;
		bRan = false;
		StageTime = Stuck = Backing = 0;
		S.First();
		return;
	}
	if (S.Each)
	{
		S.Each(Dt);
	}
	const bool bDone = S.Done(), bLost = bRan && !InRun() && !bDone;
	if (bDone || bLost || StageTime > S.Limit)
	{
		const FString Where = bDone ? FString() : FString::Printf(TEXT(", at %s, screen %d, gate %d"), *Cat->Spot().ToCompactString(), int32(Screen), RunAt);
		Check(bDone, FString::Printf(TEXT("%s, %.1f s%s"), *S.What, StageTime, *Where));
		if (!bDone || S.Limit > 60)
		{
			Shot(FString::Printf(TEXT("k_%02d"), Stage));
		}
		TArray<FKey> Keys;
		Down.GetKeys(Keys);
		for (const FKey& K : Keys) { Press(K, false); }
		if (!bDone && Screen != EScreen::Play && S.Limit > 1)
		{
			Open(EScreen::Play);
		}
		RunGates.Reset();
		++Stage;
		bDid = false;
	}
}
