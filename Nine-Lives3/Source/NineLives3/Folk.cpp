// How the residents, gangs, guards and police behave.
#include "Town.h"

#include "Cats.h"
#include "City.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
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
	Health -= Damage;
	FlashTime = .12f;
	LaunchCharacter(Push * (bBoss ? .35f : 1), true, true);
	if (Swing < 0 || !bBoss)
	{
		Swing = -1;
		Stun = bBoss ? .12f : .42f;
		Act("Hurt", 1.3f);
	}
	Cooldown = FMath::Max(Cooldown, bBoss ? .35f : .7f);
	if (!bSilent)
	{
		NLSound::At(this, "Hit#", GetActorLocation(), .9f);
	}
	if (Cat && Side == ESide::Civilian)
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
		Act("Knockout", 1, 60);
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
	NLSound::At(this, Species == "TownCat" ? "Meow#" : "Bark1", GetActorLocation(), .5f, 1.25f);
}

/** Walks towards a point, feeling for obstacles. With bRoute it follows the pavements when it cannot see the goal. */
void AFolk::Go(FVector To, float Speed, bool bRoute)
{
	const FVector P = GetActorLocation();
	if (bRoute)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FolkRoute), false, this);
		if (RouteTime <= 0 || FVector::DistSquared2D(RouteTo, To) > FMath::Square(900))
		{
			RouteTime = FMath::FRandRange(1.2f, 1.8f);
			RouteTo = To;
			Route.Reset();
			const FVector A = P + FVector(0, 0, 10);
			if (FVector::Dist2D(P, To) > 350 && GetWorld()->LineTraceSingleByChannel(Hit, A, FVector(To.X, To.Y, A.Z), ECC_WorldStatic, Q))
			{
				Route = ATown::Get(this)->FindRoute(P, To);
				// The route starts at the nearest corner, which may be behind. Head for the furthest point in plain view
				while (Route.Num() > 1 && !GetWorld()->LineTraceSingleByChannel(Hit, A, FVector(Route[1].X, Route[1].Y, A.Z), ECC_WorldStatic, Q))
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
		Q.AddIgnoredActor(ATown::Get(this)->Cat);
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
	if (!IsDown() && Stun <= 0 && !bHush)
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
					NLSound::At(this, "Bark1", P, 1);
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
		else if (Side == ESide::Friend && FVector::Dist2D(P, Cat->Spot()) < 600)
		{
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, (Cat->Spot() - P).Rotation().Yaw, 0), DeltaSeconds, 4));
		}
		break;

	case EMind::Stroll:
		if (StrollTo.IsZero() || FVector::Dist2D(P, StrollTo) < 110)
		{
			NextCorner();
			BaseMove = "Idle";
		}
		Go(StrollTo, 95 + (GetUniqueID() % 7) * 14);
		if (MindTime > 25 && FMath::FRand() < DeltaSeconds * .05f && FVector::Dist2D(P, Cat->Spot()) < 700)
		{
			static const TCHAR* Chat[] = { TEXT("Nice whiskers."), TEXT("Rent's up again."), TEXT("Barks for mayor? Ha."), TEXT("Smells like tuna."), TEXT("Watch the paint!"),
				TEXT("My nap is in ten minutes."), TEXT("They closed the last fishmonger."), TEXT("I had nine once.") };
			Say(Chat[FMath::RandHelper(UE_ARRAY_COUNT(Chat))], 3);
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
			NLSound::At(this, "Bark2", P, .9f);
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
	if (Swing >= 0)
	{
		// Wind up, then strike. The pause is what makes a dodge possible
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, 5));
		Swing += DeltaSeconds;
		const float Hit = bBoss && Combo % 3 == 2 ? .62f : .40f;
		if (Swing > Hit)
		{
			Swing = -1;
			Cooldown = FMath::FRandRange(.9f, 1.7f) * (bBoss ? .85f : 1);
			++Combo;
			const float Reach = bBoss ? 175 : 125;
			if (FVector::Dist(P, Foe) < Reach && !Cat->Car && (D.GetSafeNormal2D() | GetActorForwardVector()) > .3f)
			{
				Cat->Hurt(Power * (Hit > .5f ? 1.6f : 1), D.GetSafeNormal2D() * (bBoss ? 640 : 330) + FVector(0, 0, 210), this);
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
	const bool bTurn = Town->Attackers() < 2 || bBoss;
	if (Dist < (bBoss ? 140 : 100) && FMath::Abs(D.Z) < 110)
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), Face, DeltaSeconds, 12));
		if (Cooldown <= 0 && bTurn && !Cat->IsVaulting())
		{
			Swing = 0;
			Act(bBoss && Combo % 3 == 2 ? "Slam" : Combo % 2 ? "SwipeL" : "SwipeR", .62f);
		}
	}
	else if (Dist > 240 || bTurn)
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
