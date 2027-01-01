// Things to do with a quiet evening: the roof at Olive's, fishing off the pier and the cabinet at the arcade.
#include "NLGame.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"

#include "Cats.h"
#include "City.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

namespace
{
	bool AnyHit(const APlayerController* PC, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys) { if (PC->WasInputKeyJustPressed(K)) { return true; } }
		return false;
	}
	bool AnyDown(const APlayerController* PC, std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys) { if (PC->IsInputKeyDown(K)) { return true; } }
		return false;
	}
}

// The roof

FVector ANLGame::OnRoof(float In, float Side) const
{
	FVector P = Story->Inside("Home", In, Side);
	P.Z = RoofZ;
	return P;
}

/** Puts what the player owns on the roof. */
void ANLGame::Furnish()
{
	for (AActor* A : RoofThings)
	{
		if (A) { A->Destroy(); }
	}
	RoofThings.Reset();
	RoofLight = nullptr;
	const float Facing = City->Place("Home").Yaw;
	for (const FPiece& P : Pieces)
	{
		if (!Save->Roof.Contains(P.Mesh))
		{
			continue;
		}
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(OnRoof(P.In, P.Side), FRotator(0, Facing + P.Yaw, 0));
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(ACity::Kit(P.Mesh));
		RoofThings.Add(A);
		if (FString(P.Mesh) == "RoofLights")
		{
			RoofLight = NewObject<UPointLightComponent>(A);
			RoofLight->SetupAttachment(A->GetRootComponent());
			RoofLight->SetRelativeLocation(FVector(0, 0, 200));
			RoofLight->SetLightColor(FLinearColor(1, .62f, .30f));
			RoofLight->SetAttenuationRadius(700);
			RoofLight->SetCastShadows(false);
			RoofLight->SetIntensity(0);
			RoofLight->RegisterComponent();
		}
	}
}

void ANLGame::AddRoofSpots()
{
	const FLinearColor Pink(1, .45f, .62f);
	RoofZ = Story->RoofOf("Home", 560, -20).Z - 50; // Nothing ever stands there
	Furnish();
	auto Free = [this] { return !Story->InMission() && !InRun() && Save->Mission > 0; };
	auto Has = [this, Free](const TCHAR* Mesh) { return [this, Free, Mesh] { return Free() && Save->Roof.Contains(Mesh); }; };
	auto To = [this](FVector P, float Facing) { FadeIn(.7f); Cat->Place(P, Facing); };
	const float Facing = City->Place("Home").Yaw;
	const FVector Up(0, 0, 55);
	Spots.Add({ Story->Inside("Home", 560, 430), 150, TEXT("Go up to the roof"), FString(), Pink, [this, To, Up, Facing] { To(OnRoof(590, 60) + Up, Facing + 180); }, Free });
	Spots.Add({ OnRoof(610, 264) + Up, 110, TEXT("Go back down"), FString(), Pink, [this, To, Facing] { To(Story->Inside("Home", 400, 330), Facing); }, Free });
	Spots.Add({ OnRoof(520, 20) + Up, 130, TEXT("Furnish the roof"), FString(), Pink, [this] { Open(EScreen::Roof); }, Free });
	for (const FPiece& P : Pieces)
	{
		if (!P.Prompt[0])
		{
			continue;
		}
		const FString Mesh = P.Mesh;
		Spots.Add({ OnRoof(P.In, P.Side) + Up, P.Reach, P.Prompt, FString(), Pink, [this, Mesh] { UseRoof(Mesh); }, Has(P.Mesh) });
	}
}

void ANLGame::UseRoof(const FString& Mesh)
{
	auto Any = [](std::initializer_list<const TCHAR*> L) { return FString(L.begin()[FMath::RandHelper(L.size())]); };
	if (Mesh == "RoofDeck")
	{
		// An hour goes by. The other two were always going to turn up
		const FPiece* Deck = Pieces.FindByPredicate([](const FPiece& P) { return FString(P.Mesh) == "RoofDeck"; });
		const float Top = 39 + 50;
		FadeIn(1.8f);
		City->SetHour(FMath::Fmod(City->Hour + 1, 24.f));
		Cat->Health = Cat->MaxHealth;
		Cat->Place(OnRoof(Deck->In - 10, Deck->Side + 10) + FVector(0, 0, Top), City->Place("Home").Yaw);
		Cat->Act("Sit", 1, 8);
		Story->Lounge(OnRoof(Deck->In + 70, Deck->Side - 65) + FVector(0, 0, Top), OnRoof(Deck->In + 70, Deck->Side + 65) + FVector(0, 0, Top), City->Place("Home").Yaw);
		SaveGame();
	}
	else if (Mesh == "RoofGrill")
	{
		Cat->Health = Cat->MaxHealth;
		Cat->Treat = ETreat::Tteokbokki;
		Cat->TreatTime = 180;
		NLSound::Play(this, "Fish", .8f, .8f);
		City->Puff(OnRoof(640, -150) + FVector(0, 0, 110), FLinearColor(.7f, .7f, .7f), .5f);
		Pop(Any({ TEXT("Crispy outside, soft inside. Perfect."), TEXT("You turned it once. Only once. A professional."), TEXT("The whole street is suddenly your friend."), TEXT("The first bite burned your tongue. Worth it.") }));
	}
	else if (Mesh == "RoofRecord")
	{
		bRecord = !bRecord;
		Pop(bRecord ? TEXT("Side A. The good side.") : TEXT("You put the record back in its sleeve"));
	}
	else if (Mesh == "RoofTank")
	{
		NLSound::Play(this, "Purr", .6f);
		Pop(Any({ TEXT("One fish looked back. It knows."), TEXT("They are friends, not food. They are friends, not food."), TEXT("Ten minutes went by. Nothing happened. It was great."), TEXT("The orange one is winning. At what, nobody knows.") }));
	}
	else if (Mesh == "RoofScope")
	{
		// It finds the nearest golden sardine that is still out there
		float Best = 1e9f;
		FVector D = FVector::ZeroVector;
		for (const AActor* A : Fishes)
		{
			const FVector V = A ? A->GetActorLocation() - Cat->Spot() : FVector::ZeroVector;
			if (A && V.Size() < Best) { Best = V.Size(); D = V; }
		}
		const int32 M = FMath::RoundToInt(Best / 100);
		if (Best > 1e8f) { Pop(TEXT("Not a glint of gold anywhere. You found them all")); }
		else if (FMath::Abs(D.X) > FMath::Abs(D.Y)) { Pop(D.X > 0 ? FString::Printf(TEXT("Something golden to the east, %d m away"), M) : FString::Printf(TEXT("Something golden to the west, %d m away"), M)); }
		else { Pop(D.Y > 0 ? FString::Printf(TEXT("Something golden towards the sea, %d m away"), M) : FString::Printf(TEXT("Something golden away from the sea, %d m away"), M)); }
	}
	else if (Mesh == "CardBox")
	{
		Cat->Place(OnRoof(975, 30) + FVector(0, 0, 60), City->Place("Home").Yaw);
		Cat->Act("Sit", 1, 5);
		NLSound::Play(this, "Purr", .8f);
		Pop(Any({ TEXT("If I fits, I sits"), TEXT("The sofa cost ninety. The box cost five. The box wins."), TEXT("Nobody can see you. You are a box now.") }));
	}
}

void ANLGame::TickRoof()
{
	if (RoofLight)
	{
		RoofLight->SetIntensity(5200 * City->Night());
	}
	if (!bRecord) { RecordAt = FVector::ZeroVector; }
	bRecord = bRecord && (RecordAt.IsZero() ? FVector::Dist(Cat->Spot(), OnRoof(560, 0)) < 2200 : FVector::Dist(Cat->Spot(), RecordAt) < 1500);
}

// Fishing

void ANLGame::StartFishing()
{
	const FVector P = City->Place("Pier").Pos;
	Cat->Place(P + FVector(250, 330, 60), 90);
	Cat->CameraYaw = 78;
	FishState = 1;
	FishAge = 0;
	FishWait = FMath::FRandRange(2.2f, 6.f);
	if (!Float)
	{
		Float = GetWorld()->SpawnActor<AStaticMeshActor>();
		Float->SetMobility(EComponentMobility::Movable);
		Float->GetStaticMeshComponent()->SetStaticMesh(ACity::Kit("Bobber"));
		Float->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Float->SetActorScale3D(FVector(2.2f));
	}
	Float->SetActorHiddenInGame(false);
	NLSound::Play(this, "Swipe1", .7f, .7f);
}

void ANLGame::StopFishing()
{
	FishState = 0;
	Cat->bFrozen = Screen != EScreen::Play || Story->InScene();
	if (Float) { Float->SetActorHiddenInGame(true); }
}

void ANLGame::TickFishing(float Dt)
{
	if (!FishState)
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	FishAge += Dt;
	const bool bTap = FishAge > .25f && AnyHit(PC, { KeyFor("Use"), EKeys::Gamepad_FaceButton_Top });
	const bool bLeave = FishAge > .25f && (AnyHit(PC, { KeyFor("Forward"), KeyFor("Back"), KeyFor("Left"), KeyFor("Right"), KeyFor("Jump"), EKeys::Gamepad_FaceButton_Right })
		|| FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) + FMath::Abs(PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)) > .6f);
	if (bLeave || FVector::Dist2D(Cat->Spot(), City->Place("Pier").Pos + FVector(250, 330, 0)) > 300 || Story->InScene() || Cat->IsKnockedOut() || Town->Paws() > 0 || Cat->HurtTime < .1f)
	{
		StopFishing();
		return;
	}
	Cat->bFrozen = true;
	const float T = GetWorld()->GetTimeSeconds();
	const float Bob = FishState == 1 ? 4 * FMath::Sin(T * 2.1f) : -16 + 9 * FMath::Sin(T * 23);
	Float->SetActorLocation(City->Place("Pier").Pos * FVector(1, 1, 0) + FVector(330 + (FishState == 3 ? 40 * FMath::Sin(T * 3) : 0), 1150, -118 + Bob));
	Float->SetActorRotation(FRotator(7 * FMath::Sin(T * 1.7f), 0, 7 * FMath::Cos(T * 1.3f)));
	if (FishState == 1)
	{
		FishWait -= Dt;
		if (bTap)
		{
			Pop(TEXT("Too soon. It was only a wave"));
			FishWait = FMath::FRandRange(2.f, 4.5f);
			NLSound::Play(this, "Bad", .4f);
		}
		else if (FishWait <= 0)
		{
			FishState = 2;
			FishWait = Prefs->bGentle ? 1.8f : 1.1f;
			NLSound::Play(this, "Alert", .7f);
			City->Puff(Float->GetActorLocation(), FLinearColor(.75f, .9f, 1), .4f);
		}
	}
	else if (FishState == 2)
	{
		FishWait -= Dt;
		if (bTap)
		{
			float Sum = 0;
			for (const FCatch& C : Catches) { Sum += C.bNight && City->Night() < .5f ? 0 : C.Odds; }
			float Roll = FMath::FRand() * Sum;
			Hooked = 0;
			for (int32 i = 0; i < Catches.Num(); ++i)
			{
				Roll -= Catches[i].bNight && City->Night() < .5f ? 0 : Catches[i].Odds;
				if (Roll <= 0) { Hooked = i; break; }
			}
			FishState = 3;
			Pull = Swim = SwimTo = .5f;
			PullSpeed = 0;
			Reeled = .35f;
		}
		else if (FishWait <= 0)
		{
			Pop(TEXT("It ate the bait and left. Rude"));
			FishState = 1;
			FishWait = FMath::FRandRange(2.f, 5.f);
		}
	}
	else
	{
		const FCatch& C = Catches[Hooked];
		// Hold to pull up, let go to sink, and stay level with the fish
		PullSpeed += (AnyDown(PC, { KeyFor("Use"), EKeys::Gamepad_FaceButton_Top }) ? 2.6f : -2.6f) * Dt;
		PullSpeed *= FMath::Exp(-1.6f * Dt);
		Pull += PullSpeed * Dt;
		if (Pull < 0 || Pull > 1)
		{
			Pull = FMath::Clamp(Pull, 0.f, 1.f);
			PullSpeed *= -.25f;
		}
		if (FMath::Abs(Swim - SwimTo) < .02f) { SwimTo = FMath::FRandRange(.08f, .92f); }
		Swim = FMath::FInterpConstantTo(Swim, SwimTo, Dt, C.Speed);
		const bool bOn = FMath::Abs(Pull - Swim) < PullReach();
		Reeled += (bOn ? .30f : Prefs->bGentle ? -.09f : -.17f) * Dt;
		if (Reeled >= 1)
		{
			int32& N = Save->Caught.FindOrAdd(C.Name);
			const bool bFirst = ++N == 1;
			++Save->Bag.FindOrAdd(C.Name);
			NLSound::Play(this, bFirst ? "Win" : "Fish", .8f);
			StopFishing();
			if (bFirst)
			{
				Banner(C.Name, C.Help);
				Pop(FString::Printf(TEXT("New catch, %d of %d. Worth $%d at the market"), Save->Caught.Num(), Catches.Num(), C.Price));
			}
			else
			{
				Pop(FString::Printf(TEXT("%s, caught %d times. Worth $%d at the market"), C.Name, N, C.Price));
			}
			PopTime = 3;
			SaveGame();
		}
		else if (Reeled <= 0)
		{
			Pop(TEXT("It got away. It was enormous, obviously"));
			NLSound::Play(this, "Lose", .4f);
			FishState = 1;
			FishWait = FMath::FRandRange(2.f, 5.f);
		}
	}
}

// The cabinet: catch the sardines, mind the cucumbers

void ANLGame::StartArcade()
{
	Drops.Reset();
	ArcadeX = .5f;
	ArcadeScore = ArcadeTime = DropWait = ArcadeHurt = 0;
	ArcadeLives = Prefs->bGentle ? 5 : 3;
	bArcadeOver = false;
	Open(EScreen::Arcade);
}

void ANLGame::TickArcade(float Dt)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (AnyHit(PC, { EKeys::Escape, EKeys::Gamepad_FaceButton_Right }))
	{
		Open(EScreen::Play);
		return;
	}
	if (bArcadeOver)
	{
		if ((ArcadeTime += Dt) > .6f && AnyHit(PC, { KeyFor("Use"), EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Top }))
		{
			if (Save->Money >= 2)
			{
				Save->Money -= 2;
				NLSound::Play(this, "Coin", .6f);
				StartArcade();
			}
			else
			{
				NLSound::Play(this, "Bad", .5f);
			}
		}
		return;
	}
	ArcadeTime += Dt;
	ArcadeHurt -= Dt;
	const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
	const float Go = float(AnyDown(PC, { KeyFor("Right"), EKeys::Right, EKeys::Gamepad_DPad_Right })) - float(AnyDown(PC, { KeyFor("Left"), EKeys::Left, EKeys::Gamepad_DPad_Left })) + (FMath::Abs(Stick) > .2f ? Stick : 0);
	ArcadeX = FMath::Clamp(ArcadeX + FMath::Clamp(Go, -1.f, 1.f) * .95f * Dt, .06f, .94f);
	// It starts gently and never stops getting faster
	const float Rush = 1 + ArcadeTime / 45;
	if ((DropWait -= Dt) <= 0)
	{
		const float R = FMath::FRand();
		Drops.Add({ FMath::FRandRange(.07f, .93f), -.05f, FMath::FRandRange(.30f, .42f) * Rush, R < .07f ? 1 : R < .30f + FMath::Min(.15f, ArcadeTime / 400) ? 2 : 0 });
		DropWait = FMath::FRandRange(.45f, .85f) / Rush;
	}
	for (int32 i = Drops.Num() - 1; i >= 0; --i)
	{
		FDrop& D = Drops[i];
		D.Y += D.Speed * Dt;
		const bool bCaught = D.Y > .84f && D.Y < .95f && FMath::Abs(D.X - ArcadeX) < .085f;
		if (bCaught && D.Kind < 2)
		{
			ArcadeScore += D.Kind ? 50 : 10;
			NLSound::Play(this, D.Kind ? "Coin" : "Blip", .6f, D.Kind ? 1.3f : 1.6f);
		}
		else if ((bCaught && D.Kind == 2) || (!bCaught && D.Kind == 0 && D.Y > 1.02f))
		{
			--ArcadeLives; // A cucumber, or a sardine on the floor
			ArcadeHurt = .35f;
			NLSound::Play(this, "Bad", .5f);
			if (D.Kind) { NLSound::Say(this, TEXT("You"), TEXT("Scared"), .6f); }
		}
		if (bCaught || D.Y > 1.02f)
		{
			Drops.RemoveAt(i);
		}
	}
	if (ArcadeLives <= 0)
	{
		bArcadeOver = true;
		ArcadeTime = 0;
		bArcadeBest = ArcadeScore > Save->ArcadeBest;
		Save->ArcadeBest = FMath::Max(Save->ArcadeBest, ArcadeScore);
		Save->Money += ArcadeScore / 20; // Tickets
		NLSound::Play(this, bArcadeBest ? "Win" : "Lose", .6f);
		SaveGame();
	}
}

// Things that happen in the street while nothing else does

void ANLGame::TickEvents(float Dt)
{
	const bool bFree = !Story->InMission() && !Story->InScene() && !InRun() && Save->Mission > 0 && !Cat->Car && !FishState && Town->Paws() == 0 && Cat->Spot().Z < 400;
	if (!EventKind)
	{
		if (bFree && (EventWait -= Dt) < 0)
		{
			StartEvent((LastEvent + FMath::RandRange(0, 1)) % 3 + 1);
		}
		return;
	}
	EventTime += Dt;
	if (Story->InMission() || Story->InScene() || InRun())
	{
		EndEvent();
		return;
	}
	if (EventKind == 1)
	{
		if (!Thief.IsValid())
		{
			EndEvent();
			return;
		}
		const float Away = FVector::Dist(Thief->GetActorLocation(), Cat->Spot());
		if (Thief->IsDown() || Away < 105)
		{
			const FVector At = Thief->GetActorLocation();
			if (!Thief->IsDown())
			{
				Thief->Say(TEXT("Fine! Fine. It didn't even match my shoes."), 4);
			}
			Earn(45);
			Banner(TEXT("Purse returned"), TEXT("Thief caught   +$45"));
			NLSound::Play(this, "Win", .7f);
			if (Victim.IsValid() && FVector::Dist(Victim->GetActorLocation(), At) < 3000)
			{
				Victim->Say(TEXT("My purse! My coupons are all still in here!"), 5);
			}
			EndEvent();
		}
		else if (EventTime > 70 || Away > 6500)
		{
			Pop(TEXT("The thief got away. There goes the purse"));
			EndEvent();
		}
		else if (Thief->Mind != EMind::Flee || FMath::Fmod(EventTime, .5f) < Dt)
		{
			Thief->RunFrom(Away < 1800 || !Victim.IsValid() ? Cat->Spot() : Victim->GetActorLocation());
		}
	}
	else if (EventTime > (EventKind == 2 ? 40 : 14))
	{
		EndEvent();
	}
}

void ANLGame::StartEvent(int32 Kind)
{
	AFolk* Near = nullptr; // The closest passer-by
	float Best = Kind == 1 ? 2200 : 1000;
	for (AFolk* F : Town->Folk)
	{
		const float D = IsValid(F) ? FVector::Dist(F->GetActorLocation(), Cat->Spot()) : 1e9f;
		if (D < Best && D > 250 && F->Side == ESide::Civilian && F->Mind == EMind::Stroll && !F->bKeep)
		{
			Best = D;
			Near = F;
		}
	}
	const AFolk* Friend = nullptr;
	for (const AFolk* F : Town->Folk)
	{
		Friend = IsValid(F) && F->Title == "Munji" && F->bFollow && !F->IsHidden() && FVector::Dist(F->GetActorLocation(), Cat->Spot()) < 700 ? F : Friend;
	}
	EventWait = 6; // Look again soon if nobody suitable is about
	if (Kind == 3 ? !Friend : !Near)
	{
		LastEvent = Kind % 3;
		return;
	}
	EventKind = LastEvent = Kind;
	EventTime = 0;
	Victim = Near;
	if (Kind == 1)
	{
		const FVector Away = (Near->GetActorLocation() - Cat->Spot()).GetSafeNormal2D();
		AFolk* T = Town->AddFolk(TEXT("Raccoon"), ESide::Civilian, Near->GetActorLocation() + Away * 160, Away.Rotation().Yaw);
		T->bKeep = T->bWanted = true;
		T->Health = T->MaxHealth = 20;
		T->RunFrom(Cat->Spot());
		T->Say(TEXT("Finders keepers!"), 3);
		Thief = T;
		Near->SetMind(EMind::Stand);
		Near->bKeep = true;
		Near->Say(TEXT("Thief! My purse! Somebody stop that raccoon!"), 6);
		Pop(TEXT("Purse thief! Catch the raccoon"));
		NLSound::Play(this, "Alert", .5f);
	}
	else if (Kind == 2)
	{
		Near->SetMind(EMind::Stand);
		Near->bKeep = true;
		Near->SetActorRotation(FRotator(0, (Cat->Spot() - Near->GetActorLocation()).Rotation().Yaw, 0));
		if (Save->bLent)
		{
			// The money comes back tenfold
			Save->bLent = false;
			Earn(50);
			Near->Say(TEXT("It's you! From the other day! Here, that's fifty. I got the job."), 7);
			Banner(TEXT("Paid back"), TEXT("Kindness, with interest   +$50"));
			NLSound::Play(this, "Win", .6f);
			EndEvent();
		}
		else
		{
			Near->Say(TEXT("Excuse me... I have an interview and no bus fare. Could you lend me five dollars?"), 12);
		}
	}
	else
	{
		const_cast<AFolk*>(Friend)->Say(TEXT("Race you to the fountain! Loser buys milk!"), 6);
	}
}

void ANLGame::AnswerEvent()
{
	const int32 Kind = EventKind;
	AFolk* F = Victim.Get();
	if (Kind == 2 && Save->Money < 5)
	{
		F->Say(TEXT("Oh. You're broke too? Good luck to both of us."), 5);
		EndEvent();
	}
	else if (Kind == 2)
	{
		Save->Money -= 5;
		Save->bLent = true;
		NLSound::Play(this, "Coin", .6f);
		F->Say(TEXT("Thank you! I'll pay you back. I mean it, I really will!"), 5);
		EndEvent();
	}
	else if (Kind == 3)
	{
		EndEvent();
		const FVector Goal = City->Place("Park").Pos;
		Racer = Story->Cast("Munji");
		if (Racer.IsValid()) { Racer->Dash = Goal; }
		StartRun(TEXT("Race to the fountain"), { Goal + FVector(0, 0, 60) }, 8 + FVector::Dist2D(Goal, Cat->Spot()) / 520, false, 700, [this](bool bWon, float Time)
		{
			if (bWon)
			{
				Earn(20);
				Banner(TEXT("You win"), TEXT("Munji says she let you   +$20"));
			}
			else
			{
				Pop(TEXT("Munji won. She will bring this up for years"));
			}
		});
	}
}

void ANLGame::EndEvent()
{
	if (Thief.IsValid()) { Thief->bKeep = false; }
	if (Victim.IsValid())
	{
		Victim->bKeep = false;
		if (Victim->Mind == EMind::Stand) { Victim->SetMind(EMind::Stroll); }
	}
	Thief = nullptr;
	Victim = nullptr;
	EventKind = 0;
	EventWait = FMath::FRandRange(110.f, 200.f);
}

/** A passer-by who has not noticed the cat behind them. */
AFolk* ANLGame::PocketTarget() const
{
	if (Cat->Car || !Cat->IsSneaking() || Story->InMission() || Save->Mission == 0)
	{
		return nullptr;
	}
	for (AFolk* F : Town->Folk)
	{
		if (IsValid(F) && F->Side == ESide::Civilian && F->Mind == EMind::Stroll && !F->bKeep && !F->bPicked && !F->IsHidden())
		{
			const FVector D = Cat->Spot() - F->GetActorLocation();
			if (D.Size() < 170 && (D.GetSafeNormal2D() | F->GetActorForwardVector()) < -.1f)
			{
				return F;
			}
		}
	}
	return nullptr;
}

void ANLGame::PickPocket(AFolk* F)
{
	F->bPicked = true;
	const int32 Got = FMath::RandRange(3, 16) + Save->Mission * 2;
	Earn(Got);
	NLSound::Play(this, "Coin", .5f);
	static const TCHAR* const Finds[] = { TEXT("a half-eaten biscuit"), TEXT("eleven receipts"), TEXT("a photo of somebody's grandson"), TEXT("one mitten"), TEXT("a loyalty card, one stamp short") };
	Pop(FString::Printf(TEXT("+$%d and %s"), Got, Finds[FMath::RandHelper(UE_ARRAY_COUNT(Finds))]));
	Town->Crime(F->GetActorLocation(), .5f); // Only counts if somebody saw it
}

void ANLGame::SellCatch()
{
	int32 Sum = 0, N = 0;
	for (const FCatch& C : Catches)
	{
		const int32 Has = Save->Bag.FindRef(C.Name);
		Sum += Has * C.Price;
		N += Has;
	}
	Save->Bag.Reset();
	Earn(Sum);
	NLSound::Play(this, "Coin", .8f);
	Banner(TEXT("Sold"), FString::Printf(TEXT("%d from the sea   +$%d"), N, Sum));
	SaveGame();
}

// The travel album

/** Puts a photo that was just taken on the first empty page it suits. */
bool ANLGame::FillAlbum(const FString& File)
{
	const FVector Me = Cat->Spot(), From = Eye->GetActorLocation();
	const float Half = FMath::DegreesToRadians(Eye->GetCameraComponent()->FieldOfView / 2);
	if (Cat->Car || ((Me - From).GetSafeNormal() | PhotoLook.Vector()) < FMath::Cos(Half))
	{
		return false; // Nobody can tell who went
	}
	for (const FPage& P : Pages)
	{
		if (Save->Album.Contains(P.Name))
		{
			continue;
		}
		const float H = City->Hour;
		const bool bTime = (H >= P.From && H <= P.To) || H + 24 <= P.To;
		const bool bPlace = P.Place[0] ? FVector::Dist2D(City->Place(P.Place).Pos, Me) < P.Reach : Me.Z > 700;
		const bool bWear = !P.Wear[0] || Cat->Worn.Contains(P.Wear);
		bool bWith = !P.With[0];
		for (const AFolk* F : Town->Folk)
		{
			bWith |= IsValid(F) && F->Title == P.With && !F->IsHidden() && FVector::Dist(F->GetActorLocation(), Me) < 800;
		}
		if (!bTime || !bPlace || !bWear || !bWith)
		{
			continue;
		}
		Save->Album.Add(P.Name, File);
		Eye->GetCameraComponent()->SetFieldOfView(62);
		City->SetStyle(PhotoStyle = 0);
		Open(EScreen::Play);
		const bool bAll = Save->Album.Num() == Pages.Num();
		Earn(bAll ? 340 : 40);
		Banner(P.Name, P.Caption);
		Pop(bAll ? FString(TEXT("The album is full. Next time, for real   +$340")) : FString::Printf(TEXT("In the travel album, %d of %d   +$40"), Save->Album.Num(), Pages.Num()));
		NLSound::Play(this, "Win", .7f);
		SaveGame();
		return true;
	}
	return false;
}

UTexture2D* ANLGame::AlbumPhoto(const FString& Page)
{
	const FString* File = Save->Album.Find(Page);
	if (!File)
	{
		return nullptr;
	}
	if (const TObjectPtr<UTexture2D>* Print = Prints.Find(*File))
	{
		return *Print;
	}
	// It may still be on its way to the disk, or the player may have moved it since
	UTexture2D* New = FPaths::FileExists(*File) ? FImageUtils::ImportFileAsTexture2D(*File) : nullptr;
	if (New)
	{
		Prints.Add(*File, New);
	}
	return New;
}
