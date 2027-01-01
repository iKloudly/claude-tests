// The steps of the -NLPlay self-test about bodies, the car seat and fights. Most of them are there for the pictures they take.
#include "Bodies.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cats.h"
#include "City.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

void ANLGame::WriteFightTest()
{
	auto Add = [this](const FString& What, float Limit, TFunction<void()> First, TFunction<bool()> Done, TFunction<void(float)> Each = nullptr) { Play.Add({ What, Limit, First, Done, Each }); };
	auto Outside = [this](const TCHAR* Name, float Out, float Along)
	{
		const FPlace P = City->Place(Name);
		return P.Pos + FRotator(0, P.Yaw, 0).RotateVector(FVector(Out, Along, 60));
	};
	// Looks at the player from a given side, so many centimetres away
	auto Watch = [this](float Turn, float Far, float High, FVector At)
	{
		Eye->GetCameraComponent()->SetFieldOfView(50);
		const FVector From = At + FRotator(0, Turn, 0).Vector() * Far + FVector(0, 0, High);
		Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
		GetWorld()->GetFirstPlayerController()->SetViewTarget(Eye);
	};
	auto HeadIn = [this] // Whether the middle of the head is inside something
	{
		FBall Balls[3];
		Cat->Balls(Balls);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(HeadIn), false, Cat);
		return GetWorld()->OverlapAnyTestByChannel(Balls[0].At, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(8), Q);
	};
	auto Bump = [this, Add, Watch, HeadIn](const TCHAR* Name, TFunction<FVector(FVector&)> To)
	{
		Add(FString::Printf(TEXT("bodies: the head stops at %s"), Name), 6, [this, To]
		{
			Open(EScreen::Play);
			City->SetHour(11);
			bShot = false;
			Peak = 0;
			FVector Way = FVector::ForwardVector;
			Mark = To(Way);
			Cat->Place(Mark - Way * 260 + FVector(0, 0, 60), Way.Rotation().Yaw);
			GetWorld()->GetFirstPlayerController()->GetHUD()->bShowHUD = false;
		}, [this]
		{
			if (StageTime < 2.6f) { return false; }
			GetWorld()->GetFirstPlayerController()->GetHUD()->bShowHUD = true;
			return Peak < .1f;
		}, [this, Name = FString(Name), Watch, HeadIn](float Dt)
		{
			Press(EKeys::W, StageTime > .4f && StageTime < 2);
			Peak += HeadIn() ? Dt : 0;
			if (StageTime > 1.5f) { Watch(Cat->GetActorRotation().Yaw + (Name == "wall" || Name == "vending" ? -70 : 70), 330, 60, Cat->GetActorLocation() + Cat->GetActorForwardVector() * 40); }
			if (!bShot && StageTime > 1.9f) { bShot = true; Shot(TEXT("f_body_") + Name, false); }
		});
	};
	auto Facing = [this](const TCHAR* Place) { return -FRotator(0, City->Place(Place).Yaw, 0).Vector(); };
	Bump(TEXT("wall"), [Outside, Facing](FVector& Way) { Way = Facing(TEXT("Home")); return Outside(TEXT("Home"), 10, 260); });
	Bump(TEXT("corner"), [Outside, Facing](FVector& Way) { Way = Facing(TEXT("Home")).RotateAngleAxis(35, FVector::UpVector); return Outside(TEXT("Home"), 10, 430); });
	Bump(TEXT("door"), [Outside, Facing](FVector& Way) { Way = Facing(TEXT("HouseMint")); return Outside(TEXT("HouseMint"), 10, 0); });
	Bump(TEXT("vending"), [this](FVector& Way)
	{
		const FThing* T = Things.FindByPredicate([](const FThing& X) { return X.Kind == "Vending"; });
		Way = T ? -T->Front : Way;
		return T ? T->At : Cat->Spot();
	});
	Add(TEXT("bodies: Munji is solid and gives way"), 9, [this, Outside]
	{
		bShot = false;
		Peak = 0;
		Mark = FVector::ZeroVector;
		Cat->Place(Outside(TEXT("Home"), 520, 0), City->Place("Home").Yaw + 90);
		if (AFolk* M = Story->Cast("Munji")) { M->SetActorLocation(Cat->GetActorLocation() + Cat->GetActorForwardVector() * 330, false, nullptr, ETeleportType::TeleportPhysics); }
	}, [this] { const bool bDone = StageTime > 5 && Mark.Y >= 5; if (bDone && LogTime != 77) { LogTime = 77; UE_LOG(LogTemp, Display, TEXT("NL3 overlap with Munji: %.1f cm at worst, following %d"), Peak, int32(Story->Cast("Munji")->bFollow)); } return bDone && Peak < 5; }, [this, Watch](float)
	{
		const AFolk* M = Story->Cast("Munji");
		if (!M) { return; }
		if (StageTime > .5f) { Watch(City->Place("Home").Yaw, 420, 110, (Cat->GetActorLocation() + M->GetActorLocation()) / 2); }
		Cat->CameraYaw = (M->GetActorLocation() - Cat->GetActorLocation()).Rotation().Yaw;
		Press(EKeys::W, StageTime > .8f);
		// The overlap they were left with in the last picture. Measured here it would count this frame's steps, which nobody gets to see
		Peak = M->HopTime > 0 ? Peak : FMath::Max(Peak, GetWorld()->GetSubsystem<UBodies>()->Deepest);
		if (FVector::Dist2D(M->GetActorLocation(), Cat->GetActorLocation()) < 190 && Mark.Y < 5 && StageTime - Mark.X > .35f) { Mark.X = StageTime; Shot(FString::Printf(TEXT("f_munji%d"), int32(Mark.Y)), false); Mark.Y += 1; }
	});
	for (int32 i = 0; i < 6; ++i)
	{
		Add(FString::Printf(TEXT("seat: %s sits at the wheel"), CatKinds[i].Name), 8, [this, i, Outside]
		{
			Open(EScreen::Play);
			City->SetHour(11);
			GetWorld()->GetFirstPlayerController()->GetHUD()->bShowHUD = false;
			bShot = bRam = false;
			Cat->LeaveCar();
			Cat->SetCat(i);
			const FVector At = Outside(TEXT("Home"), 700, 0);
			ACar* C = Sitting.Get();
			if (!C) { Sitting = C = Town->AddCar("Muscle", At, City->Place("Home").Yaw + 90, FLinearColor(1, .16f, .10f)); C->bKeep = true; }
			Cat->Place(At + FVector(0, 0, 60), 0);
			Cat->EnterCar(C, false);
		}, [this] { return StageTime > 3.4f && bRam; }, [this, i, Watch](float)
		{
			if (!Cat->Car) { return; }
			const FVector At = Cat->GetMesh()->GetSocketLocation("chest") + Cat->Car->GetActorForwardVector() * 20;
			const float Yaw0 = Cat->Car->GetActorRotation().Yaw;
			Press(EKeys::D, StageTime > 1.8f);
			const bool bSide = StageTime < 1.8f;
			Watch(Yaw0 + (bSide ? -82 : 24), 260, bSide ? 60 : 95, At);
			if (!bShot && StageTime > 1.4f) { bShot = true; Shot(FString::Printf(TEXT("f_seat%d_side"), i), false); }
			if (!bRam && StageTime > 3) { bRam = true; Shot(FString::Printf(TEXT("f_seat%d_front"), i), false); }
		});
	}
	Add(TEXT("seat: Munji and Leo come along for the ride"), 9, [this]
	{
		Open(EScreen::Play);
		bShot = bRam = false;
		Cat->SetCat(0);
		if (!Cat->Car && Sitting.IsValid()) { Cat->EnterCar(Sitting.Get(), false); }
		for (const TCHAR* Name : { TEXT("Munji"), TEXT("Leo") })
		{
			if (AFolk* F = Story->Cast(Name)) { F->bFollow = true; if (!F->Ride) { F->SetActorLocation(Cat->Spot() + FVector(0, 0, 200), false, nullptr, ETeleportType::TeleportPhysics); } }
		}
	}, [this] { return StageTime > 5 && bRam && Story->Cast("Munji")->Ride && Story->Cast("Leo")->Ride; }, [this, Watch](float)
	{
		if (!Cat->Car) { return; }
		Press(EKeys::W, StageTime > 2);
		Press(EKeys::D, StageTime > 3.4f);
		const float Yaw0 = Cat->Car->GetActorRotation().Yaw;
		Watch(Yaw0 + (StageTime < 4 ? -60 : 158), 450, 190, Cat->Spot() + FVector(0, 0, 45));
		if (!bShot && StageTime > 3.2f) { bShot = true; Shot(TEXT("f_seat_ride"), false); }
		if (!bRam && StageTime > 4.6f) { bRam = true; Shot(TEXT("f_seat_ride2"), false); }
	});
	Add(TEXT("seat: everybody gets out again"), 4, [this] { Cat->LeaveCar(); GetWorld()->GetFirstPlayerController()->GetHUD()->bShowHUD = true; GetWorld()->GetFirstPlayerController()->SetViewTarget(Cat); }, [this] { return StageTime > 1.5f && !Cat->Ride && !Story->Cast("Munji")->Ride; });
	// An empty bit of street, and somebody to hit
	auto Ring = [this, Outside](const TCHAR* Species, int32 Count, float Life, float Along = 0)
	{
		Open(EScreen::Play);
		City->SetHour(15);
		Town->ClearHeat();
		Town->bQuiet = true;
		GetWorld()->GetFirstPlayerController()->SetViewTarget(Cat);
		for (AFolk* F : Town->Folk) { if (IsValid(F) && (F->IsFoe() || F->Side == ESide::Civilian)) { F->Destroy(); } }
		Cat->Revive();
		const FVector At = Outside(TEXT("Home"), 520, Along);
		Cat->Place(At, City->Place("Home").Yaw + 90);
		Rival = nullptr;
		for (int32 i = 0; i < Count; ++i)
		{
			AFolk* F = Town->AddFolk(Species, ESide::Gang, At + Cat->GetActorForwardVector() * (230 + 120 * i) + FVector(0, i * 90, 0), City->Place("Home").Yaw - 90);
			F->MaxHealth = F->Health = Life;
			F->bKeep = true;
			if (!Rival.IsValid()) { Rival = F; }
		}
		BannerTime = 0;
		bShot = false;
		Mark = FVector::ZeroVector;
		LogTime = 0;
		bRealFight = false;
	};
	// A picture every so often, numbered, for a strip
	auto Strip = [this](const TCHAR* Name, float From, float Every, int32 Count)
	{
		if (FApp::GetCurrentTime() - StripTime >= Every && StageTime > From && Mark.Y < Count) { StripTime = FApp::GetCurrentTime(); Shot(FString::Printf(TEXT("%s%02d"), Name, int32(Mark.Y))); Mark.Y += 1; }
	};
	Add(TEXT("fight: a combo ends in a launch"), 6, [Ring] { Ring(TEXT("Dog"), 1, 400); }, [this] { return StageTime > 3.4f && Mark.Z > 90; }, [this, Strip](float Dt)
	{
		const AFolk* F = Rival.Get();
		if (!F) { return; }
		Cat->CameraYaw = (F->GetActorLocation() - Cat->GetActorLocation()).Rotation().Yaw - 35;
		if (StageTime > .8f && (ClickTime -= Dt) < 0) { ClickTime = .14f; Tap(EKeys::LeftMouseButton); }
		Mark.Z = FMath::Max(Mark.Z, F->GetActorLocation().Z - Cat->GetActorLocation().Z);
		Strip(TEXT("f_combo"), .85f, .09f, 16);
	});
	Add(TEXT("fight: a dodge in time slows the enemy and sets up a counter"), 12, [this, Ring] { Ring(TEXT("Dog"), 1, 400); bRam = false; }, [this] { return bShot && Mark.Y >= 14 && bRam; }, [this, Strip](float)
	{
		bRam |= Cat->HasCounter();
		const AFolk* F = Rival.Get();
		if (!F) { return; }
		if (!bShot)
		{
			Cat->CameraYaw = (F->GetActorLocation() - Cat->GetActorLocation()).Rotation().Yaw - 25;
			Mark.X = F->IsSwinging() ? Mark.X + FApp::GetDeltaTime() : 0;
			if (Mark.X > .34f) { bShot = true; Mark.X = StageTime; Press(EKeys::D, true); Tap(EKeys::C); }
			return;
		}
		if (StageTime > Mark.X + .3f) { Press(EKeys::D, false); }
		if (StageTime > Mark.X + .75f && (ClickTime -= FApp::GetDeltaTime()) < 0) { ClickTime = .3f; Tap(EKeys::LeftMouseButton); }
		Strip(TEXT("f_dodge"), Mark.X, .11f, 14);
	});
	for (int32 i = 1; i <= 3; ++i)
	{
		static const TCHAR* Names[] = { TEXT(""), TEXT("against a wall"), TEXT("in the air"), TEXT("on the ground") };
		Add(FString::Printf(TEXT("fight: the last blow %s"), Names[i]), 8, [this, Ring, Outside, i]
		{
			Ring(i == 1 ? TEXT("Raccoon") : TEXT("Bulldog"), 1, 8);
			AFolk* F = Rival.Get();
			F->Daze(9);
			if (i == 1)
			{
				// Between the player and the front of the house
				F->SetActorLocation(Outside(TEXT("Home"), 330, 260));
				Cat->Place(Outside(TEXT("Home"), 480, 260), City->Place("Home").Yaw + 180);
			}
			Cat->TryFinish(i);
		}, [this] { return StageTime > 3 && Mark.Y >= 16 && (!Rival.IsValid() || Rival->IsDown()) && !Cat->IsFinishing(); }, [this, i, Strip](float Dt)
		{
			if (Rival.IsValid() && !Rival->IsDown() && !Cat->IsFinishing() && StageTime > .7f)
			{
				Press(EKeys::W, FVector::Dist2D(Rival->GetActorLocation(), Cat->GetActorLocation()) > 165);
				if ((ClickTime -= Dt) < 0) { ClickTime = .3f; Tap(EKeys::LeftMouseButton); }
			}
			if (Cat->IsFinishing() || Mark.Y > 0) { Press(EKeys::W, false); Strip(*FString::Printf(TEXT("f_fin%d_"), i), 0, .14f, 16); }
		});
	}
	// The final fight, played like a careful newcomer: walks up, clicks, and gets out of the way of about half the blows
	for (int32 i = 1; i <= 3; ++i)
	{
		Add(FString::Printf(TEXT("fight: Barks and two dogs, round %d"), i), 150, [this, Ring]
		{
			Ring(TEXT("Bulldog"), 1, 300);
			AFolk* B = Rival.Get();
			B->SetActorScale3D(FVector(1.3f));
			B->bBoss = true;
			B->Power = 11;
			for (int32 k = 0; k < 2; ++k)
			{
				AFolk* D = Town->AddFolk("Dog", ESide::Gang, B->GetActorLocation() + FVector(280, k ? 300 : -300, 0), 180);
				D->bKeep = true;
			}
			for (AFolk* F : Town->Folk) { if (IsValid(F) && F->IsFoe()) { F->SetMind(EMind::Fight); } }
			bRest = false;
			bRealFight = true;
			Hurts = 0;
			WasHealth = Cat->MaxHealth;
			bSawClimb = false;
		}, [this, i]
		{
			bool bOver = true;
			for (const AFolk* F : Town->Folk) { bOver &= !IsValid(F) || !F->IsFoe() || F->IsDown(); }
			const bool bDone = StageTime > 1 && (bOver || Cat->IsKnockedOut());
			if (bDone) { UE_LOG(LogTemp, Display, TEXT("NL3 final fight %d: %.0f of %.0f health left after %.0f s, %d blows taken"), i, Cat->Health, Cat->MaxHealth, StageTime, Hurts); bRealFight = false; }
			return bDone;
		}, [this, i](float Dt)
		{
			if (Cat->Health < WasHealth - 1) { ++Hurts; }
			WasHealth = Cat->Health;
			// Sees every wind-up, but only reacts well to every other one
			bool bSwing = false;
			for (const AFolk* F : Town->Folk) { bSwing |= IsValid(F) && F->IsSwinging() && FVector::Dist(F->GetActorLocation(), Cat->GetActorLocation()) < 280; }
			if (bSwing && !bSawClimb) { Mark.X = StageTime; bRest = !bRest; }
			bSawClimb = bSwing;
			if (bSwing && bRest && StageTime > Mark.X + .30f) { Tap(EKeys::C); }
			if (!Cat->IsFinishing()) { FightNear(3000, Dt, true); }
			if (i == 1 && StageTime > 4 && Mark.Y < 6 && StageTime > 4 + Mark.Y * 5) { Shot(FString::Printf(TEXT("f_boss%d"), int32(Mark.Y))); Mark.Y += 1; }
		});
	}
}
