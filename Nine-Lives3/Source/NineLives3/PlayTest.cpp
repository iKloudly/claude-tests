// The -NLPlay self-test. It plays through the same input system as a person: real key, mouse and gamepad events.
#include "Camera/CameraActor.h"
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
	if ((LogTime -= FApp::GetDeltaTime()) < 0)
	{
		LogTime = 1;
		UE_LOG(LogTemp, Display, TEXT("NL3 walk gate %d, %.0f %.0f %.0f to %.0f %.0f %.0f, climbing %d, breath %.0f"), RunAt, P.X, P.Y, P.Z, To.X, To.Y, To.Z, Cat->IsClimbing(), Cat->Stamina);
	}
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
	const float Limit = FMath::Abs(Off) > 28 ? 700 : FVector::Dist2D(To, Cat->Spot()) < 2600 ? 1200 : RunName == TEXT("Taxi shift") ? 1300 : 1900; // Passengers prefer to arrive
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
	Add(TEXT("the mouse turns the camera"), 5, [this] { Yaw = Cat->CameraYaw; }, [this] { return FMath::FindDeltaAngleDegrees(Yaw, Cat->CameraYaw) > 30; }, [this](float) { Axis(EKeys::MouseX, 2); });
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
	Add(TEXT("a key can be changed"), 3, [this] { Open(EScreen::Keys); Tap(EKeys::Enter); }, [this] { return KeyBinds()[0].Key == EKeys::O; }, [this](float) { if (Capture == 0 && StageTime > .3f) { Tap(EKeys::O); } });
	Add(TEXT("the changed key works"), 3, [this] { Open(EScreen::Play); Mark = Cat->Spot(); }, [this] { return FVector::Dist2D(Mark, Cat->Spot()) > 200; }, [this](float) { Press(EKeys::O, StageTime > .3f); });

	// The rest of the town, as it is once the story is over
	Add(TEXT("a finished save loads with its car"), 4, [this]
	{
		KeyBinds()[0].Key = EKeys::W;
		Story->Quit();
		Save->Mission = Tale::Count;
		Save->Money = 1000;
		Save->bOwnsCar = true;
		SaveGame();
		LoadGame(PickedSlot);
		Town->bNoPolice = true;
	}, [this] { bool bCar = false; for (ACar* C : Town->Cars) { bCar |= IsValid(C) && C->bOwned; } return bCar && Save->Money == 1000 && !Story->InMission(); });
	Add(TEXT("E opens Mabel's shop"), 3, [this, SpotAt] { Cat->Place(SpotAt(TEXT("Mabel's shop")) + FVector(0, 0, 10), 0); }, OnScreen(EScreen::Shop), [this](float) { if (StageTime > .5f) { Tap(EKeys::E); } });
	Add(TEXT("the shop sells a gadget"), 3, [this] { Mark.X = Save->Money; Pick = 1; }, [this] { return Cat->bHas[1] && Save->Money < Mark.X; }, [this](float) { if (StageTime > .3f && !Cat->bHas[1]) { Tap(EKeys::Enter); } });
	Add(TEXT("E opens the café"), 3, [this, SpotAt] { Open(EScreen::Play); Cat->Place(SpotAt(TEXT("Order at the café")) + FVector(0, 0, 10), 0); }, OnScreen(EScreen::Cafe), [this](float) { if (StageTime > .5f) { Tap(EKeys::E); } });
	Add(TEXT("an iced americano keeps the cat going"), 3, [this] { Pick = 0; }, [this] { return Cat->Treat == ETreat::Coffee && Cat->TreatTime > 170; }, [this](float) { if (StageTime > .3f && Cat->Treat == ETreat::None) { Tap(EKeys::F); } });
	Add(TEXT("E opens the workshop"), 3, [this, SpotAt] { Open(EScreen::Play); Cat->Place(SpotAt(TEXT("Wrench's workshop")) + FVector(0, 0, 10), 0); }, OnScreen(EScreen::Garage), [this](float) { if (StageTime > .5f) { Tap(EKeys::E); } });
	Add(TEXT("the car gets new paint"), 3, [this] { Pick = 1; }, [this] { return Save->Paint == 1; }, [this](float) { if (StageTime > .3f && Save->Paint == 0) { Tap(EKeys::Enter); } });
	Add(TEXT("the car gets a bigger engine"), 3, [this] { Pick = CarPaints.Num(); Mark.X = Story->OwnCar() ? Story->OwnCar()->TopSpeed : 1e9; }, [this] { return Story->OwnCar() && Story->OwnCar()->TopSpeed > Mark.X; }, [this](float) { if (StageTime > .3f && Save->Engine == 0) { Tap(EKeys::Enter); } });
	Add(TEXT("E opens the clothes rack"), 3, [this, SpotAt] { Open(EScreen::Play); Cat->Place(SpotAt(TEXT("Try on clothes")) + FVector(0, 0, 10), 0); }, OnScreen(EScreen::Wardrobe), [this](float) { if (StageTime > .5f) { Tap(EKeys::E); } });
	Add(TEXT("a straw hat goes on the cat"), 3, [this] { Pick = 0; }, [this] { return Save->Closet.Contains("HatStraw") && Cat->Worn[0] == "HatStraw"; }, [this](float) { if (StageTime > .3f && Save->Closet.IsEmpty()) { Tap(EKeys::Enter); } });
	Add(TEXT("the hat stays on outside the shop"), 3, [this] { Open(EScreen::Play); }, [this] { return StageTime > .5f && Cat->Worn[0] == "HatStraw"; });
	Add(TEXT("the roof can be furnished"), 6, [this] { Save->Money += 900; for (const FPiece& P : Pieces) { Save->Roof.AddUnique(P.Mesh); } Furnish(); Cat->Place(OnRoof(520, 20) + FVector(0, 0, 60), 0); }, [this] { return StageTime > 1.5f && Screen == EScreen::Roof; }, [this](float) { if (Screen == EScreen::Play && StageTime > .6f) { Tap(EKeys::E); } });
	Add(TEXT("on the roof, Munji and Leo come to lie on the deck"), 8, [this] { Open(EScreen::Play); City->SetHour(20); Cat->Place(OnRoof(760, -330) + FVector(0, 0, 60), City->Place("Home").Yaw); Mark.Y = 0; bShot = false; }, [this] { return Mark.Y > 0 && StageTime > 4; },
		[this](float) { if (Mark.Y == 0 && StageTime > .8f) { Tap(EKeys::E); Mark.Y = 1; } if (StageTime > 3.6f && !bShot) { bShot = true; Shot(TEXT("nr_roof")); } });
	Add(TEXT("a fish can be caught"), 90, [this] { bShot = false; Cat->Place(City->Place("Pier").Pos + FVector(250, 330, 60), 90); Mark.X = Save->Caught.Num(); Tap(EKeys::E); }, [this] { return Save->Caught.Num() > Mark.X; }, [this](float)
	{
		if (!FishState && StageTime > .8f && FMath::Fmod(StageTime, 1.f) < .05f) { Tap(EKeys::E); }
		if (FishState == 2) { Tap(EKeys::E); }
		if (FishState == 3) { Press(EKeys::E, Pull + PullSpeed * .35f < Swim); if (Reeled > .5f && !bShot) { bShot = true; Shot(TEXT("nr_fishing")); } }
	});
	Add(TEXT("Sardine Drop can be played"), 90, [this] { bShot = false; Press(EKeys::E, false); Mark.X = Save->ArcadeBest; StartArcade(); }, [this] { return ArcadeScore >= 120 && bShot; }, [this](float)
	{
		if (bArcadeOver) { StartArcade(); } // Bad luck. Another coin
		const FDrop* Next = nullptr; // The lowest sardine
		for (const FDrop& D : Drops) { if (D.Kind < 2 && D.Y < .9f && (!Next || D.Y > Next->Y)) { Next = &D; } }
		Press(EKeys::D, Next && Next->X > ArcadeX + .02f);
		Press(EKeys::A, Next && Next->X < ArcadeX - .02f);
		if (ArcadeScore >= 60 && !bShot) { bShot = true; Shot(TEXT("nr_arcade")); }
	});
	Add(TEXT("a holiday photo goes in the album"), 8, [this] { Press(EKeys::A, false); Press(EKeys::D, false); City->SetHour(21); Cat->Place(City->Place("Arcade").Pos + FVector(0, -900, 60), 90); Open(EScreen::Play); }, [this] { return Save->Album.Num() > 0 && StageTime > 3; }, [this](float) { if (StageTime > 1 && Screen == EScreen::Play && !Save->Album.Num()) { Tap(EKeys::P); } if (StageTime > 2 && Screen == EScreen::Photo) { Tap(EKeys::SpaceBar); } });
	Add(TEXT("the album shows the photo"), 4, [this] { bShot = false; Open(EScreen::Album); }, [this] { return StageTime > 1.6f && AlbumPhoto(TEXT("Tokyo")); }, [this](float) { Pick = 0; if (StageTime > 1 && !bShot) { bShot = true; Shot(TEXT("nr_album")); } });
	Add(TEXT("a neighbour can be given a fish"), 12, [this] { Open(EScreen::Play); City->SetHour(12); Save->Bag.Add(TEXT("Pollock"), 1); Save->Quests.AddUnique(TEXT("sunrise")); if (const AFolk* F = Story->Cast("Tofu")) { Cat->Place(F->GetActorLocation() + FVector(0, 130, 10), -90); } }, [this] { return !Save->Bag.Contains(TEXT("Pollock")) && Story->InScene() && StageTime > 1; }, [this](float) { if (FMath::Fmod(StageTime, .9f) < .03f) { Tap(EKeys::E); } });
	Add(TEXT("a purse thief can be caught"), 40, [this] { bShot = false; Press(EKeys::A, false); Press(EKeys::D, false); Open(EScreen::Play); Cat->Place(Town->CornerAt(1, 1, 0) + FVector(0, 0, 60), 0); Mark.X = Save->Money; LastEvent = 0; }, [this] { return Save->Money >= Mark.X + 45; }, [this](float)
	{
		if (!Thief.IsValid() && StageTime > 1 && EventKind == 0) { StartEvent(1); }
		if (Thief.IsValid() && StageTime > 3)
		{
			if (!bShot) { bShot = true; Shot(TEXT("nr_thief")); }
			if (StageTime > 6) { Cat->Place(Thief->GetActorLocation() + FVector(0, 0, 10), 0); } // Catching it on foot is for people
		}
	});
	Add(TEXT("a stranger can be lent the bus fare"), 40, [this] { bShot = false; EndEvent(); Save->bLent = false; City->SetHour(12); Cat->Place(Town->CornerAt(1, 1, 0) + FVector(0, 0, 60), 0); Mark.X = Save->Money; }, [this] { return Save->bLent && Save->Money == Mark.X - 5; }, [this](float)
	{
		if (!EventKind && StageTime > 1 && FMath::Fmod(StageTime, .5f) < .03f) { StartEvent(2); }
		if (EventKind != 2 || !Victim.IsValid()) { return; }
		if (FVector::Dist(Victim->GetActorLocation(), Cat->Spot()) > 200) { WalkTo(Victim->GetActorLocation()); }
		else
		{
			Press(EKeys::W, false);
			if (!bShot) { bShot = true; Mark.Z = StageTime; Shot(TEXT("nr_stranger")); }
			else if (StageTime > Mark.Z + .5f) { Tap(EKeys::E); }
		}
	});
	Add(TEXT("the stranger pays it back tenfold, even after loading the save"), 40, [this] { SaveGame(); Save->bLent = false; LoadGame(PickedSlot); City->SetHour(12); Cat->Place(Town->CornerAt(1, 1, 0) + FVector(0, 0, 60), 0); Mark.X = Save->bLent ? Save->Money : 1e9; }, [this] { return !Save->bLent && Save->Money == Mark.X + 50; }, [this](float)
	{
		if (!EventKind && Save->bLent && StageTime > 1 && FMath::Fmod(StageTime, .5f) < .03f) { StartEvent(2); }
	});
	Add(TEXT("a race with Munji can be won, and she runs it herself"), 90, [this] { bShot = false; EndEvent(); BotGate = -1; Mark = FVector(Save->Money, 0, 0); Cat->Place(Town->CornerAt(1, 2, 2) + FVector(0, 0, 60), 0); if (AFolk* F = Story->Cast("Munji")) { F->SetActorLocation(Cat->Spot() + FVector(120, 0, 10), false, nullptr, ETeleportType::TeleportPhysics); Mark.Z = F->bFollow ? 1 : 0; } }, [this] { return Save->Money == Mark.X + 20 && Mark.Y > 1500; }, [this](float)
	{
		const AFolk* F = Story->Cast("Munji");
		if (InRun())
		{
			bRan = true;
			Mark.Y = F && Racer.IsValid() ? FMath::Max(Mark.Y, 1. * FVector::Dist2D(F->GetActorLocation(), Hide)) : Mark.Y; // How far she has come
			WalkTo(RunGates[RunAt]); // Straight across the park, as she does
			if (!bShot && RunLimit - RunLeft > 3) { bShot = true; Shot(TEXT("nr_race")); }
		}
		else if (!bRan && StageTime > 1)
		{
			if (!EventKind) { StartEvent(3); }
			else if (EventTime > .8f) { Hide = F->GetActorLocation(); Tap(EKeys::E); }
		}
	});
	Add(TEXT("a pocket can be picked from behind"), 30, [this] { bShot = false; EndEvent(); Mark.X = Save->Money; Cat->Place(Town->CornerAt(1, 1, 0) + FVector(0, 0, 60), 0); }, [this] { return Save->Money > Mark.X && StageTime > 1; }, [this](float)
	{
		Press(EKeys::LeftControl, true);
		AFolk* Near = nullptr;
		for (AFolk* F : Town->Folk) { if (IsValid(F) && F->Side == ESide::Civilian && F->Mind == EMind::Stroll && !F->bKeep && !F->bPicked && (!Near || FVector::Dist(F->GetActorLocation(), Cat->Spot()) < FVector::Dist(Near->GetActorLocation(), Cat->Spot()))) { Near = F; } }
		if (!Near || StageTime < 1) { return; }
		if (!PocketTarget()) { Cat->Place(Near->GetActorLocation() - Near->GetActorForwardVector() * 120 + FVector(0, 0, 10), Near->GetActorRotation().Yaw); }
		else if (!bShot) { bShot = true; Mark.Z = StageTime; Shot(TEXT("nr_pocket")); }
		else if (StageTime > Mark.Z + .3f) { Tap(EKeys::E); }
	});
	// Where the neighbours spend the evening, looked at one by one. They only move while nobody is near
	static const TCHAR* const Evening[][2] = { { TEXT("Tofu"), TEXT("DecoTeal") }, { TEXT("Beanie"), TEXT("Arcade") }, { TEXT("Mochi"), TEXT("Arcade") }, { TEXT("Tuna"), TEXT("MilkBar") } };
	auto Out = [this](int32 i) { const AFolk* F = Story->Cast(Evening[i][0]); return F && FVector::Dist2D(F->GetActorLocation(), City->Place(Evening[i][1]).Pos) < 900 && F->GetCharacterMovement()->IsMovingOnGround() && !F->IsHidden(); };
	Add(TEXT("Tofu, Beanie, Mochi and Tuna go out in the evening"), 12, [this] { for (const FQuest& Q : Story->Quests) { Save->Quests.AddUnique(Q.Id); } Press(EKeys::LeftControl, false); EndEvent(); City->SetHour(20); Cat->Place(City->Place("Pier").Pos + FVector(0, 0, 60), 0); }, [Out] { return Out(0) && Out(1) && Out(2) && Out(3); });
	for (int32 i = 0; i < 4; ++i)
	{
		Add(FString::Printf(TEXT("%s talks in the evening"), Evening[i][0]), 12, [this, i] { Story->SkipScene(); Story->GiveTo.Reset(); bShot = false; if (const AFolk* F = Story->Cast(Evening[i][0])) { Cat->Place(F->GetActorLocation() + F->GetActorForwardVector() * 130 + FVector(0, 0, 10), F->GetActorRotation().Yaw + 180); } }, [this, i] { return Story->InScene() && Story->GiveTo == Evening[i][0] && bShot && StageTime > 3; }, [this, i](float)
		{
			if (!Story->InScene()) { if (StageTime > .6f && FMath::Fmod(StageTime, .9f) < .03f) { Tap(EKeys::E); } }
			else if (!bShot && Story->LineTime > .9f) { bShot = true; Shot(FString::Printf(TEXT("nr_evening%d"), i)); }
		});
	}
	Add(TEXT("and home again by morning"), 14, [this] { Story->SkipScene(); City->SetHour(9); Cat->Place(City->Place("Pier").Pos + FVector(0, 0, 60), 0); }, [Out] { return !Out(0) && !Out(1) && !Out(2) && !Out(3); });
	Add(TEXT("P opens the photo camera"), 3, [this] { Open(EScreen::Play); }, OnScreen(EScreen::Photo), [this](float) { if (StageTime > .4f) { Tap(EKeys::P); } });
	Add(TEXT("the photo camera flies"), 3, [this] { Mark = Eye->GetActorLocation(); }, [this] { return FVector::Dist(Mark, Eye->GetActorLocation()) > 100; }, [this](float) { Press(EKeys::E, true); });
	Add(TEXT("Esc puts the camera away"), 3, [this] { Press(EKeys::E, false); Tap(EKeys::Escape); }, OnScreen(EScreen::Play));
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
	Add(TEXT("a taxi shift can be finished"), 320, [this, SpotAt] { Cat->LeaveCar(); BotRoute.Reset(); BotGate = -1; Mark.X = Save->Money; Cat->Place(SpotAt(TEXT("Taxi shift")), 0); }, [this] { return bRan && !InRun() && Save->Money >= Mark.X + 240; }, [this](float Dt)
	{
		if (InRun() && Cat->Car) { bRan = true; Drive(RunGates[RunAt], 200, Dt); }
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
	Add(TEXT("nobody is shut in the vault when the heist is left"), 3, [this] { Press(EKeys::W, false); Cat->Place(City->Place("Vault").Pos + FVector(0, 0, 60), 0); Story->Quit(); }, [this]
	{
		return StageTime > 1 && Cat->Spot().Y > City->Place("Vault").Pos.Y + 700 && !Cat->GetCharacterMovement()->IsFalling();
	});
	WriteFightTest();
	WriteTalkTest();
	WriteSoundTest();
	Add(TEXT("goods: a click finishes a line, Q goes back and L opens the log"), 9, [this]
	{
		Open(EScreen::Play);
		Marks.Empty();
		Peak = 0;
		bRest = false;
		Story->Scene({ { TEXT("You"), TEXT("Listen. The alley has a deed. My grandmother hid it in the one thing no dog would ever look at twice: the Crown Sardine. Solid gold. Terribly ugly.") }, { TEXT("You"), TEXT("Meow.") }, { TEXT("You"), TEXT("Meow.") } });
	}, [this] { return Peak >= 6; }, [this](float)
	{
		// One key every half second, and what it should have led to
		static const FKey Keys[] = { EKeys::E, EKeys::E, EKeys::Q, EKeys::L, EKeys::L, EKeys::E };
		static const int32 Line[] = { 0, 1, 0, 0, 0, 1 };
		const int32 i = int32(Peak);
		if (i > 5) { return; }
		if (!bRest && StageTime > .5f + i * .6f) { Tap(Keys[i]); bRest = true; }
		if (bRest && StageTime > .9f + i * .6f)
		{
			bRest = false;
			if (Story->Line == Line[i] && Story->bLog == (i == 3)) { ++Peak; }
			else { UE_LOG(LogTemp, Display, TEXT("NL3 key %d led to line %d, log %d"), i, Story->Line, Story->bLog); Peak = -100; }
		}
	});
	Add(TEXT("goods: the smith sharpens claws, once"), 4, [this]
	{
		Story->SkipScene();
		Save->Upgrades.Reset();
		Save->Money = 400;
		Open(EScreen::Smith);
	}, [this] { return StageTime > 1.4f && Has(TEXT("Claws")) && Save->Money == 220; }, [this](float) { if (StageTime > .5f && StageTime < 1.2f) { Tap(EKeys::Enter); } });
	Add(TEXT("goods: food goes into the bag, and is eaten out of it"), 5, [this]
	{
		Open(EScreen::Play);
		Save->Items.Reset();
		Give(TEXT("Canned coffee"), 1);
		Cat->Treat = ETreat::None;
		bRest = false;
	}, [this] { return Cat->Treat == ETreat::Coffee && Count(TEXT("Canned coffee")) == 0; }, [this](float)
	{
		if (StageTime > .5f && !bRest) { bRest = true; Tap(EKeys::Tab); }
		if (StageTime > 1.2f && Screen == EScreen::Bag) { Tap(EKeys::Enter); }
	});
	Add(TEXT("goods: the bus goes to another stop"), 5, [this]
	{
		Open(EScreen::Play);
		for (const FStop& B : BusStops) { Save->Stops.AddUnique(B.Name); }
		StopAt = 0;
		if (BusStops.Num() > 1) { Cat->Place(BusStops[0].At + FVector(0, 0, 60), 0); Open(EScreen::Stops); Pick = 1; Tap(EKeys::Enter); }
	}, [this] { return StageTime > 1 && BusStops.Num() > 1 && FVector::Dist2D(Cat->Spot(), BusStops[1].At) < 300; });
	Add(TEXT("goods: three parcels are delivered"), 15, [this]
	{
		Open(EScreen::Play);
		Cat->Place(Story->Inside("OfficeB", -420, -280), 0);
		Save->Deliveries = 0;
		StartParcels();
	}, [this] { return Save->Deliveries == 3; }, [this](float) { if (InRun() && StageTime > 1.5f * (RunAt + 1)) { Cat->Place(RunGates[RunAt] + FVector(0, 0, 40), 0); } });
	// The last step, because it replaces the save
	Add(TEXT("starting a used slot again is a new game"), 4, [this]
	{
		Open(EScreen::Title);
		Open(EScreen::Slots);
		auto Press = [this](const FString& Label)
		{
			const FMenuItem* M = Items.FindByPredicate([&](const FMenuItem& I) { return I.Label == Label; });
			if (M) { const TFunction<void()> Act = M->Act; Act(); }
		};
		Press(FString::Printf(TEXT("Start slot %d again"), PickedSlot + 1));
		Press(TEXT("Start again"));
		if (Screen == EScreen::Cats) { Press(CatKinds[2].Name); }
	}, [this] { return Story->InScene() && Save->Mission == 0 && Save->Money < 1000 && Save->CatIndex == 2 && Screen == EScreen::Play; });
}

void ANLGame::TickPlayTest(float Dt)
{
	if (bStoryBot && Stage == 0 && !bDid)
	{
		// Straight from the opening scene to the credits, or from mission -From=3 for a shorter run
		Play.SetNum(6);
		Play.Add({ TEXT("plays the whole story with real keys"), 2100, [this]
		{
			int32 From = 1;
			if (FParse::Value(FCommandLine::Get(), TEXT("From="), From) && From > 1)
			{
				Story->Quit();
				Save->Mission = From - 1;
				Save->bOwnsCar = From > Tale::Wheels + 1;
				Cat->bHas[0] = From > Tale::Dogs + 1;
				Cat->Ammo[0] = 40;
				SaveGame();
				LoadGame(PickedSlot);
			}
			else { Story->SkipScene(); }
		}, [this] { return Screen == EScreen::Ending; }, [this](float D) { TickStoryBot(D); } });
	}
	// -Only=race keeps the opening, the finished save and the steps whose names contain "race"
	FString Only;
	if (Stage == 0 && !bDid && !FParse::Param(FCommandLine::Get(), TEXT("NLFaces")) && FParse::Value(FCommandLine::Get(), TEXT("Only="), Only))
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
	static const bool bMenus = FParse::Param(FCommandLine::Get(), TEXT("NLMenus"));
	if (!bStoryBot && !bMenus && !bRealFight)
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
