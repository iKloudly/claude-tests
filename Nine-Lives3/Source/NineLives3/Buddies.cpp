// Munji and Leo: keeping the player company, talking over the radio, giving tips and being petted.
#include "Story.h"

#include "Cats.h"
#include "City.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NLGame.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Town.h"

namespace
{
	const TCHAR* const Both[] = { TEXT("Munji"), TEXT("Leo") };
	const TCHAR* const Pals[] = { TEXT("Munji"), TEXT("Leo"), TEXT("Matcha"), TEXT("Latte") }; // Anyone who may come along

	void SetAway(AFolk* F, bool bAway)
	{
		F->SetActorHiddenInGame(bAway);
		F->SetActorEnableCollision(!bAway);
		F->GetCharacterMovement()->SetMovementMode(bAway ? MOVE_None : MOVE_Falling);
	}
}

AFolk* ANLStory::Buddy(const FString& Name, FVector Where, float Yaw, bool bFollow, FName Pose)
{
	AFolk* F = Actor(Name, Name, int32(ESide::Friend), Where, Yaw);
	F->bFollow = bFollow;
	F->BaseMove = Pose;
	// Bodies.cpp keeps friends apart from the player, softly, so that nobody gets stuck behind one in a doorway
	F->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	return F;
}

/** Where the two of them spend their time between missions. */
void ANLStory::PlaceBuddies()
{
	const int32 N = Game->Save->Mission;
	const FVector Home = Game->City->Place("Home").Pos;
	if (N == Tale::Landing)
	{
		return; // They have not met the player yet
	}
	const bool bGone = N == Tale::Rescue || N == Tale::Winter;
	if (!bGone)
	{
		const bool bBoss = N == Tale::Agency;
		Buddy("Munji", bBoss ? Inside("Home", 380, -260) : Home + FVector(230, 90, 60), 90, !bBoss);
	}
	if (bGone)
	{
		Buddy("Leo", Inside("Home", 380, -260), 40, false);
		return;
	}
	// Leo has a favourite place for every part of the story, usually near whoever comes next
	const FVector Bar = Game->City->Place("MilkBar").Pos;
	FVector Spot = Home + FVector(-360, 90, 60);
	float Yaw = 90;
	switch (N)
	{
	case Tale::Dogs: Spot = Bar + FVector(-360, -90, 60); Yaw = -90; break;
	case Tale::Wheels: Spot = Game->City->Place("Garage").Pos + FVector(-620, 90, 60); break;
	case Tale::Party: Spot = Game->City->Place("Arcade").Pos + FVector(-360, 90, 60); break;
	case Tale::Casing: Spot = Bar + FVector(-360, -90, 60); Yaw = -90; break;
	default: break;
	}
	Buddy("Leo", Spot, Yaw, false, N == Tale::Agency ? "Idle" : "Sleep");
}

void ANLStory::Welcome()
{
	const float Z = Game->City->Place("Pier").Pos.Z + 60;
	Buddy("Munji", FVector(95, 13960, Z), 118, false, "Sit");
	Buddy("Leo", FVector(205, 13925, Z), 128, false, "Sit");
}

void ANLStory::Lounge(FVector ForMunji, FVector ForLeo, float Yaw)
{
	const int32 N = Game->Save->Mission;
	const bool bGone = N <= Tale::Agency || N == Tale::Rescue || N == Tale::Winter; // Somewhere else, and needed there
	static const TCHAR* const Talk[][2] = {
		{ TEXT("That star is mine. And that one. And the bright one!"), TEXT("That's a plane.") },
		{ TEXT("Who's having the last slice? I'm having the last slice."), TEXT("You had the last three.") },
		{ TEXT("I'm not going to say anything for a whole minute. Starting... now. Did you hear that? Nothing!"), TEXT("Four seconds.") },
		{ TEXT("Let's live up here forever!"), TEXT("We already do.") },
		{ TEXT("Leo. Leo. Leo. Are you asleep?"), TEXT("Yes.") } };
	const int32 i = FMath::RandHelper(UE_ARRAY_COUNT(Talk));
	if (AFolk* F = bGone ? nullptr : Cast("Munji"))
	{
		Show(F);
		F->SetActorLocationAndRotation(ForMunji, FRotator(0, Yaw + 25, 0), false, nullptr, ETeleportType::TeleportPhysics);
		F->Act("Sit", 1, 14);
		F->Say(Talk[i][0], 5);
	}
	if (AFolk* F = bGone ? nullptr : Cast("Leo"))
	{
		Show(F);
		F->Post = ForLeo;
		F->SetActorLocationAndRotation(ForLeo, FRotator(0, Yaw - 25, 0), false, nullptr, ETeleportType::TeleportPhysics);
		F->BaseMove = "Sleep";
		FTimerHandle Later;
		GetWorldTimerManager().SetTimer(Later, FTimerDelegate::CreateWeakLambda(F, [F, Line = Talk[i][1]] { F->Say(Line, 3.5f); }), 4.5f, false);
	}
}

void ANLStory::Show(AFolk* F)
{
	const bool bRiding = F->Ride != nullptr;
	F->LeaveSeat();
	if (F->IsHidden() || bRiding)
	{
		SetAway(F, false);
	}
}

/** In a tight spot, whoever is not talking leaves the picture for one line. */
void ANLStory::StepAside(bool bOut, const AAnimal* A, const AAnimal* B)
{
	for (AFolk* F : Aside)
	{
		if (IsValid(F))
		{
			Show(F);
		}
	}
	Aside.Reset();
	for (const auto& [Name, F] : People)
	{
		if (bOut && IsValid(F) && F != A && F != B && !F->IsHidden() && FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) < 800)
		{
			SetAway(F, true);
			Aside.Add(F);
		}
	}
}

/** Chooses who comes along on a mission. */
void ANLStory::Follow(bool bMunji, bool bLeo)
{
	const bool Wanted[] = { bMunji, bLeo };
	for (int32 i = 0; i < 2; ++i)
	{
		if (AFolk* F = Cast(Both[i]))
		{
			F->bFollow = Wanted[i];
			F->Post = F->GetActorLocation();
			if (Wanted[i])
			{
				F->BaseMove = "Idle";
			}
			else if (F->IsHidden() || F->Ride)
			{
				Show(F);
				StandBy(F, 120);
			}
		}
	}
}

/** Puts a friend on clear ground beside the player. Turn is measured from where the camera looks. */
bool ANLStory::StandBy(AFolk* F, float Turn)
{
	const APlayerCat* Cat = Game->Cat;
	const FVector P = Cat->GetActorLocation();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Buddy), false, F);
	Q.AddIgnoredActor(Cat);
	for (const float Far : { 230.f, 170.f, 320.f, 410.f }) // The wide rings are for a crowd
	{
		for (const float A : { 0.f, 30.f, -30.f, 60.f, -60.f, 100.f, -100.f, 150.f })
		{
			const FVector To = P + FRotator(0, Cat->CameraYaw + Turn + A, 0).Vector() * Far;
			FHitResult Hit, Wall;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, To + FVector(0, 0, 90), To - FVector(0, 0, 190), ECC_WorldStatic, Q) || Hit.bStartPenetrating || Hit.ImpactNormal.Z < .7f)
			{
				continue;
			}
			const FVector Stand = Hit.ImpactPoint + FVector(0, 0, 48);
			if (GetWorld()->LineTraceSingleByChannel(Wall, P, Stand, ECC_WorldStatic, Q) || GetWorld()->OverlapBlockingTestByChannel(Stand + FVector(0, 0, 10), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(32), Q))
			{
				continue;
			}
			bool bCrowded = false;
			for (const auto& [Name, Other] : People)
			{
				bCrowded |= IsValid(Other) && Other != F && !Other->IsHidden() && FVector::Dist(Other->GetActorLocation(), Stand) < 135;
			}
			if (bCrowded)
			{
				continue;
			}
			F->SetActorLocationAndRotation(Stand, FRotator(0, (P - Stand).Rotation().Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
			F->GetCharacterMovement()->StopMovementImmediately();
			return true;
		}
	}
	return false;
}

/** Brings whoever is tagging along into the picture before a scene, clear of the two who are talking. */
void ANLStory::Gather()
{
	const APlayerCat* Cat = Game->Cat;
	const AFolk* Main = Cast(LastOther);
	for (const TCHAR* Name : Pals)
	{
		if (const AFolk* F = Cast(Name); F && F->bFollow)
		{
			Extras.AddUnique(Name);
		}
	}
	// The listeners all stand on one side, which leaves the other side to the camera
	const float Facing = Main ? (Main->GetActorLocation() - Cat->GetActorLocation()).Rotation().Yaw : Cat->GetActorRotation().Yaw;
	float Turn = -55;
	for (const FString& Name : Extras)
	{
		AFolk* F = Cast(Name);
		if (!F)
		{
			continue;
		}
		Show(F);
		F->GetCharacterMovement()->StopMovementImmediately();
		if (F != Main)
		{
			StandBy(F, Facing - Cat->CameraYaw + Turn);
			Turn -= 45;
		}
	}
	Extras.Reset();
}

bool ANLStory::IsHere(const FString& Name) const
{
	const AFolk* F = Cast(Name);
	return F && !F->IsHidden() && FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) < 900;
}

void ANLStory::TickBuddies(float DeltaSeconds)
{
	APlayerCat* Cat = Game->Cat;
	PetTime -= DeltaSeconds;
	SincePet += DeltaSeconds;
	static const float Turns[] = { -140, 140, 170, -110 };
	for (int32 i = 0; i < 4; ++i)
	{
		AFolk* F = Cast(Pals[i]);
		if (!F || InScene() || Cat->IsKnockedOut())
		{
			continue;
		}
		if (F->IsDown()) // Only a long fall can do this
		{
			F->Health = F->MaxHealth;
			F->SetMind(EMind::Stand);
			LostTime[i] = 9;
		}
		if (!F->bFollow || !F->Dash.IsZero())
		{
			continue;
		}
		if (Cat->Car)
		{
			// Along for the ride. The open car has a seat for Munji and a folded roof for Leo, who sleeps through it
			if (Cat->Car->bOpenTop && i < 2)
			{
				if (F->Ride != Cat->Car)
				{
					Show(F);
					F->TakeSeat(Cat->Car, i ? 0 : -1, false, i == 1);
				}
				continue;
			}
			if (!F->IsHidden())
			{
				SetAway(F, true);
			}
			F->SetActorLocation(Cat->Spot() + FVector(0, 0, 40), false, nullptr, ETeleportType::TeleportPhysics);
			continue;
		}
		if (F->Ride)
		{
			F->LeaveSeat();
			SetAway(F, true);
		}
		if (F->IsHidden())
		{
			if (Cat->GetCharacterMovement()->IsMovingOnGround() && StandBy(F, Turns[i]))
			{
				SetAway(F, false);
			}
			continue;
		}
		// Cats turn up where they like, but only behind the camera
		const FVector D = Cat->Spot() - F->GetActorLocation();
		const bool bLost = D.Size2D() > 2400 || FMath::Abs(D.Z) > 240;
		LostTime[i] = bLost && !Cat->IsClimbing() && Cat->GetCharacterMovement()->IsMovingOnGround() ? LostTime[i] + DeltaSeconds : 0;
		if (LostTime[i] > 1.2f && StandBy(F, 180))
		{
			LostTime[i] = 0;
		}
	}
}

// ------------------------------------------------------------- radio

void ANLStory::Radio(const FString& Who, const FString& Text)
{
	Air.Add({ Who, Text });
}

void ANLStory::TickAir(float DeltaSeconds)
{
	if (Air.IsEmpty() || InScene() || Game->Screen != EScreen::Play || Game->Cat->IsKnockedOut())
	{
		return;
	}
	if ((AirGap -= DeltaSeconds) > 0)
	{
		return;
	}
	const FLine& L = Air[0];
	if (AirTime == 0)
	{
		const bool bMunji = L.Who == "Munji";
		NLSound::Play(this, "Blip", .35f, bMunji ? 1.3f : .8f);
		if (const double Now = GetWorld()->GetTimeSeconds(); L.Who != LastOnAir || Now > LastOnAirAt + 12) { NLSound::Say(this, L.Who, NLSound::MoodOf(L.Who, L.Text), bMunji ? .45f : .35f); }
		LastOnAir = L.Who;
		LastOnAirAt = GetWorld()->GetTimeSeconds();
		if (AFolk* F = Cast(L.Who); F && IsHere(L.Who) && F->BaseMove != "Dance")
		{
			F->Act("Talk", 1, FMath::Clamp(L.Text.Len() * .045f, .8f, 3.f));
		}
	}
	AirTime += DeltaSeconds;
	if (AirTime > FMath::Clamp(1.8f + L.Text.Len() * .055f, 2.6f, 8.f))
	{
		Air.RemoveAt(0);
		AirTime = 0;
		AirGap = .5f;
	}
}

/** Says one of these, unless it was said lately or somebody is already talking. */
bool ANLStory::Tip(FName Id, float Every, const TCHAR* Who, const TArray<const TCHAR*>& Texts)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double* Last = Told.Find(Id);
	if (!Air.IsEmpty() || (Last && Now - *Last < Every) || !Cast(Who))
	{
		return false;
	}
	Told.Add(Id, Now);
	Radio(Who, Texts[FMath::RandHelper(Texts.Num())]);
	AirGap = 0;
	TipTime = 9; // Let the player think
	return true;
}

/** Leo notices trouble. Munji notices everything else. */
void ANLStory::TickTips(float DeltaSeconds)
{
	const APlayerCat* Cat = Game->Cat;
	if (InScene() || Game->Screen != EScreen::Play || Cat->IsKnockedOut() || Game->Save->Mission < Tale::Agency)
	{
		return;
	}
	TipTime -= DeltaSeconds;
	SlowTime = Cat->Car && Cat->Car->Health < 35 ? SlowTime + DeltaSeconds : 0;
	FVector Goal;
	const bool bGoal = Target(Goal) || Lead(Goal);
	if (bGoal)
	{
		// Somebody who gets no nearer for a while may be lost
		const float Far = FVector::Dist(Goal, Cat->Spot());
		const bool bNearer = Far < NearestYet - 250;
		NearestYet = bNearer ? Far : FMath::Min(NearestYet, Far + 1500);
		AwayTime = bNearer || Far < 900 ? 0 : AwayTime + DeltaSeconds;
	}
	if (TipTime > 0)
	{
		return;
	}
	const int32 Paws = Game->Town->Paws();
	if (Cat->Health < Cat->MaxHealth * .35f && Tip("Health", 50, TEXT("Leo"), {
		TEXT("You're wobbling. Back off for a bit. It grows back."),
		TEXT("That's most of your health gone. Go and stand somewhere there aren't any dogs."),
		TEXT("I've seen toast in better condition. Rest.") })) { return; }
	if (Cat->IsClimbing() && Cat->Stamina < Cat->MaxStamina * .30f && Tip("Stamina", 45, TEXT("Leo"), {
		TEXT("Your paws are going. Let go of forward and hang on until the yellow bar fills."),
		TEXT("Stop climbing. Just hang there. It's basically a nap.") })) { return; }
	if (Paws > 0 && Game->Town->IsHidden() && Tip("Hidden", 70, TEXT("Leo"), {
		TEXT("They've lost you. Don't move. Don't wave. Munji, stop waving."),
		TEXT("Out of sight. Stay there until the paws stop blinking.") })) { return; }
	if (Paws > 0 && !Game->Town->IsHidden() && Tip("Police", 70, TEXT("Leo"), {
		TEXT("Police. Break their line of sight. Round a corner, or up a wall. Dogs don't do walls."),
		TEXT("You've got paws on you. The yellow ones, top right. Those are bad ones."),
		TEXT("I'd run. I wouldn't, personally. But you should.") })) { return; }
	if (SlowTime > 0 && Tip("Car", 60, TEXT("Leo"), { TEXT("That car's smoking. Cars shouldn't. Find another one."), TEXT("You've dented all of it. That's nearly impressive.") })) { return; }
	if (bGoal && AwayTime > 45 && Tip("Lost", 80, TEXT("Leo"), {
		TEXT("It's the tall yellow light. I can't make it any taller."),
		TEXT("You're going the wrong way. With confidence, though. Press M for the map."),
		TEXT("Are you lost? It's fine. I once got lost in a sleeve.") }))
	{
		AwayTime = 0;
		return;
	}
	if (Paws > 0)
	{
		return; // No small talk during a chase
	}
	if (Game->FishNear() < 1700 && Tip("Fish", 100, TEXT("Munji"), {
		TEXT("Sniff. Sniff sniff. Golden sardine! Very close! Look up! Or down! Look everywhere!"),
		TEXT("I smell gold! And fish! GOLD FISH! It's right near here!") })) { return; }
	if (InMission() && Mission == Tale::Heist)
	{
		return;
	}
	if (Game->City->Raining() > .4f && Tip("Rain", 400, TEXT("Munji"), { TEXT("It's RAINING! My fur's going to be twice the size! I'm going to be a CLOUD!") })) { return; }
	if (Game->City->Night() > .8f && Tip("Night", 500, TEXT("Leo"), { TEXT("It's dark. Good. Everything looks better when you can't see it.") })) { return; }
	if (!Game->Save->bOwnsCar && Game->Save->Mission > Tale::Dogs && Tip("Drive", 600, TEXT("Leo"), { TEXT("It's a long walk. Any parked car will do, if you don't mind who owns it.") })) { return; }
	if (Game->Save->Money > 300 && Game->Save->Mission > Tale::Dogs && Tip("Rich", 600, TEXT("Munji"), { TEXT("You're RICH! Mabel sells things! Buy the hairball! I helped make it!") })) { return; }
	if (!InMission() && Tip("Chat", 75, TEXT("Munji"), {
		TEXT("Do you think fish know they're delicious?"),
		TEXT("I've named every pigeon. They're all called Steve."),
		TEXT("If I sit on it, it's mine. That's how I got the car. And the sofa. And Olive."),
		TEXT("I counted my whiskers. I got bored at whiskers."),
		TEXT("Leo says I talk in my sleep. I say Leo sleeps in my talk."),
		TEXT("My fur's grown again. I found a biscuit in it. And a smaller cat."),
		TEXT("Race you to that lamp post! I win! I've already won!") })) { return; }
	if (!InMission() && Tip("Dry", 110, TEXT("Leo"), {
		TEXT("Quiet day. I approve."),
		TEXT("I've been watching this street for an hour. It's still there."),
		TEXT("You've got something on your face. It's your face. It's fine."),
		TEXT("If you find a cardboard box, let me know the size.") })) { return; }
}

// ------------------------------------------------------------- petting

AFolk* ANLStory::Pettable() const
{
	if (InScene() || Game->Cat->Car || Game->Cat->IsAiming() || Game->Cat->bBoxed || PetTime > 0 || Game->Town->Paws() > 0)
	{
		return nullptr;
	}
	if (const AFolk* Foe = Game->Town->NearestFoe(Game->Cat->Spot(), 900); Foe && Foe->Mind == EMind::Fight)
	{
		return nullptr; // Not now
	}
	AFolk* Best = nullptr;
	float Least = 175;
	for (const TCHAR* Name : Both)
	{
		AFolk* F = Cast(Name);
		const float D = F && !F->IsHidden() ? FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) : 1e9f;
		if (D < Least)
		{
			Least = D;
			Best = F;
		}
	}
	return Best;
}

bool ANLStory::OfferPet(FString& Prompt) const
{
	const AFolk* F = Pettable();
	if (F)
	{
		Prompt = KeyName("Use") + (F->Title == "Munji" ? TEXT("  Pet Munji") : TEXT("  Pet Leo"));
	}
	return F != nullptr;
}

void ANLStory::Pet()
{
	AFolk* F = Pettable();
	if (!F)
	{
		return;
	}
	static const TArray<const TCHAR*> Munji = { TEXT("Yes! There! LEFT A BIT!"), TEXT("Prrrrrrr! PRRRRRRR!"), TEXT("Again! Again! Again!"), TEXT("You've got my fur on you now. We're family."), TEXT("Chin! Chin! CHIN!") };
	static const TArray<const TCHAR*> Leo = { TEXT("Fine. Three seconds."), TEXT("I'm not purring. It's an engine."), TEXT("Not the belly. ...All right, the belly."), TEXT("You may continue."), TEXT("Tell no one.") };
	PetTime = 1.6f;
	const FVector P = F->GetActorLocation();
	F->SetActorRotation(FRotator(0, (Game->Cat->GetActorLocation() - P).Rotation().Yaw, 0));
	F->Act("Sit", 1, 2.6f);
	const TArray<const TCHAR*>& Said = F->Title == "Munji" ? Munji : Leo;
	SincePet = 0;
	F->Say(QuestNear() >= 0 && Quests[QuestNear()].M.Giver == F->Title ? TEXT("Oh! Oh! I need you for something! Talk to me!") : Said[FMath::RandHelper(Said.Num())], 2.6f);
	NLSound::At(this, "Purr", P, 1, F->Title == "Munji" ? 1.15f : .9f);
	NLSound::Voice(this, F->Title, TEXT("Happy"), P, .7f);
	Game->City->Puff(P + FVector(0, 0, 75), FLinearColor(1, .45f, .62f), .35f);
	if (++Game->Save->Pets % 10 == 0)
	{
		Game->Pop(FString::Printf(TEXT("%d head scratches given"), Game->Save->Pets));
	}
}
