// Cars: handling, traffic and police pursuit.
#include "Town.h"

#include "City.h"
#include "Components/PoseableMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Engine/SkeletalMesh.h"
#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/DecalComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlayerCat.h"
#include "NLGame.h"
#include "NLSound.h"

namespace
{
	struct FCarKind { float Length, Width, Height, Wheel, Base, Track, Top, Health; FVector Seat; bool bOpen; };
	// Sizes match tools/make_city.py
	const TMap<FString, FCarKind> CarKinds = {
		{ "Compact", { 388, 178, 133, 32, 230, 143, 1450, 90, FVector(-18, -40, 59), false } },
		{ "Muscle", { 493, 204, 133, 37, 285, 163, 1700, 130, FVector(-40, -40, 59), true } },
		{ "Taxi", { 458, 190, 150, 34, 270, 153, 1500, 110, FVector::ZeroVector, false } },
		{ "Van", { 508, 212, 216, 37, 310, 168, 1350, 170, FVector::ZeroVector, false } },
		// From the Vehicle Variety Pack
		{ "Hatchback", { 394, 172, 124, 27, 239, 138, 1450, 90, FVector::ZeroVector, false } },
		{ "Pickup", { 430, 182, 142, 30, 256, 132, 1400, 150, FVector::ZeroVector, false } },
		{ "SUV", { 420, 190, 169, 38, 264, 156, 1450, 160, FVector::ZeroVector, false } },
		{ "SportsCar", { 436, 204, 112, 31, 254, 168, 1700, 120, FVector::ZeroVector, false } },
		{ "Police", { 478, 198, 150, 35, 280, 158, 1620, 140, FVector::ZeroVector, false } } };

	constexpr float Clear = 24;
	constexpr float HalfWay = ATown::HalfRoad, Lane = ATown::Lane;
	const FVector RimAxis = FVector(.90, 0, -.44).GetSafeNormal(); // The steering column, pointing away from the driver
	const FName Hubs[] = { "Wheel_Front_Left", "Wheel_Front_Right", "Wheel_Rear_Left", "Wheel_Rear_Right" };

	/** Everyday cars use the finer models when they are there. */
	USkeletalMesh* FineCar(FString& Kind)
	{
		const TCHAR* Fine = Kind == "Compact" ? TEXT("Hatchback") : Kind == "Van" ? (FMath::RandBool() ? TEXT("SUV") : TEXT("Pickup")) : Kind == "Sports" ? TEXT("SportsCar") : Kind == "Taxi" ? TEXT("Hatchback") : Kind == "Police" ? TEXT("SUV") : nullptr;
		USkeletalMesh* M = Fine && !FParse::Param(FCommandLine::Get(), TEXT("NLPlain")) ? LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/VehicleVarietyPack/Skeletons/SK_%s.SK_%s"), Fine, Fine), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
		Kind = M ? FString(Fine) : Kind == "Sports" ? FString(TEXT("Muscle")) : Kind;
		return M;
	}
}

ACar::ACar()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	Box = CreateDefaultSubobject<UBoxComponent>("Box");
	RootComponent = Box;
	Box->SetCollisionProfileName("BlockAllDynamic");
	Box->SetCollisionObjectType(ECC_Vehicle);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body = CreateDefaultSubobject<UStaticMeshComponent>("Body");
	Body->SetupAttachment(Box);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* W = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), i));
		W->SetupAttachment(Body);
		W->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels.Add(W);
	}
	Beam = CreateDefaultSubobject<USpotLightComponent>("Beam");
	Beam->SetupAttachment(Body);
	Beacon = CreateDefaultSubobject<UPointLightComponent>("Beacon");
	Beacon->SetupAttachment(Body);
}

void ACar::Tune(FLinearColor Paint, int32 Engine, int32 Armour)
{
	const FCarKind& K = CarKinds[Kind];
	TopSpeed = K.Top * (1 + .06f * Engine);
	const float Part = Health / MaxHealth;
	MaxHealth = K.Health * (1 + .35f * Armour);
	Health = MaxHealth * Part;
	for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* M = Cast<UMaterialInstanceDynamic>(Body->GetMaterial(i)))
		{
			M->SetVectorParameterValue("Tint", Paint);
		}
	}
}

void ACar::Setup(const FString& InKind, FLinearColor Paint)
{
	Kind = InKind;
	USkeletalMesh* Fine = FineCar(Kind);
	FCarKind K = CarKinds[Kind];
	if (Fine && (InKind == "Taxi" || InKind == "Police"))
	{
		// Only the looks change
		K.Top = CarKinds[InKind].Top;
		K.Health = CarKinds[InKind].Health;
		Paint = InKind == "Taxi" ? FLinearColor(1, .56f, .03f) : FLinearColor(.045f, .075f, .22f);
	}
	Length = K.Length;
	Width = K.Width;
	Height = K.Height;
	WheelRadius = K.Wheel;
	TopSpeed = K.Top;
	Health = MaxHealth = K.Health;
	Seat = K.Seat;
	bOpenTop = K.bOpen;
	const float Mid = (Height - Clear) / 2;
	Box->SetBoxExtent(FVector(Length / 2, Width / 2, Mid));
	if (!Fine)
	{
		Body->SetStaticMesh(ACity::Kit(Kind));
	}
	Body->SetRelativeLocation(FVector(0, 0, -Mid - Clear));
	for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
	{
		if (UMaterialInterface* M = Body->GetMaterial(i); M && M->GetName().StartsWith(TEXT("M_Paint")))
		{
			Body->CreateDynamicMaterialInstance(i)->SetVectorParameterValue("Tint", Paint);
		}
	}
	for (int32 i = 0; i < 4; ++i)
	{
		Wheels[i]->SetStaticMesh(ACity::Kit("Wheel"));
		Wheels[i]->SetRelativeScale3D(FVector(K.Wheel / 100));
		Wheels[i]->SetRelativeLocation(FVector((i < 2 ? 1 : -1) * K.Base / 2, (i % 2 ? 1 : -1) * K.Track / 2, K.Wheel));
	}
	if (bOpenTop)
	{
		Rim = NewObject<UStaticMeshComponent>(this);
		Rim->SetupAttachment(Body);
		Rim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Rim->SetStaticMesh(ACity::Kit("SteerWheel"));
		Rim->SetRelativeLocationAndRotation(FVector(22, Seat.Y, 80.5f), FQuat::FindBetweenVectors(FVector::ForwardVector, RimAxis));
		Rim->RegisterComponent();
	}
	if (Fine)
	{
		Shell = NewObject<UPoseableMeshComponent>(this);
		Shell->SetupAttachment(Body);
		Shell->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Shell->SetSkinnedAssetAndUpdate(Fine);
		Shell->RegisterComponent();
		if (InKind == "Taxi" || InKind == "Police")
		{
			UStaticMeshComponent* Sign = NewObject<UStaticMeshComponent>(this);
			Sign->SetupAttachment(Body);
			Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Sign->SetStaticMesh(ACity::Kit(InKind == "Taxi" ? "TaxiSign" : "LightBar"));
			Sign->SetRelativeLocation(FVector(InKind == "Taxi" ? -30 : -20, 0, Height - 3));
			Sign->RegisterComponent();
		}
		if (UMaterialInterface* Squares = InKind == "Taxi" ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_Checker.M_Checker")) : nullptr)
		{
			for (const float Side : { -1.f, 1.f }) // A thin one for each flank, so that it stays off the seats
			{
				UDecalComponent* Band = NewObject<UDecalComponent>(this);
				Band->SetupAttachment(Body);
				Band->SetDecalMaterial(Squares);
				Band->DecalSize = FVector(16, 143, 6.5f);
				Band->SetRelativeLocationAndRotation(FVector(0, Side * (Width / 2 - 10), 66), FRotator(0, -90 * Side, 0));
				Band->SetFadeScreenSize(.004f);
				Band->RegisterComponent();
			}
		}
		Paint.A = 1;
		for (int32 i = 0; i < Shell->GetNumMaterials(); ++i)
		{
			if (GetNameSafe(Shell->GetMaterial(i)).EndsWith(TEXT("_Body")))
			{
				Shell->CreateDynamicMaterialInstance(i)->SetVectorParameterValue("Tint", Paint);
			}
		}
		for (int32 i = 0; i < 4; ++i)
		{
			Wheels[i]->SetVisibility(false);
			HubRest[i] = Shell->GetBoneQuaternion(Hubs[i], EBoneSpaces::ComponentSpace);
		}
	}
	USpotLightComponent* Spot = CastChecked<USpotLightComponent>(Beam);
	Spot->SetRelativeLocation(FVector(Length / 2 + 6, 0, 62));
	Spot->SetRelativeRotation(FRotator(-7, 0, 0));
	Spot->SetIntensityUnits(ELightUnits::Candelas);
	Spot->SetIntensity(0);
	Spot->SetLightColor(FLinearColor(1, .86f, .66f));
	Spot->SetOuterConeAngle(38);
	Spot->SetInnerConeAngle(12);
	Spot->SetAttenuationRadius(2600);
	Spot->SetCastShadows(false);
	Spot->MaxDrawDistance = 7000;
	Beacon->SetRelativeLocation(FVector(0, 0, Height + 50));
	Beacon->SetIntensityUnits(ELightUnits::Candelas);
	Beacon->SetIntensity(0);
	Beacon->SetAttenuationRadius(1300);
	Beacon->SetCastShadows(false);
	GroundZ = GetActorLocation().Z;
	SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, GroundZ + Clear + Mid));
	Motor = NLSound::Loop(this, "Engine", Box);
}

void ACar::Honk()
{
	if (HonkTime <= 0)
	{
		HonkTime = FMath::FRandRange(2.f, 4.f);
		NLSound::At(this, "Horn", GetActorLocation(), .55f, Kind == "Van" ? .8f : Kind == "Compact" ? 1.2f : 1);
	}
}

void ACar::StartTraffic(FIntPoint A, FIntPoint B)
{
	bTraffic = true;
	bTurning = false;
	From = A;
	To = B;
	Then = FIntPoint(-1, -1);
}

FVector ACar::DoorSpot() const
{
	const FVector P = GetActorLocation(), R = GetActorRightVector();
	const FVector Tries[] = { -R * (Width / 2 + 60), R * (Width / 2 + 60), -GetActorForwardVector() * (Length / 2 + 70), GetActorForwardVector() * (Length / 2 + 70) };
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CarDoor), false, this);
	Q.AddIgnoredActor(Driver);
	for (const FVector& T : Tries)
	{
		if (!GetWorld()->OverlapBlockingTestByChannel(P + T + FVector(0, 0, 15), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(28, 47), Q))
		{
			return P + T + FVector(0, 0, 15);
		}
	}
	return P + FVector(0, 0, Height / 2 + 90);
}

bool ACar::PathBlocked(float Ahead) const
{
	TArray<FHitResult> Hits;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CarAhead), false, this);
	FCollisionObjectQueryParams O;
	O.AddObjectTypesToQuery(ECC_Pawn);
	O.AddObjectTypesToQuery(ECC_Vehicle);
	const FVector D = FRotator(0, GetActorRotation().Yaw + Steer * 16, 0).Vector();
	const FVector A = GetActorLocation() + D * (Length / 2 - 20);
	GetWorld()->SweepMultiByObjectType(Hits, A, A + D * Ahead, GetActorQuat(), O, FCollisionShape::MakeBox(FVector(20, Width / 2 + 8, 50)), Q);
	for (const FHitResult& H : Hits)
	{
		const AFolk* F = Cast<AFolk>(H.GetActor());
		if (!F || !F->IsDown())
		{
			return true;
		}
	}
	return false;
}

void ACar::SteerTo(FVector Goal, float Speed)
{
	const FVector Local = GetActorTransform().InverseTransformPosition(Goal);
	const float Angle = FMath::Atan2(Local.Y, Local.X);
	Pedals.X = FMath::Clamp(Angle * 2.4f, -1.f, 1.f);
	const float Want = Speed - Forward();
	Pedals.Y = FMath::Clamp(Want / 160, -1.f, 1.f);
	if (Speed <= 0 && Forward() < 25)
	{
		Pedals.Y = 0;
		Velocity *= .8f;
	}
}

/** Keeps to the right-hand lane, stops at red lights and for anything in the way. */
void ACar::DriveTraffic(float DeltaSeconds)
{
	const ATown* Town = ATown::Get(this);
	auto Inside = [](FIntPoint P) { return P.X >= 0 && P.X <= 5 && P.Y >= 0 && P.Y <= 4; };
	if (!Inside(Then))
	{
		TArray<FIntPoint> Ways;
		for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
		{
			if (Inside(To + D) && To + D != From)
			{
				Ways.Add(To + D);
				if (D == To - From)
				{
					Ways.Add(To + D); // straight on is twice as likely
				}
			}
		}
		Then = Ways[FMath::RandHelper(Ways.Num())];
	}
	const FVector P = GetActorLocation();
	const FIntPoint A = bTurning ? To : From, B = bTurning ? Then : To;
	const FVector NA = Town->Node(A), NB = Town->Node(B);
	const FVector D = (NB - NA).GetSafeNormal2D();
	const FVector Right(-D.Y, D.X, 0);
	const float Run = FVector::Dist2D(NA, NB);
	const float Along = (P - NA) | D;
	float Speed = 880;
	FVector Goal;
	if (bTurning)
	{
		Goal = NA + Right * Lane + D * FMath::Max(HalfWay + 200, Along + 420);
		Speed = Then - To == To - From ? 760 : 400;
		if (Along > HalfWay + 60)
		{
			From = To;
			To = Then;
			Then = FIntPoint(-1, -1);
			bTurning = false;
		}
	}
	else
	{
		Goal = NA + Right * Lane + D * (Along + 480);
		const float Stop = Run - HalfWay - 320 - Length / 2 - Along;
		if (Stop < 700 && Stop > -60 && !Town->GreenFor(FMath::Abs(D.X) > .5f))
		{
			Speed = FMath::Clamp(Stop * 1.5f, 0.f, 880.f);
			if (Stop < 25)
			{
				Speed = 0;
			}
		}
		else if (Stop < 260)
		{
			Speed = 520;
		}
		if (Along > Run - HalfWay - 260)
		{
			bTurning = true;
		}
	}
	if (PathBlocked(150 + FMath::Max(0.f, Forward()) * .55f))
	{
		Speed = 0;
		BlockTime += DeltaSeconds;
		if (BlockTime > 2.5f && Town->Cat && FVector::Dist2D(Town->Cat->GetActorLocation(), P) < 1500)
		{
			Honk();
		}
	}
	else
	{
		BlockTime = FMath::Max(0.f, BlockTime - DeltaSeconds * 2);
	}
	SteerTo(Goal, Speed);
}

void ACar::DriveChase(float DeltaSeconds)
{
	ATown* Town = ATown::Get(this);
	const APlayerCat* Cat = Town->Cat;
	const FVector P = GetActorLocation();
	const bool bHot = Town->Paws() > 0 && !Cat->IsKnockedOut();
	const FVector Foe = Town->IsHidden() ? Town->SeenAt : Cat->Spot();
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CarChase), false, this);
	Q.AddIgnoredActor(Cat);
	Q.AddIgnoredActor(Cat->Car);
	const bool bClear = !GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 50), FVector(Foe.X, Foe.Y, P.Z + 50), ECC_WorldStatic, Q);
	// The way there may be clear while the cat is out of sight, as on the roof of an open garage
	if (bClear && bHot && FVector::Dist(P, Cat->Spot()) < 3500 && !Cat->IsUnseen()
		&& !GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 90), Cat->Spot() + FVector(0, 0, 25), ECC_WorldStatic, Q))
	{
		Town->SawPlayer(Cat->Spot());
	}
	bSiren = bHot;
	FVector Goal = Foe;
	if (!bClear)
	{
		// Take the junction that is closest to the player and can be seen from here
		float Best = 1e12f;
		for (int32 i = 0; i <= 5; ++i)
		{
			for (int32 j = 0; j <= 4; ++j)
			{
				const FVector N = Town->Node(FIntPoint(i, j));
				const float Leg = FVector::Dist2D(P, N);
				if (Leg < 500 || Leg > 7200 || FMath::Min(FMath::Abs(N.X - P.X), FMath::Abs(N.Y - P.Y)) > HalfWay + 120)
				{
					continue;
				}
				const float Cost = Leg * .6f + FMath::Abs(N.X - Foe.X) + FMath::Abs(N.Y - Foe.Y);
				if (Cost < Best)
				{
					Best = Cost;
					Goal = N;
				}
			}
		}
	}
	const float Dist = FVector::Dist2D(P, Goal);
	const float Angle = FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, (Goal - P).Rotation().Yaw));
	float Speed = !bHot ? 0 : FMath::GetMappedRangeValueClamped(FVector2D(12, 75), FVector2D(TopSpeed * .92f, 480), Angle);
	if (bClear && !Cat->Car)
	{
		Speed = FMath::Min(Speed, FMath::Max(0.f, (Dist - 480) * 1.6f)); // pull up and let the officers do the running
	}
	if (ReverseTime > 0)
	{
		ReverseTime -= DeltaSeconds;
		SteerTo(Goal, 0);
		Pedals = FVector2D(-Pedals.X, -1);
		return;
	}
	if (Speed > 300 && Velocity.Size2D() < 90)
	{
		StuckTime += DeltaSeconds;
		if (StuckTime > 1.2f)
		{
			StuckTime = 0;
			ReverseTime = 1.1f;
		}
	}
	else
	{
		StuckTime = 0;
	}
	SteerTo(Goal, Speed);
}

void ACar::Move(float Dt)
{
	const bool bPower = !IsWreck();
	const float Throttle = bPower ? Pedals.Y : 0;
	// The player chooses how much the car helps. Everybody else drives the normal way
	const ANLGame* Game = Driver ? ANLGame::Get(this) : nullptr;
	const int32 Style = Game && Game->Prefs ? FMath::Clamp(Game->Prefs->DriveStyle, 0, 2) : 1;
	const float Pace[] = { .92f, 1, 1.25f }, Keep[] = { 11, 8.5f, 6.5f }, Bend[] = { 1.12f, 1, .92f };
	const float Cough = Driver && Health < MaxHealth / 3 ? .82f : 1;
	const float Top = TopSpeed * Pace[Style] * Cough * (bBoost ? 1.25f : 1);
	const float Wet = 1;
	float F = Forward();
	Steer = FMath::FInterpTo(Steer, Pedals.X, Dt, FMath::Abs(Pedals.X) < FMath::Abs(Steer) ? 11 : 8); // Straightens faster than it turns in

	// Turning first and then splitting the old velocity into the new axes is what makes the car slide
	const float Bite = FMath::Clamp(F / 360, -1.f, 1.f) * (1 - .30f * FMath::Clamp(FMath::Abs(F) / Top, 0.f, 1.f));
	float Rate = Steer * Bite * (bHandbrake ? 165 : 128) * Bend[Style] * (.7f + .3f * Grip);
	if (Driver && Style < 2 && FMath::Abs(Pedals.X) < .1f && F > 450)
	{
		// Hands off the wheel, and the car lines up with the street
		const FVector At = GetActorLocation();
		const float Facing = GetActorRotation().Yaw, Off = FMath::FindDeltaAngleDegrees(Facing, FMath::RoundToFloat(Facing / 90) * 90);
		const bool bAlongX = FMath::Abs(GetActorForwardVector().X) > .7f;
		const float Aside = bAlongX ? FMath::Abs(At.Y / ATown::BlockY - FMath::RoundToFloat(At.Y / ATown::BlockY)) * ATown::BlockY : FMath::Abs(FMath::Frac(FMath::Abs(At.X / ATown::BlockX)) - .5f) * ATown::BlockX;
		if (FMath::Abs(Off) < 14 && Aside < HalfWay)
		{
			Rate += FMath::Clamp(Off * 3, -24.f, 24.f);
		}
	}
	FRotator Yaw(0, GetActorRotation().Yaw + Rate * Dt, 0);
	const FVector Ahead = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetScaledAxis(EAxis::Y);
	F = Velocity | Ahead;
	float Slide = Velocity | Right;
	const float Hold = (bHandbrake ? 1.5f : Keep[Style]) * Grip * Wet;
	const float Kept = Slide * FMath::Exp(-Hold * Dt);
	F += FMath::Sign(F) * FMath::Abs(Slide - Kept) * .45f;
	Slide = Kept;
	if (Throttle != 0 && F * Throttle < -10)
	{
		F += Throttle * 2900 * Dt; // brakes
	}
	else if (Throttle != 0)
	{
		const float Limit = Throttle > 0 ? Top : 620;
		F += Throttle * TopSpeed * .58f * FMath::Max(0.f, 1 - FMath::Square(FMath::Abs(F) / Limit)) * Dt * 1.35f;
	}
	else
	{
		F = FMath::FInterpConstantTo(F, 0, Dt, 300);
	}
	if (Driver && Style < 2 && !bHandbrake && FMath::Abs(Steer) > .55f && F > Top * .62f)
	{
		F = FMath::FInterpConstantTo(F, Top * .62f, Dt, Style ? 700 : 1100); // Lifts off in tight bends
	}
	if (bHandbrake)
	{
		F = FMath::FInterpConstantTo(F, 0, Dt, 900);
	}
	Velocity = Ahead * F + Right * Slide;

	// Height and lean come from the ground under the axles
	const FVector P = GetActorLocation();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CarMove), false, this);
	Q.AddIgnoredActor(Driver);
	auto Ground = [&](float X)
	{
		FHitResult H;
		const FVector A = P + Ahead * X;
		// Only the city counts. Two overlapping cars that stood on each other would climb for ever
		return GetWorld()->LineTraceSingleByObjectType(H, A + FVector(0, 0, 40), A - FVector(0, 0, 500), FCollisionObjectQueryParams(ECC_WorldStatic), Q) ? float(H.ImpactPoint.Z) : GroundZ - 60;
	};
	const float Front = Ground(Length * .32f), Back = Ground(-Length * .32f);
	const float Level = FMath::Max((Front + Back) / 2, FMath::Max(Front, Back) - 30);
	GroundZ = Level < GroundZ - 25 ? FMath::Max(Level, GroundZ - 900 * Dt) : FMath::FInterpTo(GroundZ, Level, Dt, 16);
	const float Mid = (Height - Clear) / 2;

	FVector Step = Velocity * Dt;
	SetActorRotation(Yaw);
	SetActorLocation(FVector(P.X, P.Y, GroundZ + Clear + Mid));
	for (int32 Try = 0; Try < 4 && !Step.IsNearlyZero(.01f); ++Try)
	{
		FHitResult Hit;
		SetActorLocation(GetActorLocation() + Step, true, &Hit);
		if (!Hit.bBlockingHit)
		{
			break;
		}
		Step *= 1 - Hit.Time;
		AActor* Other = Hit.GetActor();
		const float Speed = Velocity.Size2D();
		if (AProp* Prop = Cast<AProp>(Other))
		{
			const int32 Bill = Prop->Hit(Velocity * .9f + FVector(0, 0, 200), 6 + Speed * .05f);
			Box->IgnoreActorWhenMoving(Prop, true);
			if (Driver)
			{
				Driver->Bill(Bill);
			}
			Velocity *= .985f;
			continue;
		}
		if (ACity* City = Cast<ACity>(Other); City && (Driver || bCop) && Speed > 380)
		{
			float Harm = 0, Left = 1;
			int32 Bill = 0;
			if (City->Knock(Hit, Velocity, Harm, Left, Bill))
			{
				Velocity *= Left;
				Health = FMath::Max(0.f, Health - Harm * (Driver ? 1 : .5f));
				NLSound::At(this, "Crash", Hit.ImpactPoint, FMath::Clamp(Speed / 1800, .3f, .8f));
				if (Driver)
				{
					Driver->Shake(FMath::Clamp(Speed / 2200, .2f, .6f));
					Driver->Bill(Bill);
				}
				continue;
			}
		}
		if (AFolk* Man = Cast<AFolk>(Other))
		{
			Box->IgnoreActorWhenMoving(Man, true);
			if (Speed > 330)
			{
				Man->Hurt(Speed * .055f, Velocity * .55f + FVector(0, 0, 360), Driver ? (AActor*)Driver : this);
				if (Driver && Speed > 800)
				{
					Driver->ActionShot(Man, .55f, .25f, 14);
				}
			}
			else
			{
				Man->LaunchCharacter(Right * 260 * (FMath::RandBool() ? 1 : -1) + FVector(0, 0, 160), true, true);
				Man->Scare(GetActorLocation());
			}
			continue;
		}
		if (APlayerCat* Cat = Cast<APlayerCat>(Other))
		{
			if (Speed > 330)
			{
				Cat->Hurt(FMath::Min(34.f, Speed * .024f), Velocity * .5f + FVector(0, 0, 420), this);
			}
			Velocity *= .3f;
			break;
		}
		FVector N = Hit.ImpactNormal.GetSafeNormal2D();
		if (Hit.bStartPenetrating && Cast<ACar>(Other))
		{
			N = (GetActorLocation() - Other->GetActorLocation()).GetSafeNormal2D(); // Slide out sideways, never upwards
			N = N.IsNearlyZero() ? Right : N;
		}
		if (N.IsNearlyZero())
		{
			break;
		}
		if (Hit.bStartPenetrating)
		{
			SetActorLocation(GetActorLocation() + N * FMath::Min(Hit.PenetrationDepth + 2, 60.f));
		}
		const float Into = -(Velocity | N);
		if (ACar* Car = Cast<ACar>(Other))
		{
			Car->Velocity -= N * Into * .65f;
			if (Into > 420)
			{
				Car->Bash((Into - 300) * .025f);
			}
		}
		if (Into > 0)
		{
			// A graze slides along the wall and turns the nose with it. Only a square hit bounces
			const bool bGraze = Into < Speed * .5f;
			Velocity += N * Into * (bGraze ? 1.04f : 1.28f);
			if (bGraze && Driver)
			{
				const float Along = FVector::VectorPlaneProject(Ahead * (F < 0 ? -1 : 1), N).Rotation().Yaw + (F < 0 ? 180 : 0);
				SetActorRotation(FRotator(0, FMath::FixedTurn(GetActorRotation().Yaw, Along, 150 * Dt), 0));
			}
			Step = FVector::VectorPlaneProject(Step, N);
			if (Into > 330 && CrashTime <= 0)
			{
				CrashTime = .35f;
				Health = FMath::Max(0.f, Health - (Into - 260) * (Driver ? (Style ? .020f : .013f) : .012f));
				if (Driver)
				{
					const UStaticMeshComponent* What = Cast<UStaticMeshComponent>(Hit.GetComponent());
					UE_LOG(LogTemp, Display, TEXT("NL3 car hit %s at %s, normal %s"), *GetNameSafe(What && What->GetStaticMesh() ? (const UObject*)What->GetStaticMesh() : Other), *Hit.ImpactPoint.ToCompactString(), *Hit.ImpactNormal.ToCompactString());
				}
				NLSound::At(this, "Crash", Hit.ImpactPoint, FMath::Clamp(Into / 1500, .25f, 1.f));
				if (Driver)
				{
					Driver->Shake(FMath::Clamp(Into / 1100, .2f, 1.f));
					if (Into > 850)
					{
						Driver->ActionShot(Other, .55f, .25f, 14);
					}
					if (Cast<ACar>(Other))
					{
						ATown::Get(this)->Crime(GetActorLocation(), .3f);
					}
				}
			}
		}
	}
	const float Lean = FMath::Clamp(Steer * F / Top * -5.5f, -6.f, 6.f);
	Roll = FMath::FInterpTo(Roll, Lean, Dt, 6);
	const float Tilt = FMath::RadiansToDegrees(FMath::Atan2(Front - Back, Length * .64f)) + FMath::Clamp(Throttle * (F > 0 ? 1 : -1), -1.f, 1.f) * 1.1f;
	Pitch = FMath::FInterpTo(Pitch, FMath::Clamp(Tilt, -14.f, 14.f), Dt, 9);
	Body->SetRelativeRotation(FRotator(Pitch, 0, Roll));
	Spin = FMath::Fmod(Spin - F * Dt / WheelRadius * 57.3f, 360.f);
	for (int32 i = 0; i < 4; ++i)
	{
		const FQuat Turn = FQuat(FVector::UpVector, i < 2 ? FMath::DegreesToRadians(Steer * 27) : 0) * FQuat(FVector::RightVector, FMath::DegreesToRadians(-Spin));
		if (Shell)
		{
			Shell->SetBoneRotationByName(Hubs[i], (Turn * HubRest[i]).Rotator(), EBoneSpaces::ComponentSpace);
		}
		else
		{
			Wheels[i]->SetRelativeRotation(Turn);
		}
	}
	if (Rim)
	{
		Rim->SetRelativeRotation(FQuat(RimAxis, FMath::DegreesToRadians(-70 * Steer)) * FQuat::FindBetweenVectors(FVector::ForwardVector, RimAxis));
	}
	const bool bSkid = FMath::Abs(Slide) > 260;
	if (Driver)
	{
		if (!Skid)
		{
			Skid = NLSound::Loop(this, "Screech", Box);
		}
		Skid->SetVolumeMultiplier(FMath::Max(.001f, NLSound::Effects * (bSkid ? .55f : 0)));
	}
}

void ACar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, .05f);
	HonkTime -= Dt;
	CrashTime -= Dt;
	const ATown* Town = ATown::Get(this);
	if (!Driver && Town && Town->Cat)
	{
		Pedals = FVector2D::ZeroVector;
		if (bCop && !IsWreck())
		{
			DriveChase(Dt);
		}
		else if (bTraffic && !IsWreck())
		{
			DriveTraffic(Dt);
		}
	}
	if (Driver || bTraffic || bCop || Velocity.SizeSquared() > 100)
	{
		Move(Dt);
	}
	const float Night = ACity::Get(this) ? ACity::Get(this)->Night() : 0;
	const bool bRunning = (Driver || bTraffic || bCop) && !IsWreck();
	Beam->SetIntensity(bRunning ? 42 * Night : 0);
	Beam->SetVisibility(bRunning && Night > .1f);
	Beacon->SetVisibility(bSiren);
	if (bSiren)
	{
		const bool bRed = FMath::Fmod(GetWorld()->GetTimeSeconds(), .5) < .25;
		Beacon->SetLightColor(bRed ? FLinearColor(1, .04f, .03f) : FLinearColor(.05f, .16f, 1));
		Beacon->SetIntensity(FMath::Lerp(60.f, 26.f, Night));
	}
	if (bSiren && !Wail)
	{
		Wail = NLSound::Loop(this, "Siren", Box);
	}
	if (Wail)
	{
		Wail->SetVolumeMultiplier(FMath::Max(.001f, bSiren ? NLSound::Effects * .3f : 0));
	}
	if (Motor)
	{
		const float Rev = FMath::Clamp(FMath::Abs(Forward()) / TopSpeed, 0.f, 1.2f);
		const float Gear = FMath::Fmod(Rev * 3.6f, 1.f) * .5f + Rev * .55f;
		Motor->SetVolumeMultiplier(FMath::Max(.001f, bRunning ? NLSound::Effects * (Driver ? .30f + .25f * FMath::Abs(Pedals.Y) : .12f) : 0));
		Motor->SetPitchMultiplier((Kind == "Muscle" ? .8f : Kind == "Van" ? .75f : 1) * (.6f + Gear));
	}
	SmokeTime -= Dt;
	const float Well = Health / MaxHealth;
	if (Driver && Well > 0 && Well < 1 / 3.f && !bWarned)
	{
		bWarned = true;
		ANLGame::Get(this)->Pop(bOwned ? TEXT("The engine is coughing. Get it to Wrench's garage") : TEXT("The engine is coughing. It won't last long"));
		NLSound::Play(this, "Click", 1, .5f);
		if (bOwned) { ATown::Get(this)->Help = FVector(600, -Lane, 80); }
	}
	bWarned = bWarned && Well < .5f;
	if (Well < .55f && SmokeTime <= 0 && Town && Town->Cat && FVector::Dist2D(Town->Cat->GetActorLocation(), GetActorLocation()) < 5000)
	{
		SmokeTime = IsWreck() ? .12f : Well < 1 / 3.f ? .2f : .5f;
		ACity::Get(this)->Puff(GetActorLocation() + GetActorForwardVector() * Length * .36f + FVector(0, 0, 45), IsWreck() ? FLinearColor(.03f, .03f, .03f) : Well < 1 / 3.f ? FLinearColor(.16f, .16f, .16f) : FLinearColor(.75f, .75f, .75f), 1.f);
	}
}
