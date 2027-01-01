// How the residents, gangs, guards and police behave.
#include "Town.h"

#include "Cats.h"
#include "City.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Fx.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Look.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlayerCat.h"
#include "NLSound.h"

AFolk::AFolk()
{
	GetCharacterMovement()->MaxAcceleration = 2200;
	GetCharacterMovement()->RotationRate = FRotator(0, 520, 0);
	GetCharacterMovement()->bUseRVOAvoidance = false;
	GetCharacterMovement()->SetWalkableFloorAngle(50);
	AutoPossessAI = EAutoPossessAI::Disabled;
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore); // They fade out of the way instead
	GetMesh()->bEnableUpdateRateOptimizations = true;
	GetMesh()->SetCullDistance(14000);
	Turn = FMath::RandBool() ? 1 : -1;
}

void AFolk::Setup(const FString& InSpecies, ESide InSide, const FString& InTitle)
{
	SetSpecies(InSpecies);
	Side = InSide;
	Title = InTitle;
	Post = GetActorLocation();
	Skins.Reset();
	for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i)
	{
		Skins.Add(GetMesh()->CreateDynamicMaterialInstance(i));
	}
	switch (Side)
	{
	case ESide::Gang: MaxHealth = 46; Power = 8; Hustle = 520; Bounty = 25; break;
	case ESide::Guard: MaxHealth = 55; Power = 10; Hustle = 540; Bounty = 30; bWary = true; break;
	case ESide::Police: MaxHealth = 60; Power = 9; Hustle = 610; Bounty = 0; break;
	default: MaxHealth = 30; break;
	}
	Health = MaxHealth;
	GetCharacterMovement()->MaxWalkSpeed = 160;
}

void AFolk::SetTint(FLinearColor Tint)
{
	const TArray<FName> Slots = GetMesh()->GetMaterialSlotNames();
	for (int32 i = 0; i < Skins.Num(); ++i)
	{
		if (Skins[i] && (Slots[i] == "Fur" || Slots[i] == "Shell"))
		{
			Skins[i]->SetVectorParameterValue("Tint", Tint);
		}
	}
}

void AFolk::Say(const FString& Line, float Seconds)
{
	Bubble = Line;
	BubbleTime = Seconds;
}

bool AFolk::Sees(const APlayerCat* Cat, float Range) const
{
	if (!Cat || Cat->IsUnseen() || IsDown() || Stun > 0 || CalmTime > 0)
	{
		return false;
	}
	const FVector Eye = GetActorLocation() + FVector(0, 0, 40);
	const FVector Aim = Cat->Spot() + FVector(0, 0, 25);
	const FVector D = Aim - Eye;
	const float Dist = D.Size();
	if (Dist > Range || (Dist > 140 && (D.GetSafeNormal2D() | GetActorForwardVector()) < .28f && Mind != EMind::Fight))
	{
		return false;
	}
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FolkSee), false, this);
	Q.AddIgnoredActor(Cat);
	if (Cat->Car)
	{
		Q.AddIgnoredActor(Cat->Car);
	}
	return !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Aim, ECC_WorldStatic, Q);
}

bool AFolk::Hurt(float Damage, FVector Push, AActor* By, bool bSilent)
{
	if (IsDown() || Side == ESide::Friend)
	{
		return false;
	}
	ATown* Town = ATown::Get(this);
	APlayerCat* Cat = Cast<APlayerCat>(By);
	// A boss is hard to hurt until he loses his balance
	Damage *= bBoss && Stun < .2f && Damage < 900 ? .6f : 1;
	Health -= Damage;
	UFx* Fx = UFx::Get(this);
	FlashTime = Fx && Fx->MayFlash() ? .1f : 0;
	LaunchCharacter(Push * (bBoss ? .35f : 1), true, true);
	Flung = Push.Size2D() > 200 ? .6f : 0;
	// A boss shrugs off small blows, but enough of them in a row, or a heavy claw, and he loses his balance
	Poise = bBoss && Stun < .2f ? Poise + Damage : 0;
	const bool bReel = bBoss && (Poise > 60 || (Cat && Cat->BreaksGuard()));
	Poise = bReel ? 0 : Poise;
	if (Swing < 0 || !bBoss || bReel)
	{
		Swing = -1;
		Stun = bReel ? 1.1f : bBoss ? .12f : Push.Z > 400 ? .95f : .45f;
		if (!Anim() || !Anim()->IsPlaying("Knockout")) { Act("Hurt", bReel ? .45f : Push.Z > 400 ? .7f : 1.2f); }
	}
	Cooldown = FMath::Max(Cooldown, bReel ? 1.3f : bBoss ? 0.f : .8f);
	if (!bSilent)
	{
		NLSound::At(this, "Hit#", GetActorLocation(), .9f);
		if (Health <= 0 || bReel || FMath::FRand() < .4f) { NLSound::Voice(this, Title.IsEmpty() ? Species : Title, TEXT("Hurt"), GetActorLocation(), .7f); }
	}
	if (Cat && Side == ESide::Civilian && !bWanted)
	{
		Town->Crime(GetActorLocation(), .55f);
	}
	if (Cat && Side == ESide::Police)
	{
		Town->AddHeat(.6f);
		Town->SawPlayer(Cat->Spot());
	}
	if (Health <= 0)
	{
		SetMind(EMind::Down);
		BubbleTime = 0;
		if (Anim() && Anim()->IsPlaying("Knockout")) { ActTime = 60; } // Already lying there
		else { Act("Knockout", 1, 60); }
		SetActorEnableCollision(true);
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		if (Cat)
		{
			Cat->Knocked(this);
		}
		return true;
	}
	if (IsFoe())
	{
		if (Mind != EMind::Fight)
		{
			SetMind(EMind::Fight);
		}
		Alert = 1;
	}
	else
	{
		Scare(By ? By->GetActorLocation() : GetActorLocation());
	}
	return false;
}

void AFolk::Scare(FVector From)
{
	if (Side != ESide::Civilian || IsDown() || Mind == EMind::Flee)
	{
		return;
	}
	ScaredOf = From;
	SetMind(EMind::Flee);
	static const TCHAR* Cries[] = { TEXT("Not the face!"), TEXT("My lunch!"), TEXT("I'm calling somebody!"), TEXT("Hisss!"), TEXT("Run!"), TEXT("Not again!") };
	Say(Cries[FMath::RandHelper(UE_ARRAY_COUNT(Cries))]);
	NLSound::Voice(this, Species, TEXT("Scared"), GetActorLocation(), .7f);
}

void AFolk::StepAside(const APlayerCat* Cat, FVector Way)
{
	if (Mind == EMind::Flee || bLounge)
	{
		return;
	}
	const FVector D = GetActorLocation() - Cat->GetActorLocation();
	FVector Off = FVector::VectorPlaneProject(D, Way).GetSafeNormal2D();
	Off = Off.IsNearlyZero() ? FVector(-Way.Y, Way.X, 0) * Turn : Off;
	ShoveTo = GetActorLocation() + Off * 120 + Way * 40;
	ActTime = 0; // Nobody stays sitting down for this
	static double Quiet = 0;
	const double Now = GetWorld()->GetTimeSeconds();
	if (ShoveTime <= 0 && Side == ESide::Civilian && BubbleTime <= 0 && (Now > Quiet || Quiet > Now + 20) && FMath::FRand() < .7f)
	{
		Quiet = Now + 9;
		static const TCHAR* Calm[] = { TEXT("Oh! After you."), TEXT("Whoa. Personal space."), TEXT("Sorry! Why am I sorry?"), TEXT("Mind the fur. I just did it."), TEXT("Coming through, are we?"), TEXT("Excuse YOU.") };
		static const TCHAR* Rushed[] = { TEXT("Where's the fire?"), TEXT("My tail! MY TAIL!"), TEXT("Slow down! This isn't the racetrack!"), TEXT("Somebody's late.") };
		const bool bRun = Cat->GetVelocity().Size2D() > 500;
		Say(bRun ? Rushed[FMath::RandHelper(UE_ARRAY_COUNT(Rushed))] : Calm[FMath::RandHelper(UE_ARRAY_COUNT(Calm))], 2.2f);
		NLSound::Voice(this, Species, bRun ? TEXT("Scared") : TEXT("Annoyed"), GetActorLocation(), .7f);
	}
	ShoveTime = .5f;
}

void AFolk::HopOver(FVector To)
{
	HopTime = .7f;
	ShoveTime = 0;
	const FVector D = To - GetActorLocation();
	LaunchCharacter(FVector(D.X, D.Y, 0) / .6f + FVector(0, 0, 520), true, true);
	Act("Jump");
	NLSound::At(this, "Jump", GetActorLocation(), .5f, 1.2f);
}

/** Walks towards a point, feeling for obstacles. With bRoute it follows the pavements when it cannot see the goal. */
void AFolk::Go(FVector To, float Speed, bool bRoute)
{
	const FVector P = GetActorLocation();
	if (bRoute)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FolkRoute), false, this);
		const FCollisionObjectQueryParams Walls(ECC_WorldStatic); // Not other animals, or whoever is being chased hides behind themselves
		if (RouteTime <= 0 || FVector::DistSquared2D(RouteTo, To) > FMath::Square(900))
		{
			RouteTime = FMath::FRandRange(1.2f, 1.8f);
			RouteTo = To;
			Route.Reset();
			const FVector A = P + FVector(0, 0, 10);
			if (FVector::Dist2D(P, To) > 350 && GetWorld()->LineTraceSingleByObjectType(Hit, A, FVector(To.X, To.Y, A.Z), Walls, Q))
			{
				Route = ATown::Get(this)->FindRoute(P, To);
				// The route starts at the nearest corner, which may be behind. Head for the furthest point in plain view
				while (Route.Num() > 1 && !GetWorld()->LineTraceSingleByObjectType(Hit, A, FVector(Route[1].X, Route[1].Y, A.Z), Walls, Q))
				{
					Route.RemoveAt(0);
				}
			}
		}
		while (Route.Num() && FVector::Dist2D(Route[0], P) < 150)
		{
			Route.RemoveAt(0);
		}
		if (Route.Num())
		{
			To = Route[0];
		}
	}
	FVector Dir = (To - P).GetSafeNormal2D();
	if (Dir.IsNearlyZero())
	{
		return;
	}
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	if (FeelerTime <= 0)
	{
		// Try straight on first, then wider and wider angles on the side already chosen
		FeelerTime = .12f;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FolkFeel), false, this);
		if (IsFoe())
		{
			Q.AddIgnoredActor(ATown::Get(this)->Cat); // Everybody else walks round the player
		}
		const float Reach = FMath::Min(FMath::Max(110.f, Speed * .32f), FVector::Dist2D(P, To));
		StepTime = 0;
		for (const float A : { 0.f, 32.f, 62.f, 95.f, -32.f, -62.f, -95.f, 140.f })
		{
			FHitResult Hit;
			const FVector D = FRotator(0, A * Turn, 0).RotateVector(Dir);
			if (!GetWorld()->SweepSingleByChannel(Hit, P + FVector(0, 0, 4), P + FVector(0, 0, 4) + D * Reach, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(24), Q))
			{
				StepTime = A * Turn;
				if (A < 0)
				{
					Turn = -Turn;
				}
				break;
			}
		}
	}
	AddMovementInput(FRotator(0, StepTime, 0).RotateVector(Dir));
	// A nudge for anyone who is getting nowhere
	if (GetVelocity().Size2D() < Speed * .15f)
	{
		StuckTime += GetWorld()->GetDeltaSeconds();
		if (StuckTime > 1.1f && !GetCharacterMovement()->IsFalling())
		{
			StuckTime = 0;
			Turn = -Turn;
			LaunchCharacter(Dir * 220 + FVector(0, 0, 560), true, true);
		}
	}
	else
	{
		StuckTime = 0;
	}
}

void AFolk::NextCorner()
{
	const ATown* Town = ATown::Get(this);
	if (StrollTo.IsZero())
	{
		// Join the nearest pavement
		float Best = 1e12f;
		for (int32 i = 0; i < 5; ++i)
		{
			for (int32 j = 0; j < 4; ++j)
			{
				for (int32 c = 0; c < 4; ++c)
				{
					const float D = FVector::DistSquared2D(Town->CornerAt(i, j, c), GetActorLocation());
					if (D < Best)
					{
						Best = D;
						BlockI = i;
						BlockJ = j;
						Corner = c;
					}
				}
			}
		}
		Spin = FMath::RandBool() ? 1 : -1;
	}
	else if (FMath::FRand() < .35f)
	{
		// Over the zebra crossing. Corners run (-,-) (+,-) (+,+) (-,+)
		const bool bRight = Corner == 1 || Corner == 2, bFar = Corner >= 2;
		if (FMath::RandBool())
		{
			const int32 I = BlockI + (bRight ? 1 : -1);
			if (I >= 0 && I < 5)
			{
				BlockI = I;
				Corner = bFar ? (bRight ? 3 : 2) : (bRight ? 0 : 1);
			}
		}
		else
		{
			const int32 J = BlockJ + (bFar ? 1 : -1);
			if (J >= 0 && J < 4)
			{
				BlockJ = J;
				Corner = bRight ? (bFar ? 1 : 2) : (bFar ? 0 : 3);
			}
		}
	}
	else
	{
		Corner = (Corner + Spin + 4) % 4;
	}
	StrollTo = Town->CornerAt(BlockI, BlockJ, Corner) + FVector(FMath::FRandRange(-60.f, 60.f), FMath::FRandRange(-60.f, 60.f), 0);
}

void AFolk::Tick(float DeltaSeconds)
{
	MindTime += DeltaSeconds;
	Stun -= DeltaSeconds;
	Cooldown -= DeltaSeconds;
	FeelerTime -= DeltaSeconds;
	RouteTime -= DeltaSeconds;
	LureTime -= DeltaSeconds;
	CalmTime -= DeltaSeconds;
	ShoveTime -= DeltaSeconds;
	SinceSwing = Swing >= 0 ? 0 : SinceSwing + DeltaSeconds;
	Poise = FMath::Max(0.f, Poise - DeltaSeconds * 5);
	if ((Flung -= DeltaSeconds) > 0)
	{
		// Off a wall they come back, a little worse for it
		FHitResult Wall;
		const FVector V = GetVelocity(), P = GetActorLocation();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FolkFlung), false, this);
		if (V.Size2D() > 260 && GetWorld()->SweepSingleByChannel(Wall, P, P + V.GetSafeNormal2D() * (40 + V.Size2D() * .03f), FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(24), Q)
			&& FMath::Abs(Wall.ImpactNormal.Z) < .4f && (Wall.ImpactNormal | V.GetSafeNormal2D()) < -.4f)
		{
			Flung = 0;
			LaunchCharacter(Wall.ImpactNormal.GetSafeNormal2D() * V.Size2D() * .55f + FVector(0, 0, 230), true, true);
			Squash(-.35f);
			Stun = FMath::Max(Stun, .7f);
			if (!IsDown()) { Health = FMath::Max(1.f, Health - 5); }
			NLSound::At(this, "Hit#", P, .8f, .7f);
			if (UFx* Fx = UFx::Get(this); Fx && IsFoe())
			{
				Fx->Star(Wall.ImpactPoint, 70, Hue::Cream);
				Fx->Word(TEXT("THUD!"), Wall.ImpactPoint + FVector(0, 0, 50), 46, Hue::Cream, .55f);
			}
			ACity::Get(this)->Puff(Wall.ImpactPoint, FLinearColor(.8f, .76f, .68f), .7f);
		}
	}
	TalkTime -= DeltaSeconds;
	BubbleTime -= DeltaSeconds;
	if (FlashTime > 0)
	{
		FlashTime -= DeltaSeconds;
		for (UMaterialInstanceDynamic* M : Skins)
		{
			if (M)
			{
				M->SetScalarParameterValue("Flash", FlashTime > 0 ? 2.2f : 0.f);
			}
		}
	}
	// Everyone in the story holds still while a scene plays
	const ATown* Town = ATown::Get(this);
	const bool bHush = bKeep && Town && Town->Cat && Town->Cat->bFrozen;
	if (!IsDown() && Stun <= 0 && !bHush && !Ride && HopTime <= 0)
	{
		Think(DeltaSeconds);
	}
	Super::Tick(DeltaSeconds);
	if (GetActorLocation().Z < -900)
	{
		Health = 0;
		SetMind(EMind::Down);
		MindTime = 99;
	}
}

/** Now and then somebody stops for a chat with a passer-by, or just to look at the day. Returns whether they are standing still. */
bool AFolk::TickPause(float DeltaSeconds)
{
	static const TCHAR* const Talks[][2] = {
		{ TEXT("You look tired."), TEXT("This is my face.") },
		{ TEXT("Did you hear about the bank?"), TEXT("Everybody heard about the bank.") },
		{ TEXT("We should eat together some time."), TEXT("You've said that for three years.") },
		{ TEXT("I started running."), TEXT("From what?") },
		{ TEXT("Is it going to rain?"), TEXT("My knee says yes.") },
		{ TEXT("New haircut?"), TEXT("I fell in a hedge.") },
		{ TEXT("How's the diet?"), TEXT("We're not speaking.") },
		{ TEXT("Did you see that orange cat on the roof?"), TEXT("Which one? There's always one.") } };
	NextPause -= DeltaSeconds;
	if (PauseTime <= 0)
	{
		if (NextPause > 0 || !GetCharacterMovement()->IsMovingOnGround())
		{
			return false;
		}
		NextPause = FMath::FRandRange(14.f, 34.f);
		PauseTime = FMath::FRandRange(3.f, 6.f);
		Pal = nullptr;
		for (AFolk* F : ATown::Get(this)->Folk)
		{
			if (IsValid(F) && F != this && F->Mind == EMind::Stroll && F->Side == ESide::Civilian && F->PauseTime <= 0 && !F->bKeep && FVector::Dist(F->GetActorLocation(), GetActorLocation()) < 420)
			{
				// The two of them share one conversation
				Pal = F;
				F->Pal = this;
				PauseTime = F->PauseTime = 7;
				F->NextPause = FMath::FRandRange(20.f, 40.f);
				Topic = F->Topic = FMath::RandHelper(UE_ARRAY_COUNT(Talks));
				bFirst = true;
				F->bFirst = false;
				break;
			}
		}
		if (!Pal.IsValid() && FMath::RandBool())
		{
			Act("Sit", 1, PauseTime);
		}
	}
	const float Was = PauseTime;
	PauseTime -= DeltaSeconds;
	if (!Pal.IsValid())
	{
		return PauseTime > 0;
	}
	const FVector D = Pal->GetActorLocation() - GetActorLocation();
	if (D.Size2D() > 150 && PauseTime > 4.6f)
	{
		Go(Pal->GetActorLocation(), 110); // A few steps closer first
		return true;
	}
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, D.Rotation().Yaw, 0), DeltaSeconds, 6));
	const float Cue = bFirst ? 5 : 2.6f;
	if (Was > Cue && PauseTime <= Cue)
	{
		Act("Talk", 1, 1.8f);
		if (FVector::Dist(GetActorLocation(), ATown::Get(this)->Cat->Spot()) < 1100) { Say(Talks[Topic][bFirst ? 0 : 1], 2.4f); }
	}
	return PauseTime > 0;
}

void AFolk::Think(float DeltaSeconds)
{
	ATown* Town = ATown::Get(this);
	APlayerCat* Cat = Town ? Town->Cat.Get() : nullptr;
	if (!Cat)
	{
		return;
	}
	const FVector P = GetActorLocation();
	if (LureTime > 0 && Side != ESide::Friend && !bBoss)
	{
		// Nobody can resist the red dot
		if (FVector::Dist2D(P, LureAt) > 70)
		{
			Go(LureAt, 380);
		}
		else if (!IsActing())
		{
			Act("Pounce");
		}
		Swing = -1;
		return;
	}
	if (ShoveTime > 0 && Mind != EMind::Fight)
	{
		if (FVector::Dist2D(P, ShoveTo) > 30)
		{
			Go(ShoveTo, 260);
		}
		return;
	}
	if (TalkTime > 0 && (Mind == EMind::Stand || Mind == EMind::Stroll || Mind == EMind::Patrol))
	{
		if (!bLounge && !(IsActing() && Anim() && Anim()->IsPlaying("Dance")))
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, (Cat->Spot() - P).Rotation().Yaw, 0), DeltaSeconds, 7));
		}
		return;
	}
	SeeTime -= DeltaSeconds;
	LastSeen += DeltaSeconds;
	if (IsFoe() && SeeTime <= 0)
	{
		SeeTime = .18f;
		const float Range = Side == ESide::Police ? 3200 : Mind == EMind::Fight ? 2600 : Cat->IsSneaking() ? 780 : 1500;
		bSees = Sees(Cat, Range);
		if (bSees)
		{
			LastSpot = Cat->Spot();
			LastSeen = 0;
		}
	}
	if (Side == ESide::Police && Mind != EMind::Fight && Mind != EMind::Search && Town->Paws() > 0 && !bKeep)
	{
		SetMind(EMind::Search);
	}

	switch (Mind)
	{
	case EMind::Stand:
	case EMind::Patrol:
		if (bLounge)
		{
			if (MindTime > 30 && FVector::Dist(P, Cat->Spot()) < 420)
			{
				static const TCHAR* Mumbles[] = { TEXT("Five more minutes."), TEXT("This is my spot. I licked it."), TEXT("I'm not asleep. I'm listening with my eyes shut."), TEXT("You're in my sun."), TEXT("Busy day. Very busy."), TEXT("Zzz... no, you pay the bill...") };
				Say(Mumbles[FMath::RandHelper(UE_ARRAY_COUNT(Mumbles))], 3);
				MindTime = 0;
			}
			break;
		}
		if (bFollow && !Dash.IsZero())
		{
			if (FVector::Dist2D(P, Dash) > 300) { Go(Dash, 560, true); }
			return;
		}
		if (bFollow)
		{
			if (const AFolk* Foe = Town->NearestFoe(Cat->Spot(), 700); Foe && Foe->Mind == EMind::Fight && FVector::Dist2D(P, Cat->Spot()) < 420)
			{
				// Out of the way of a fight, and out of the picture: to the side, because the camera is behind the player
				const FVector Off = (P - Cat->Spot()).GetSafeNormal2D(), Right = FRotator(0, Cat->CameraYaw + 90, 0).Vector();
				Go(P + (Off * .4f + Right * ((Off | Right) < 0 ? -1 : 1)) * 220, 560);
				return;
			}
			const float Away = FVector::Dist2D(P, Cat->Spot());
			if (Away > 380 || (Away > 230 && Cat->GetVelocity().Size2D() > 60))
			{
				Go(Cat->Spot(), Away > 900 ? 1050 : Away > 380 ? FMath::Max(420.f, float(Cat->GetVelocity().Size2D()) * 1.05f) : 260, true);
				MindTime = 0;
			}
			else if (MindTime > 9 && !IsActing())
			{
				Act("Sit", 1, 5);
				MindTime = 0;
			}
			return;
		}
		if (bWary || Side == ESide::Gang)
		{
			if (bSees && !Cat->IsKnockedOut())
			{
				const float Dist = FVector::Dist(P, Cat->Spot());
				Alert += DeltaSeconds / CatKinds[Cat->CatIndex].Stealth * (Cat->IsSneaking() ? .55f : 1.3f) * FMath::GetMappedRangeValueClamped(FVector2D(250, 1500), FVector2D(2.6f, .5f), Dist);
				SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, (Cat->Spot() - P).Rotation().Yaw, 0), DeltaSeconds, 5));
				if (Alert > .35f && BubbleTime <= 0)
				{
					Say(TEXT("Huh?"), .9f);
				}
				if (Alert >= 1)
				{
					SetMind(EMind::Fight);
					Say(Side == ESide::Guard ? TEXT("Intruder!") : TEXT("Get that cat!"));
					NLSound::Voice(this, Title.IsEmpty() ? Species : Title, TEXT("Angry"), P, 1);
					NLSound::Play(this, "Alert", .7f);
				}
				return;
			}
			Alert = FMath::Max(0.f, Alert - DeltaSeconds * .22f);
		}
		if (Mind == EMind::Patrol && Beat.Num())
		{
			const FVector To = Beat[BeatAt % Beat.Num()];
			if (FVector::Dist2D(P, To) > 80)
			{
				Go(To, 145);
				MindTime = 0;
			}
			else if (MindTime > 1.8f)
			{
				++BeatAt;
			}
		}
		else if (FVector::Dist2D(P, Post) > 120 && Side != ESide::Civilian)
		{
			Go(Post, 200);
		}
		else if (Side == ESide::Friend && BaseMove != "Sleep" && FVector::Dist2D(P, Cat->Spot()) < 600)
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, (Cat->Spot() - P).Rotation().Yaw, 0), DeltaSeconds, 4));
		}
		break;

	case EMind::Stroll:
		if (TickPause(DeltaSeconds))
		{
			break;
		}
		if (StrollTo.IsZero() || FVector::Dist2D(P, StrollTo) < 110)
		{
			NextCorner();
			BaseMove = "Idle";
		}
		Go(StrollTo, 95 + (GetUniqueID() % 7) * 14);
		if (MindTime > 25 && FMath::FRand() < DeltaSeconds * .05f && FVector::Dist2D(P, Cat->Spot()) < 700)
		{
			static const TCHAR* Day[] = { TEXT("Nice whiskers."), TEXT("Rent's up again."), TEXT("Barks for mayor? Ha."), TEXT("Smells like tuna."), TEXT("Watch the paint!"),
				TEXT("My nap is in ten minutes."), TEXT("They closed the last fishmonger."), TEXT("I had nine once."), TEXT("Did I lock the door? I locked the door. Did I?"), TEXT("One coffee. Then I'm a person."),
				TEXT("I only came out for milk."), TEXT("Ten thousand steps. That was four hundred.") };
			static const TCHAR* Night[] = { TEXT("Just one more lap, then bed."), TEXT("The sea is loud tonight."), TEXT("Who's cooking at this hour? Can I come?"), TEXT("The lamps are on. I love this bit."), TEXT("I said I'd be home at seven. It's a feeling, not a time."), TEXT("Tomorrow I diet.") };
			const bool bLate = ACity::Get(this)->Night() > .5f;
			const TCHAR* const* Chat = bLate ? Night : Day;
			const int32 Lines = bLate ? UE_ARRAY_COUNT(Night) : UE_ARRAY_COUNT(Day);
			Say(Chat[FMath::RandHelper(Lines)], 3);
			NLSound::Voice(this, Species, bLate ? TEXT("Sleepy") : TEXT("Greet"), P, .45f);
			MindTime = 0;
		}
		break;

	case EMind::Flee:
		Go(P + (P - ScaredOf).GetSafeNormal2D() * 700, 640);
		if (MindTime > 5)
		{
			StrollTo = FVector::ZeroVector;
			SetMind(EMind::Stroll);
		}
		break;

	case EMind::Report:
		// On the phone. Knock them over or scare them off before they finish
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, (Cat->Spot() - P).Rotation().Yaw, 0), DeltaSeconds, 6));
		if (!IsActing())
		{
			Act("Talk", 1.3f, 1.2f);
		}
		if (MindTime > 3)
		{
			Town->AddHeat(FMath::Max(Alert, .4f));
			Town->SawPlayer(Cat->Spot());
			Alert = 0;
			ScaredOf = Cat->Spot();
			SetMind(EMind::Flee);
		}
		break;

	case EMind::Search:
		if (Town->Paws() == 0 && !bKeep)
		{
			SetMind(EMind::Stroll);
			break;
		}
		if (bSees && !Cat->IsKnockedOut())
		{
			SetMind(EMind::Fight);
			static const TCHAR* Orders[] = { TEXT("Drop the fish!"), TEXT("Paws in the air!"), TEXT("Bad kitty!"), TEXT("Stop, or I'll fetch!") };
			Say(Orders[FMath::RandHelper(UE_ARRAY_COUNT(Orders))]);
			NLSound::Voice(this, Species, TEXT("Angry"), P, .9f);
			break;
		}
		{
			const FVector Around = Town->SeenAt + FRotator(0, float(GetUniqueID() % 360) + MindTime * 14, 0).Vector() * FMath::Min(1400.f, Town->Unseen * 110);
			if (FVector::Dist2D(P, Around) > 180)
			{
				Go(Around, Hustle * .8f, true);
			}
		}
		break;

	case EMind::Fight:
		TickFight(Cat, DeltaSeconds);
		break;

	default:
		break;
	}
}

void AFolk::TickFight(APlayerCat* Cat, float DeltaSeconds)
{
	ATown* Town = ATown::Get(this);
	const FVector P = GetActorLocation(), Foe = Cat->Spot();
	const FVector D = Foe - P;
	const float Dist = D.Size2D();
	if (bSees)
	{
		if (Side == ESide::Police)
		{
			Town->SawPlayer(Foe);
		}
	}
	if (Cat->IsKnockedOut() || (Side == ESide::Police && Town->Paws() == 0 && !bKeep))
	{
		SetMind(Beat.Num() ? EMind::Patrol : EMind::Stand);
		Alert = 0;
		return;
	}
	if (LastSeen > (Side == ESide::Police ? 1.2f : 7.f))
	{
		SetMind(Side == ESide::Police ? EMind::Search : Beat.Num() ? EMind::Patrol : EMind::Stand);
		Alert = .4f;
		return;
	}
	const FRotator Face(0, D.Rotation().Yaw, 0);
	const bool bBig = bBoss && Combo % 3 == 2;
	if (Swing >= 0)
	{
		// Wind up, hold it, then strike. The paw stays in the air long enough to be seen, and glints
		const float Hit = bBig ? .95f : bBoss ? .60f : .55f, Peak = bBig ? .21f : .075f;
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, Swing < Hit - .15f ? 5 : 1.5f));
		const float Was = Swing;
		Swing += DeltaSeconds;
		if (UAnimalAnim* A = Anim(); A && A->Tracks.Num())
		{
			FAnimalTrack& T = A->Tracks.Last();
			T.Rate = Swing > Hit - .07f ? 1.35f : T.Time < Peak ? (bBig ? .7f : .45f) : .03f;
		}
		if (Was < Hit - .07f && Swing >= Hit - .07f)
		{
			// A step into the blow
			LaunchCharacter(GetActorForwardVector() * FMath::Clamp((Dist - 130) * 6, 80.f, bBig ? 620.f : 380.f), true, false);
			Squash(.2f);
			SmearPaw(Combo % 2 ? -1 : 1);
			if (UFx* Fx = UFx::Get(this); Fx && !bBig) { Fx->Slash(this, Combo % 2 ? "fpaw_l" : "fpaw_r", .16f, Hue::Coral, bBoss ? 1.3f : .9f); }
		}
		if (Swing > Hit)
		{
			Swing = -1;
			Cooldown = FMath::FRandRange(1.2f, 2.1f) * (bBoss ? (bBig ? 1.25f : .8f) : 1);
			++Combo;
			// Somebody who is only just dodging out of reach was still in time, so that counts as well
			const float Reach = (bBig ? 265 : bBoss ? 230 : 185) + (Cat->IsDodging() ? 330 : 0);
			if (bBig)
			{
				NLSound::At(this, "Boom", P, .5f, 1.4f);
				for (int32 i = 0; i < 9; ++i) { ACity::Get(this)->Puff(P - FVector(0, 0, 40), FLinearColor(.8f, .74f, .62f), .8f, FRotator(0, i * 40, 0).Vector() * 420); }
				Cat->Shake(FMath::GetMappedRangeValueClamped(FVector2D(200, 700), FVector2D(.3f, 0), Dist));
			}
			if (FVector::Dist(P, Foe) < Reach && !Cat->Car && (Cat->IsDodging() || (D.GetSafeNormal2D() | GetActorForwardVector()) > .3f))
			{
				Cat->Hurt(Power * (bBig ? 1.5f : 1), D.GetSafeNormal2D() * (bBoss ? 560 : 330) + FVector(0, 0, 210), this);
			}
			else
			{
				NLSound::At(this, "Swipe#", P, .6f, .85f);
			}
		}
		return;
	}
	const bool bHigh = Foe.Z - P.Z > 170 || Cat->Car;
	if (bHigh || (Side == ESide::Police && Town->Paws() >= 3 && Dist > 500))
	{
		// Out of reach: spray from a distance
		if (bSees && Dist < 1900 && Cooldown <= 0 && (Side != ESide::Police || Town->Paws() >= 2))
		{
			SetActorRotation(Face);
			Act("SwipeR", 1);
			const float Time = FMath::Clamp(FVector::Dist(P, Foe) / 1500, .12f, 1.2f);
			const FVector From = P + GetActorForwardVector() * 50 + FVector(0, 0, 40);
			const FVector Lead = Foe + Cat->GetVelocity() * Time * .55f + FMath::VRand() * 55;
			AShot::Fire(this, "Ball", From, (Lead - From) / Time + FVector(0, 0, 490 * Time));
			Cooldown = FMath::FRandRange(1.6f, 2.8f);
		}
		if (Dist > (bHigh ? 420 : 320))
		{
			Go(Foe, Hustle, true);
		}
		return;
	}
	// One at a time, with a breath in between, and the boss goes first
	bool bTurn = Cat->HurtTime > .5f && !Cat->IsFinishing();
	for (const AFolk* F : Town->Folk)
	{
		if (IsValid(F) && F != this && F->Mind == EMind::Fight && FVector::DistSquared(F->GetActorLocation(), P) < FMath::Square(1500))
		{
			bTurn &= F->SinceSwing > .65f && (bBoss || !F->bBoss || F->Cooldown > .7f);
		}
	}
	if (Dist < (bBoss ? 205 : 165) && FMath::Abs(D.Z) < 110)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, 12));
		if (Cooldown <= 0 && bTurn && !Cat->IsVaulting())
		{
			const FName Paw = Combo % 2 ? "fpaw_l" : "fpaw_r";
			Swing = 0;
			Act(bBig ? FName("Slam") : Combo % 2 ? FName("SwipeL") : FName("SwipeR"), .5f, bBig ? 1.3f : .85f);
			Squash(-.12f);
			if (UFx* Fx = UFx::Get(this)) { Fx->Glint(this, Paw, bBig ? .95f : .55f, bBig); }
			NLSound::At(this, "Blip", P, bBig ? .7f : .35f, bBig ? .6f : 1.5f);
			if (bBig || FMath::FRand() < .3f) { NLSound::Voice(this, Title.IsEmpty() ? Species : Title, TEXT("Angry"), P, bBig ? .9f : .6f); }
		}
	}
	else if (Dist > 330 || bTurn)
	{
		Go(Foe, Dist > 420 ? Hustle : 330, true);
	}
	else
	{
		// Circle while somebody else has a go
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, 8));
		Go(P + FRotator(0, 90 * Turn, 0).RotateVector(D.GetSafeNormal2D()) * 200, 130);
	}
}
