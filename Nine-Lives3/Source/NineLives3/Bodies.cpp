#include "Bodies.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PlayerCat.h"
#include "Town.h"

struct UBodies::FBody
{
	AAnimal* A;
	APlayerCat* Cat; // One of these two
	AFolk* Folk;
	FBall Balls[3];
	float Firm; // The lighter one gives way
	bool bTail; // Something is behind
	bool bAir; // On a wall or over a ledge, where the moves look after themselves

	void Move(FVector By)
	{
		const FVector Was = A->GetActorLocation();
		A->SetActorLocation(Was + By, true);
		const FVector Went = A->GetActorLocation() - Was;
		for (FBall& B : Balls) { B.At += Went; }
	}
};

void UBodies::Tick(float Dt)
{
	Super::Tick(Dt);
	const ATown* Town = ATown::Get(this);
	APlayerCat* Cat = Town ? Town->Cat.Get() : nullptr;
	Deepest = 0;
	if (!Cat || Dt <= 0)
	{
		return;
	}
	TArray<FBody, TInlineAllocator<48>> All;
	auto Add = [&All](AAnimal* A, APlayerCat* C, AFolk* F, float Firm, bool bAir)
	{
		FBody& B = All.AddDefaulted_GetRef();
		B.A = A;
		B.Cat = C;
		B.Folk = F;
		B.Firm = Firm;
		B.bTail = false;
		B.bAir = bAir;
		A->Balls(B.Balls);
	};
	if (!Cat->Car && !Cat->IsHidden())
	{
		Add(Cat, Cat, nullptr, 1, Cat->IsClimbing() || Cat->IsVaulting());
	}
	for (AFolk* F : Town->Folk)
	{
		// Nobody can tell from further away
		if (!IsValid(F) || F->IsHidden() || F->Ride || F->HopTime > 0 || !F->GetActorEnableCollision() || !F->GetMesh()->WasRecentlyRendered(.3f)
			|| FVector::DistSquared(F->GetActorLocation(), Cat->Spot()) > FMath::Square(2600))
		{
			continue;
		}
		const float Firm = F->bLounge ? 9 : F->IsDown() ? .1f : F->bBoss ? 5 : F->IsFoe() ? 1.2f : F->bFollow || ((F->Title == "Munji" || F->Title == "Leo") && F->BaseMove != "Sleep") ? .04f : F->bKeep || F->Side == ESide::Friend ? 4 : .12f;
		Add(F, nullptr, F, Firm, false);
	}
	for (int32 i = 0; i < All.Num(); ++i)
	{
		for (int32 j = i + 1; j < All.Num(); ++j)
		{
			if (!All[i].bAir && FVector::DistSquared(All[i].A->GetActorLocation(), All[j].A->GetActorLocation()) < FMath::Square(330))
			{
				Part(All[i], All[j], Dt);
			}
		}
	}
	for (FBody& B : All)
	{
		if (!B.bAir)
		{
			Clear(B, Dt);
		}
	}
}

/** Two animals that overlap slide apart along the ground. */
void UBodies::Part(FBody& A, FBody& B, float Dt)
{
	float Deep = 0;
	FVector Way = FVector::ZeroVector; // From B to A
	for (int32 i = 0; i < 3; ++i)
	{
		for (int32 j = 0; j < 3; ++j)
		{
			const FVector D = A.Balls[i].At - B.Balls[j].At;
			const float Sum = A.Balls[i].R + B.Balls[j].R, High = FMath::Abs(D.Z);
			if (High > Sum * .95f)
			{
				continue;
			}
			const float Gap = FMath::Sqrt(Sum * Sum - High * High) - D.Size2D();
			if (Gap > Deep)
			{
				Deep = Gap;
				Way = D.GetSafeNormal2D();
			}
		}
	}
	// A tail in somebody's face goes up
	auto Behind = [](const FBody& X, const FBody& Y)
	{
		const float S = X.A->GetActorScale3D().Z;
		const FVector Tip = X.Balls[2].At - X.A->GetActorForwardVector() * 42 * S;
		bool bNear = false;
		for (const FBall& Q : Y.Balls) { bNear |= FVector::Dist2D(Q.At, Tip) < Q.R + 16 * S && FMath::Abs(Q.At.Z - Tip.Z) < 70; }
		return bNear;
	};
	A.bTail |= Behind(A, B);
	B.bTail |= Behind(B, A);
	float* Time = nullptr;
	if (A.Cat && B.Folk && B.Folk->bFollow)
	{
		Time = &Squeezed.FindOrAdd(B.Folk);
		*Time = FMath::Max(0.f, *Time - Dt * .5f);
	}
	if (Deep <= .5f)
	{
		return;
	}
	if (Way.IsNearlyZero())
	{
		Way = (A.A->GetActorLocation() - B.A->GetActorLocation()).GetSafeNormal2D();
		Way = Way.IsNearlyZero() ? A.A->GetActorRightVector() : Way;
	}
	UCharacterMovementComponent *MA = A.A->GetCharacterMovement(), *MB = B.A->GetCharacterMovement();
	const float Closing = FMath::Max(0., -((MA->Velocity - MB->Velocity) | Way));
	// Nobody stays inside anybody, but in a fight they slide apart, or every blow would jerk the player about
	const bool bFoe = (A.Folk && A.Folk->IsFoe()) || (B.Folk && B.Folk->IsFoe());
	const float Step = FMath::Min(Deep, Dt * (Closing + (bFoe ? Deep * 12 + 60 : 1000)));
	const float ShareA = B.Firm / (A.Firm + B.Firm);
	const FVector WasA = A.A->GetActorLocation(), WasB = B.A->GetActorLocation();
	A.Move(Way * Step * ShareA);
	B.Move(-Way * Step * (1 - ShareA));
	const float Gone = ((A.A->GetActorLocation() - WasA) | Way) - ((B.A->GetActorLocation() - WasB) | Way);
	if (const float Left = Step - Gone; Left > .1f)
	{
		// One of them has a wall behind, so it is up to the other
		(B.Firm < A.Firm ? A : B).Move(Way * Left * (B.Firm < A.Firm ? 1 : -1));
	}
	// What is left once both have moved, for the self-test
	if (A.Cat) { Deepest = FMath::Max(Deepest, Deep - float(((A.A->GetActorLocation() - WasA) | Way) - ((B.A->GetActorLocation() - WasB) | Way))); }
	// Nobody runs on the spot against somebody who stands firm
	if (ShareA > .3f && (MA->Velocity | Way) < 0) { MA->Velocity -= Way * (MA->Velocity | Way) * ShareA; }
	if (ShareA < .7f && (MB->Velocity | Way) > 0) { MB->Velocity -= Way * (MB->Velocity | Way) * (1 - ShareA); }
	if (!A.Cat || A.Cat->bFrozen || !B.Folk || B.Firm >= 1 || B.Folk->IsDown())
	{
		return;
	}
	const FVector Wish = A.Cat->WishDirection();
	if ((Wish | -Way) > .2f)
	{
		B.Folk->StepAside(A.Cat, Wish.GetSafeNormal());
		if (Time && MA->Velocity.Size2D() < 120 && (*Time += Dt * 1.5f) > .55f)
		{
			// Stuck in a doorway with a friend. The friend jumps over
			*Time = 0;
			B.Folk->HopOver(A.A->GetActorLocation() - Wish.GetSafeNormal() * 130);
		}
	}
}

/** Pushes one animal out of whatever does not move. */
void UBodies::Clear(FBody& B, float Dt)
{
	AAnimal* A = B.A;
	UCharacterMovementComponent* Move = A->GetCharacterMovement();
	const UWorld* World = GetWorld();
	const FVector P = A->GetActorLocation(), Ahead = A->GetActorForwardVector();
	const float S = A->GetActorScale3D().Z, Feet = P.Z - 47 * S;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Bodies), false, A);
	FCollisionResponseParams NoPawns; // Part looks after those
	NoPawns.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
	FHitResult Hit;
	const bool bAir = Move->IsFalling();
	FVector Push[2] = { FVector::ZeroVector, FVector::ZeroVector };
	for (int32 i = 0; i < 2; ++i)
	{
		const FBall& Ball = B.Balls[i * 2]; // Head, then hips. The capsule covers the chest
		const float High = FMath::Clamp(Ball.At.Z, P.Z - 18 * S, P.Z + 34 * S);
		const FVector To(Ball.At.X, Ball.At.Y, High), From(P.X, P.Y, High);
		if (FVector::DistSquared2D(From, To) < 64 || !World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(FMath::Min(Ball.R, 21 * S)), Q, NoPawns)
			|| Hit.bStartPenetrating || FMath::Abs(Hit.ImpactNormal.Z) > .55f)
		{
			continue;
		}
		const FVector N = Hit.Normal.GetSafeNormal2D();
		if (B.Cat && bAir && (B.Cat->WishDirection() | N) < -.3f)
		{
			continue; // About to climb it
		}
		const FVector Out = (To - From).GetSafeNormal2D();
		FHitResult Floor;
		const FVector Mid = P + Out * 42 * S;
		if (World->LineTraceSingleByChannel(Floor, FVector(Mid.X, Mid.Y, P.Z + 20 * S), FVector(Mid.X, Mid.Y, Feet - 8), ECC_WorldStatic, Q) && !Floor.bStartPenetrating
			&& Floor.ImpactPoint.Z - Feet > 7 && Floor.ImpactPoint.Z - Feet < 44 * S)
		{
			continue; // Stairs or a kerb. The way up is not a wall
		}
		Push[i] = N * FMath::Max(0., (Hit.Location - To) | N);
		if (UPrimitiveComponent* C = Hit.GetComponent(); C && C->IsSimulatingPhysics())
		{
			const float Into = FMath::Min(260., -(Move->Velocity | N));
			if (Into > 40) { C->AddImpulse(-N * Into * .5f, NAME_None, true); }
			Push[i] *= .6f;
		}
	}
	const bool bWedged = (Push[0] | Push[1]) < -1;
	const FVector Sum = bWedged ? (Push[0] + Push[1]) * .5f : Push[0] + Push[1];
	if (const float Deep = Sum.Size(); Deep > .4f)
	{
		const FVector N = Sum / Deep;
		const float Into = FMath::Max(0., -(Move->Velocity | N));
		const float Step = FMath::Min(Deep, Dt * (Into + 200 + Deep * 8));
		B.Move(N * Step);
		if (B.Cat) { Deepest = FMath::Max(Deepest, Deep - Step); }
		if (Into > 0) { Move->Velocity += N * Into; }
	}
	if (bWedged && Move->Velocity.Size2D() < 60)
	{
		// Too long for this gap, so turn along it
		const float Side = FVector::CrossProduct(Ahead, Push[0]).Z >= 0 ? 1 : -1;
		A->AddActorWorldRotation(FRotator(0, Side * 150 * Dt, 0));
	}
	// The tail stands up where there is no room for it
	const FVector Root = B.Balls[2].At + FVector(0, 0, 12 * S), Back = (B.Balls[2].At - B.Balls[1].At).GetSafeNormal2D();
	const bool bBehind = B.bTail || World->LineTraceTestByChannel(Root, Root + Back * 62 * S, ECC_Pawn, Q, NoPawns);
	if (UAnimalAnim* Anim = A->Anim())
	{
		Anim->Rig.Tuck = FMath::FInterpTo(Anim->Rig.Tuck, bBehind ? 1.f : 0.f, Dt, bBehind ? 14 : 4);
	}
}
