// The small things that make the town look lived in: gulls that fly up when you run at them, chimney smoke, shopping, and cats asleep wherever a cat can sleep.
#include "City.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Town.h"

namespace
{
	constexpr int32 PerFlock = 7, Gliders = 5, Plumes = 4, PerPlume = 7;
	const FTransform Nowhere(FQuat::Identity, FVector(0, 0, -5000), FVector(.01f));

	/** Everything in town made of one of the plain models, such as every bench. */
	TArray<FTransform> AllOf(const AActor* City, const TCHAR* Model)
	{
		TArray<FTransform> Out;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Sets(City);
		for (const UInstancedStaticMeshComponent* S : Sets)
		{
			if (S->GetStaticMesh() && S->GetStaticMesh()->GetName() == Model)
			{
				for (int32 i = 0; i < S->GetInstanceCount(); ++i) { S->GetInstanceTransform(i, Out.AddDefaulted_GetRef(), true); }
			}
		}
		return Out;
	}
}

UInstancedStaticMeshComponent* ATown::Swarm(const TCHAR* Model, int32 Count)
{
	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(ACity::Kit(Model));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCullDistances(9000, 11000);
	C->RegisterComponent();
	for (int32 i = 0; i < Count; ++i) { C->AddInstance(Nowhere, true); }
	return C;
}

void ATown::SetWings(int32 Bird, const FTransform& Body, float Flap)
{
	Flying->UpdateInstanceTransform(Bird, Body, true);
	for (int32 Side = 0; Side < 2; ++Side) // The other wing is the same one turned over
	{
		Wings->UpdateInstanceTransform(Bird * 2 + Side, FTransform(FRotator(0, 0, (Side ? 180 : 0) + (Side ? -Flap : Flap)), FVector(2, Side ? 5 : -5, 4)) * Body, true);
	}
}

void ATown::TickLife(float DeltaSeconds)
{
	ACity* City = ACity::Get(this);
	if (!City || Clock < 2) // Nothing can be found under the birds before that
	{
		return;
	}
	const FVector Me = Cat->Spot();
	if (!Sitting)
	{
		const FVector Market = City->Place("Market").Pos, Park = City->Place("Park").Pos, Pier = City->Place("Pier").Pos;
		for (const FVector& Middle : { Market + FVector(700, 900, 0), Park + FVector(-1500, 1250, 0), Park + FVector(900, -1500, 0), FVector(-3400, City->SeaY + 1000, 0), FVector(3600, City->SeaY + 1200, 0), Pier - FVector(0, 1500, 0), FVector(-9300, City->SeaY - 250, 0) })
		{
			FFlock F;
			F.Middle = Middle;
			for (int32 i = 0; i < PerFlock; ++i)
			{
				FBird B;
				FHitResult Hit;
				for (int32 Try = 0; Try < 6 && B.Home.IsZero(); ++Try) // Clear ground, rather than a stall or a parasol
				{
					const FVector P = Middle + FRotator(0, FMath::FRand() * 360, 0).Vector() * FMath::FRandRange(40.f, 330.f);
					if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(P.X, P.Y, 900), FVector(P.X, P.Y, -300), ECC_WorldStatic) && Hit.ImpactPoint.Z < 75) { B.Home = Hit.ImpactPoint; }
				}
				B.At = B.Home;
				B.Yaw = FMath::FRand() * 360;
				B.Beat = FMath::FRand() * 9;
				F.Birds.Add(B);
			}
			Flocks.Add(F);
		}
		Sitting = Swarm(TEXT("GullSit"), Flocks.Num() * PerFlock);
		Flying = Swarm(TEXT("GullFly"), Flocks.Num() * PerFlock + Gliders);
		Wings = Swarm(TEXT("GullWing"), (Flocks.Num() * PerFlock + Gliders) * 2);
		Chimneys = AllOf(City, TEXT("SM_ChimneyA"));
		Chimneys.Append(AllOf(City, TEXT("SM_ChimneyB")));
	}
	const float Now = GetWorld()->GetTimeSeconds();
	for (int32 f = 0; f < Flocks.Num(); ++f)
	{
		FFlock& F = Flocks[f];
		const float Far = FVector::Dist(F.Middle, Me);
		if (F.Away == 0)
		{
			if (Far > 6000)
			{
				continue; // Too far to see them peck
			}
			const float Speed = Cat->Car ? 900.f : float(Cat->GetVelocity().Size2D());
			if (Far < 260 || (Far < 760 && Speed > 330))
			{
				F.Away = .01f;
				for (FBird& B : F.Birds)
				{
					const FVector D = (B.Home - Me).GetSafeNormal2D();
					B.Yaw = D.Rotation().Yaw + FMath::FRandRange(-55.f, 55.f);
					B.At = B.Home;
					B.Wait = FMath::FRandRange(0.f, .55f) + FVector::Dist2D(B.Home, Me) * .0006f;
				}
				NLSound::At(this, "Swipe1", F.Middle, .5f, .7f);
			}
		}
		else
		{
			F.Away += DeltaSeconds;
			if (F.Away > 40 && Far > 3200 && OutOfSight(F.Middle, 3200)) // Back again, as gulls always are
			{
				F.Away = 0;
				for (FBird& B : F.Birds) { B.At = B.Home; }
			}
			else if (F.Away > 12)
			{
				continue;
			}
		}
		for (int32 b = 0; b < F.Birds.Num(); ++b)
		{
			FBird& B = F.Birds[b];
			const int32 i = f * PerFlock + b;
			const bool bUp = F.Away > 0 && F.Away > B.Wait;
			if (B.Home.IsZero())
			{
				continue;
			}
			if (!bUp)
			{
				// A peck now and then, and a look round in between
				const float T = FMath::Fmod(Now + B.Beat, 5.5f), Peck = T < 1.2f ? FMath::Abs(FMath::Sin(T * 7.8f)) : 0;
				Sitting->UpdateInstanceTransform(i, FTransform(FRotator(-48 * Peck, B.Yaw + 24 * FMath::Sin((Now + B.Beat) * .35f), 0), B.At, FVector(1.15f)), true);
				SetWings(i, Nowhere, 0);
				continue;
			}
			const float T = F.Away - B.Wait;
			Sitting->UpdateInstanceTransform(i, Nowhere, true);
			if (F.Away > 11.5f)
			{
				SetWings(i, Nowhere, 0);
				continue;
			}
			B.Yaw += DeltaSeconds * (b % 2 ? 16 : -12);
			const float Climb = FMath::GetMappedRangeValueClamped(FVector2D(0, 6), FVector2D(430, 120), T);
			B.At += (FRotator(0, B.Yaw, 0).Vector() * FMath::GetMappedRangeValueClamped(FVector2D(0, 1.2f), FVector2D(180, 720), T) + FVector(0, 0, Climb)) * DeltaSeconds;
			const float Glide = FMath::Clamp((T - 3.5f) * .8f, 0.f, 1.f) * (FMath::Sin(Now * .9f + B.Beat) > -.2f ? 1 : 0);
			SetWings(i, FTransform(FRotator(FMath::Lerp(26.f, 4.f, FMath::Min(1.f, T / 4)), B.Yaw, b % 2 ? 14 : -12), B.At, FVector(1.15f)), FMath::Lerp(46 * FMath::Sin(Now * 21 + B.Beat), 8.f, Glide));
		}
	}
	// A few more ride the wind above the harbour all day
	for (int32 g = 0; g < Gliders; ++g)
	{
		const float Turn = Now * (.13f + .02f * g) * (g % 2 ? 1 : -1) + g * 1.7f, Wide = 1500 + 420 * g;
		const FVector P(FMath::Cos(Turn) * Wide + (g - 2) * 1900, 13600 + FMath::Sin(Turn) * Wide * .7f, 1150 + 170 * g + 90 * FMath::Sin(Now * .4f + g));
		const float Ahead = FMath::RadiansToDegrees(Turn) + (g % 2 ? 90 : -90);
		const bool bBeat = FMath::Fmod(Now + g * 3, 9.f) < 1.4f;
		SetWings(Flocks.Num() * PerFlock + g, City->Night() > .6f ? Nowhere : FTransform(FRotator(0, Ahead, g % 2 ? 16 : -16), P, FVector(1.5f)), bBeat ? 38 * FMath::Sin(Now * 13 + g) : 9);
	}
	for (UInstancedStaticMeshComponent* C : { Sitting.Get(), Flying.Get(), Wings.Get() }) { C->MarkRenderStateDirty(); }
	TickSmoke(City, Me, Now);
}

/** The nearest chimneys smoke. Every plume is a handful of soft balls that rise, spread and fade in turn. */
void ATown::TickSmoke(const ACity* City, const FVector& Me, float Now)
{
	if (Chimneys.IsEmpty())
	{
		return;
	}
	if (Smoke.IsEmpty())
	{
		UMaterialInterface* Look = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Puff.M_Puff"));
		UStaticMesh* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		for (int32 i = 0; i < Plumes * PerPlume && Look; ++i)
		{
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetMobility(EComponentMobility::Movable);
			M->SetStaticMesh(Ball);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			M->SetCastShadow(false);
			M->RegisterComponent();
			M->CreateDynamicMaterialInstance(0, Look)->SetVectorParameterValue("Color", FLinearColor(.62f, .60f, .60f));
			Smoke.Add(M);
		}
	}
	if (Now > SmokeSort)
	{
		SmokeSort = Now + 3;
		Chimneys.Sort([&Me](const FTransform& A, const FTransform& B) { return FVector::DistSquared2D(A.GetLocation(), Me) < FVector::DistSquared2D(B.GetLocation(), Me); });
	}
	for (int32 i = 0; i < Smoke.Num(); ++i)
	{
		const int32 Of = i / PerPlume;
		const bool bThere = Chimneys.IsValidIndex(Of) && City->Raining() < .5f;
		Smoke[i]->SetVisibility(bThere);
		if (bThere)
		{
			const float K = FMath::Frac(Now * .11f + float(i % PerPlume) / PerPlume + Of * .23f), Sway = FMath::Sin(Now * .5f + i * 1.9f);
			Smoke[i]->SetWorldLocation(Chimneys[Of].GetLocation() + FVector(210 * K * K + 14 * Sway * K, 90 * K * K, 235 + 330 * FMath::Pow(K, .8f)));
			Smoke[i]->SetWorldScale3D(FVector(.16f + .75f * K));
			CastChecked<UMaterialInstanceDynamic>(Smoke[i]->GetMaterial(0))->SetScalarParameterValue("Fade", .42f * FMath::Min(1.f, K * 8) * FMath::Square(1 - K));
		}
	}
}

/** Somebody who has found a bench, a crate or a skip with the sun on it, and is not moving for anyone. */
bool ATown::SpawnLounger()
{
	if (Beds.IsEmpty())
	{
		ACity* City = ACity::Get(this);
		for (const FTransform& T : AllOf(City, TEXT("SM_bench_wood_a"))) { WoodBenches.Add(T.GetLocation()); }
		for (const TCHAR* Model : { TEXT("SM_Bench"), TEXT("SM_bench_wood_a"), TEXT("SM_Dumpster"), TEXT("SM_Crate"), TEXT("SM_CardBox") }) { Beds.Append(AllOf(City, Model)); }
	}
	for (int32 Try = 0; Try < 10 && Beds.Num(); ++Try)
	{
		const FTransform& Bed = Beds[FMath::RandHelper(Beds.Num())];
		const FVector P = Bed.GetLocation();
		const float D = FVector::Dist2D(P, Cat->Spot());
		FHitResult Hit;
		if (D < 900 || D > 7000 || !OutOfSight(P, 1600) || !GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 420), P, ECC_WorldStatic) || Hit.ImpactPoint.Z - P.Z > 190 || Hit.ImpactPoint.Z - P.Z < 25)
		{
			continue; // Under an awning, say
		}
		bool bTaken = false;
		for (const AFolk* F : Folk) { bTaken |= IsValid(F) && FVector::Dist(F->GetActorLocation(), P) < 260; }
		if (bTaken)
		{
			continue;
		}
		AFolk* F = AddFolk("TownCat", ESide::Civilian, FVector(P.X, P.Y, Hit.ImpactPoint.Z + 40), Bed.Rotator().Yaw + (FMath::RandBool() ? 0 : 180));
		F->bLounge = true;
		if (WoodBenches.Contains(P))
		{
			// The planks are lower than the collision of this bench
			F->GetMesh()->SetRelativeLocation(FVector(0, 0, -47 - FMath::Clamp(Hit.ImpactPoint.Z - P.Z - 44.6f * Bed.GetScale3D().Z, 0.f, 60.f)));
		}
		F->BaseMove = FMath::FRand() < .7f ? "Sleep" : "Sit";
		static const FLinearColor Coats[] = { FLinearColor(1, .72f, .42f), FLinearColor(.50f, .46f, .46f), FLinearColor(1, .95f, .88f), FLinearColor(.62f, .42f, .30f) };
		F->SetTint(Coats[FMath::RandHelper(UE_ARRAY_COUNT(Coats))]);
		return true;
	}
	return false;
}

/** Shopping, carried the way cats carry things. */
void AFolk::CarryShopping()
{
	const USkeletalMesh* Body = GetMesh()->GetSkeletalMeshAsset();
	if (!Body)
	{
		return;
	}
	const FReferenceSkeleton& Bones = Body->GetRefSkeleton();
	FTransform Rest = FTransform::Identity;
	for (int32 B = Bones.FindBoneIndex("head"); B >= 0; B = Bones.GetParentIndex(B)) { Rest = Rest * Bones.GetRefBonePose()[B]; }
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	bShopping = true;
	C->SetStaticMesh(ACity::Kit(TEXT("ShopBag")));
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetupAttachment(GetMesh(), "head");
	C->SetRelativeTransform(FTransform(FRotator(0, 90, 0), FVector(70, 0, 68)).GetRelativeTransform(Rest));
	C->SetCullDistance(5000);
	C->RegisterComponent();
}
