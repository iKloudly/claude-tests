#include "Town.h"

#include "City.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PlayerCat.h"
#include "NLGame.h"
#include "NLSound.h"
#include "Story.h"

ATown::ATown()
{
	PrimaryActorTick.bCanEverTick = true;
}

ATown* ATown::Get(const UObject* World)
{
	for (TActorIterator<ATown> It(World->GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

FVector ATown::Node(FIntPoint P) const
{
	return FVector((P.X - 2.5f) * BlockX, (P.Y - 2) * BlockY, 0);
}

void ATown::Breakdown(ACar* C)
{
	ANLGame* Game = ANLGame::Get(this);
	if (!C->bOwned)
	{
		Game->Pop(Game->Save->bOwnsCar ? TEXT("This one's done for. Take another, or fetch your own from Wrench") : TEXT("This one's done for. Borrow another"));
		return;
	}
	Game->Pop(TEXT("Your car broke down"));
	CallTime = 1.6f; // The cat gets clear of the smoke first
}

/** Wrench brings the car to the player, or keeps it ready at the garage. */
void ATown::TickHelp(float Dt)
{
	ANLGame* Game = ANLGame::Get(this);
	ACar* Mine = Game->Story ? Game->Story->OwnCar() : nullptr;
	if (!Help.IsZero() && (FVector::Dist2D(Help, Cat->Spot()) < 450 || (Mine && Cat->Car == Mine && Mine->Health > Mine->MaxHealth * .5f)))
	{
		Help = FVector::ZeroVector;
	}
	if (CallTime <= 0 || Game->Screen != EScreen::Play || Game->Story->InScene() || Cat->IsKnockedOut())
	{
		return;
	}
	CallTime -= Dt;
	if (CallTime > 0)
	{
		return;
	}
	const FVector Shop = FVector(600, -Lane, 80);
	const int32 Price = Game->Save->Money >= 40 ? 40 : 0;
	Game->Choose(TEXT("Wrench is on the phone"), Price ? TEXT("I can hear that engine from here. Well, I could. I've patched up a spare. Shall I bring it, or will you fetch it?") : TEXT("Heard the bang. Broke as well as broken down, are you? This one's on me."),
		Price ? TEXT("Bring it to me  ($40)") : TEXT("Bring it to me  (free)"), TEXT("I'll walk to the garage  (free)"), [this, Game, Shop, Price](int32 Way)
	{
		if (Way == 0)
		{
			// The kerb of the nearest street, on the side where the cat stands
			const FVector P = Cat->Spot();
			const float X = (FMath::Clamp(FMath::RoundToFloat(P.X / BlockX + 2.5f), 0.f, 5.f) - 2.5f) * BlockX, Y = (FMath::Clamp(FMath::RoundToFloat(P.Y / BlockY + 2), 0.f, 4.f) - 2) * BlockY;
			const bool bAlongX = FMath::Abs(P.Y - Y) < FMath::Abs(P.X - X);
			const float Side = bAlongX ? (P.Y < Y ? -1 : 1) : (P.X < X ? -1 : 1);
			const auto Clear = [](float V, float Block, float Shift) { const float Mid = (FMath::FloorToFloat(V / Block + Shift) + .5f - Shift) * Block; return FMath::Clamp(V, Mid - Block / 2 + HalfRoad + 500, Mid + Block / 2 - HalfRoad - 500); }; // Not on a crossing
			const FVector At = bAlongX ? FVector(Clear(P.X, BlockX, 2.5f), Y + Side * Lane, 80) : FVector(X + Side * Lane, Clear(P.Y, BlockY, 2), 80);
			Game->Story->ParkOwnCar(At, bAlongX ? (Side > 0 ? 0 : 180) : (Side > 0 ? -90 : 90));
			Game->Earn(-Price);
			Help = At;
			Game->FadeIn(.8f);
			Game->Pop(TEXT("Wrench left it by the kerb. The keys are in it"));
		}
		else
		{
			Game->Story->ParkOwnCar(Shop, 0);
			Help = Shop;
			Game->Pop(TEXT("Your car is waiting at Wrench's garage. Follow the wrench on the map"));
		}
	});
}

/** Corners of the pavement around a block, in the order (-,-) (+,-) (+,+) (-,+). */
FVector ATown::CornerAt(int32 I, int32 J, int32 C) const
{
	const FVector A = Node(FIntPoint(I, J)), B = Node(FIntPoint(I + 1, J + 1));
	return FVector(C == 1 || C == 2 ? B.X - HalfRoad - 150 : A.X + HalfRoad + 150, C >= 2 ? B.Y - HalfRoad - 150 : A.Y + HalfRoad + 150, 62);
}

bool ATown::GreenFor(bool bAlongX) const
{
	const float T = FMath::Fmod(Clock, 18.f);
	return bAlongX ? T < 7.5f : T > 9 && T < 16.5f;
}

AFolk* ATown::AddFolk(const FString& Species, ESide Side, FVector At, float Yaw, const FString& Title)
{
	// Stand them on whatever is below
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0, 0, 90), At - FVector(0, 0, 400), ECC_WorldStatic))
	{
		At.Z = Hit.ImpactPoint.Z + 48;
	}
	FActorSpawnParameters S;
	S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AFolk* F = GetWorld()->SpawnActor<AFolk>(At, FRotator(0, Yaw, 0), S);
	F->Setup(Species, Side, Title);
	Folk.Add(F);
	return F;
}

ACar* ATown::AddCar(const FString& Kind, FVector At, float Yaw, FLinearColor Paint)
{
	FActorSpawnParameters S;
	S.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACar* C = GetWorld()->SpawnActor<ACar>(At, FRotator(0, Yaw, 0), S);
	C->Setup(Kind, Paint);
	Cars.Add(C);
	return C;
}

int32 ATown::Attackers() const
{
	int32 N = 0;
	for (const AFolk* F : Folk)
	{
		N += IsValid(F) && F->Mind == EMind::Fight && F->IsActing() && !F->IsDown();
	}
	return N;
}

AFolk* ATown::NearestFoe(FVector At, float Range, bool bAny) const
{
	AFolk* Best = nullptr;
	float Least = Range;
	for (AFolk* F : Folk)
	{
		if (!IsValid(F) || F->IsDown() || F->Side == ESide::Friend || (!bAny && !F->IsFoe()))
		{
			continue;
		}
		const float D = FVector::Dist(F->GetActorLocation(), At);
		if (D < Least)
		{
			Least = D;
			Best = F;
		}
	}
	return Best;
}

ACar* ATown::NearestCar(FVector At, float Range) const
{
	ACar* Best = nullptr;
	float Least = Range;
	for (ACar* C : Cars)
	{
		if (!IsValid(C) || C->IsWreck())
		{
			continue;
		}
		// Measure to the side of the car, not to its middle
		const FVector L = C->GetActorTransform().InverseTransformPosition(At);
		const float D = FVector2D(FMath::Max(0.f, FMath::Abs(L.X) - C->Length / 2), FMath::Max(0.f, FMath::Abs(L.Y) - C->Width / 2)).Size();
		if (D < Least && FMath::Abs(L.Z) < 200)
		{
			Least = D;
			Best = C;
		}
	}
	return Best;
}

/** Shortest walk along the pavements and over the crossings. */
TArray<FVector> ATown::FindRoute(FVector A, FVector B) const
{
	constexpr int32 N = 80;
	auto At = [this](int32 K) { return CornerAt(K / 16, K / 4 % 4, K % 4); };
	auto Close = [&](FVector P)
	{
		int32 Best = 0;
		float Least = 1e12f;
		FHitResult Hit;
		for (int32 K = 0; K < N; ++K)
		{
			float D = FVector::Dist2D(At(K), P);
			if (D < 6500 && D < Least)
			{
				const FVector From(P.X, P.Y, 80), To(At(K).X, At(K).Y, 80);
				D += GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_WorldStatic) ? 2500 : 0;
			}
			if (D < Least)
			{
				Least = D;
				Best = K;
			}
		}
		return Best;
	};
	const int32 Start = Close(A), End = Close(B);
	float Cost[N];
	int32 Prev[N];
	bool Done[N];
	for (int32 K = 0; K < N; ++K)
	{
		Cost[K] = 1e12f;
		Prev[K] = -1;
		Done[K] = false;
	}
	Cost[Start] = 0;
	for (;;)
	{
		int32 K = -1;
		for (int32 Q = 0; Q < N; ++Q)
		{
			if (!Done[Q] && Cost[Q] < 1e11f && (K < 0 || Cost[Q] < Cost[K]))
			{
				K = Q;
			}
		}
		if (K < 0 || K == End)
		{
			break;
		}
		Done[K] = true;
		const int32 I = K / 16, J = K / 4 % 4, C = K % 4;
		const bool bRight = C == 1 || C == 2, bFar = C >= 2;
		const int32 NI = I + (bRight ? 1 : -1), NJ = J + (bFar ? 1 : -1);
		const int32 Next[] = { I * 16 + J * 4 + (C + 1) % 4, I * 16 + J * 4 + (C + 3) % 4,
			NI >= 0 && NI < 5 ? NI * 16 + J * 4 + (bFar ? (bRight ? 3 : 2) : (bRight ? 0 : 1)) : -1,
			NJ >= 0 && NJ < 4 ? I * 16 + NJ * 4 + (bRight ? (bFar ? 1 : 2) : (bFar ? 0 : 3)) : -1 };
		for (const int32 Q : Next)
		{
			if (Q >= 0 && !Done[Q])
			{
				const float D = Cost[K] + FVector::Dist2D(At(K), At(Q));
				if (D < Cost[Q])
				{
					Cost[Q] = D;
					Prev[Q] = K;
				}
			}
		}
	}
	TArray<FVector> R;
	for (int32 K = End; K >= 0; K = Prev[K])
	{
		R.Insert(At(K), 0);
	}
	R.Add(B);
	return R;
}

bool ATown::OutOfSight(FVector At, float Near) const
{
	FVector Eye;
	FRotator Look;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->GetPlayerViewPoint(Eye, Look);
	}
	const FVector D = At - Eye;
	if (D.Size2D() < Near)
	{
		return false;
	}
	FHitResult Hit;
	return D.Size2D() > 8500 || (D.GetSafeNormal() | Look.Vector()) < .35f || GetWorld()->LineTraceSingleByChannel(Hit, Eye, At + FVector(0, 0, 60), ECC_WorldStatic);
}

void ATown::Open(APlayerCat* InCat)
{
	Cat = InCat;
	// Parked cars worth stealing
	const FLinearColor Paints[] = { FLinearColor(1, .32f, .2f), FLinearColor(.25f, .8f, .75f), FLinearColor(1, .8f, .3f), FLinearColor(.75f, .5f, .95f), FLinearColor(.9f, .9f, .85f) };
	const TCHAR* Kinds[] = { TEXT("Compact"), TEXT("Van"), TEXT("Compact"), TEXT("Taxi"), TEXT("Compact"), TEXT("Sports") };
	int32 K = 0;
	for (int32 i = 0; i < 5; ++i)
	{
		for (int32 j = 0; j < 4; ++j)
		{
			const FVector A = Node(FIntPoint(i, j));
			ACar* C = AddCar(Kinds[K % 6], A + FVector(1900 + (K * 733) % 2300, Kerb, 5), 0, Paints[K % 5]);
			C->bKeep = true;
			++K;
		}
	}
	for (int32 i = 0; i < WantFolk; ++i)
	{
		SpawnStroller();
	}
	for (int32 i = 0; i < WantCars; ++i)
	{
		SpawnTraffic();
	}
}

void ATown::SpawnStroller()
{
	const bool bFirst = Clock < 1;
	if (!bFirst && FMath::FRand() < .25f && SpawnLounger())
	{
		return;
	}
	for (int32 Try = 0; Try < 8; ++Try)
	{
		const int32 I = FMath::RandHelper(5), J = FMath::RandHelper(4), C = FMath::RandHelper(4);
		const FVector P = FMath::Lerp(CornerAt(I, J, C), CornerAt(I, J, (C + 1) % 4), FMath::FRand());
		const float D = FVector::Dist2D(P, Cat->Spot());
		if (D < 700 || D > 8000 || (!bFirst && !OutOfSight(P, 1600)))
		{
			continue;
		}
		static const TCHAR* Kinds[] = { TEXT("TownCat"), TEXT("TownCat"), TEXT("TownCat"), TEXT("TownCat"), TEXT("Mouse"), TEXT("Dog"), TEXT("Raccoon") };
		const FString Kind = Kinds[FMath::RandHelper(UE_ARRAY_COUNT(Kinds))];
		AFolk* F = AddFolk(Kind, ESide::Civilian, P, FMath::FRandRange(0.f, 360.f));
		static const FLinearColor Coats[] = { FLinearColor(1, 1, 1), FLinearColor(1, .72f, .42f), FLinearColor(.55f, .5f, .5f), FLinearColor(.95f, .85f, .7f), FLinearColor(.75f, .85f, 1), FLinearColor(.65f, .42f, .3f) };
		F->SetTint(Coats[FMath::RandHelper(UE_ARRAY_COUNT(Coats))]);
		F->SetActorScale3D(FVector(FMath::FRandRange(.9f, 1.06f) * (Kind == "Mouse" ? .8f : 1)));
		F->SetMind(EMind::Stroll);
		if (Kind == "TownCat" && FMath::FRand() < .3f) { F->CarryShopping(); }
		return;
	}
}

void ATown::SpawnTraffic()
{
	const bool bFirst = Clock < 1;
	for (int32 Try = 0; Try < 8; ++Try)
	{
		const FIntPoint A(FMath::RandHelper(6), FMath::RandHelper(5));
		const FIntPoint Ways[] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
		const FIntPoint B = A + Ways[FMath::RandHelper(4)];
		if (B.X < 0 || B.X > 5 || B.Y < 0 || B.Y > 4)
		{
			continue;
		}
		const FVector D = (Node(B) - Node(A)).GetSafeNormal2D();
		const FVector P = Node(A) + FVector(-D.Y, D.X, 0) * Lane + D * FMath::FRandRange(HalfRoad + 500, HalfRoad + 2900);
		const float Far = FVector::Dist2D(P, Cat->Spot());
		if (Far < 1200 || Far > 12000 || NearestCar(P, 700) || (!bFirst && !OutOfSight(P, 3000)))
		{
			continue;
		}
		static const TCHAR* Kinds[] = { TEXT("Compact"), TEXT("Taxi"), TEXT("Compact"), TEXT("Van"), TEXT("Taxi"), TEXT("Sports") };
		static const FLinearColor Paints[] = { FLinearColor(1, 1, 1), FLinearColor(.95f, .45f, .35f), FLinearColor(.4f, .8f, .8f), FLinearColor(.95f, .85f, .5f), FLinearColor(.6f, .6f, .9f) };
		const FString Kind = Kinds[FMath::RandHelper(UE_ARRAY_COUNT(Kinds))];
		ACar* C = AddCar(Kind, P + FVector(0, 0, 5), D.Rotation().Yaw, Kind == "Taxi" ? FLinearColor::White : Paints[FMath::RandHelper(UE_ARRAY_COUNT(Paints))]);
		C->StartTraffic(A, B);
		C->Velocity = D * 500;
		return;
	}
}

void ATown::SpawnPolice()
{
	static const int32 WantDogs[] = { 0, 1, 2, 4, 5, 7 }, WantRides[] = { 0, 0, 1, 1, 2, 3 };
	int32 Dogs = 0, Rides = 0;
	for (const AFolk* F : Folk)
	{
		Dogs += IsValid(F) && F->Side == ESide::Police && !F->IsDown() && !F->bKeep;
	}
	for (const ACar* C : Cars)
	{
		Rides += IsValid(C) && C->bCop && !C->IsWreck();
	}
	const int32 P = Paws();
	if (Rides < WantRides[P])
	{
		for (int32 Try = 0; Try < 12; ++Try)
		{
			const FIntPoint A(FMath::RandHelper(6), FMath::RandHelper(5));
			const FVector N = Node(A);
			const float D = FVector::Dist2D(N, Cat->Spot());
			if (D > 3500 && D < 10000 && OutOfSight(N, 3500) && !NearestCar(N, 500))
			{
				ACar* C = AddCar("Police", N + FVector(0, 0, 5), (Cat->Spot() - N).Rotation().Yaw, FLinearColor::White);
				C->bCop = true;
				break;
			}
		}
	}
	if (Dogs < WantDogs[P])
	{
		for (int32 Try = 0; Try < 24; ++Try)
		{
			const FVector N = CornerAt(FMath::RandHelper(5), FMath::RandHelper(4), FMath::RandHelper(4));
			const float D = FVector::Dist2D(N, Cat->Spot());
			if (D > 1300 && D < 5200 && OutOfSight(N, 1300))
			{
				AddFolk("PoliceDog", ESide::Police, N, 0)->SetMind(EMind::Search);
				break;
			}
		}
	}
}

void ATown::Crime(FVector At, float Severity)
{
	if (bNoPolice || !Cat || Cat->IsUnseen())
	{
		return;
	}
	bool bReport = false;
	for (AFolk* F : Folk)
	{
		if (!IsValid(F) || F->IsDown())
		{
			continue;
		}
		const float D = FVector::Dist(F->GetActorLocation(), At);
		if (F->Side == ESide::Police && D < 3000 && F->Sees(Cat, 3000))
		{
			AddHeat(Severity);
			SawPlayer(Cat->Spot());
			return;
		}
		if (F->Side == ESide::Civilian && D < 2200 && (F->Mind == EMind::Stroll || F->Mind == EMind::Stand) && !F->bKeep)
		{
			if (!bReport && D > 220 && F->Sees(Cat, 2200))
			{
				bReport = true;
				F->SetMind(EMind::Report);
				F->Alert = Severity;
				F->Say(TEXT("Hello, police?"), 3);
			}
			else if (D < 900)
			{
				F->Scare(At);
			}
		}
	}
}

void ATown::AddHeat(float P)
{
	if (bNoPolice || !Cat)
	{
		return;
	}
	// The police go easy on a newcomer
	const ANLGame* Game = ANLGame::Get(this);
	const float Most = Game && Game->Save && Game->Save->Mission < 1 && !Game->IsScripted() ? 2 : 5;
	Heat = FMath::Max(Heat, FMath::Min(Most, Heat + P));
	Unseen = 0;
	SeenAt = Cat->Spot();
	PoliceTime = FMath::Min(PoliceTime, .5f);
}

void ATown::ClearHeat(bool bRemovePolice)
{
	Heat = 0;
	Unseen = 0;
	for (AFolk* F : Folk)
	{
		if (IsValid(F) && F->Side == ESide::Police && !F->bKeep && !F->IsDown())
		{
			F->SetMind(EMind::Stroll);
		}
	}
}

void ATown::Noise(FVector At, float Radius, bool bScary)
{
	for (AFolk* F : Folk)
	{
		if (!IsValid(F) || F->IsDown() || FVector::Dist(F->GetActorLocation(), At) > Radius)
		{
			continue;
		}
		if (F->Side == ESide::Civilian && bScary)
		{
			F->Scare(At);
		}
		else if (F->Side == ESide::Guard && F->Mind != EMind::Fight)
		{
			F->Alert = FMath::Min(.9f, F->Alert + .3f);
			F->SetActorRotation(FRotator(0, (At - F->GetActorLocation()).Rotation().Yaw, 0));
			F->Say(TEXT("What was that?"), 1.4f);
		}
	}
}

void ATown::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Cat)
	{
		return;
	}
	Clock += DeltaSeconds;
	TickLife(DeltaSeconds);
	TickHelp(DeltaSeconds);
	Folk.RemoveAll([](const AFolk* F) { return !IsValid(F); });
	Cars.RemoveAll([](const ACar* C) { return !IsValid(C); });

	if (Heat > 0)
	{
		Unseen += DeltaSeconds;
		if (Unseen > 9 + Paws() * 3)
		{
			ClearHeat();
		}
	}
	if (Paws() != LastPaws)
	{
		NLSound::Play(this, Paws() > LastPaws ? "Alert" : "Win", .5f);
		LastPaws = Paws();
	}
	PoliceTime -= DeltaSeconds;
	if (PoliceTime < 0)
	{
		PoliceTime = 1.6f;
		SpawnPolice();
	}

	SpawnTime -= DeltaSeconds;
	if (SpawnTime > 0)
	{
		return;
	}
	SpawnTime = .35f;
	int32 People = 0, Rides = 0;
	const FVector Me = Cat->Spot();
	for (AFolk* F : Folk)
	{
		const float D = FVector::Dist2D(F->GetActorLocation(), Me);
		const bool bOldPolice = F->Side == ESide::Police && Paws() == 0;
		const bool bGone = F->IsDown() ? D > 2500 : D > (bOldPolice ? 2500 : 9500);
		if (!F->bKeep && bGone && OutOfSight(F->GetActorLocation(), 1500))
		{
			F->Destroy();
			continue;
		}
		People += F->Side == ESide::Civilian && !F->bKeep;
	}
	for (ACar* C : Cars)
	{
		const float D = FVector::Dist2D(C->GetActorLocation(), Me);
		const bool bDone = C->bCop && Paws() == 0;
		if (!C->bKeep && !C->bOwned && !C->Driver && (D > 13500 || ((bDone || C->BlockTime > 20 || C->IsWreck()) && D > 2500)) && OutOfSight(C->GetActorLocation(), 2500))
		{
			C->Destroy();
			continue;
		}
		Rides += C->bTraffic;
	}
	if (!bQuiet)
	{
		if (People < WantFolk)
		{
			SpawnStroller();
		}
		if (Rides < WantCars)
		{
			SpawnTraffic();
		}
	}
}

// ------------------------------------------------------------- thrown things

AShot::AShot()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>("Mesh");
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AShot* AShot::Fire(AActor* InBy, const FString& InKind, FVector From, FVector InVelocity)
{
	AShot* S = InBy->GetWorld()->SpawnActor<AShot>(From, FRotator::ZeroRotator);
	S->By = InBy;
	S->Kind = InKind;
	S->Velocity = InVelocity;
	if (InKind == "Yarn")
	{
		S->Mesh->SetStaticMesh(ACity::Kit("Yarn"));
		S->Mesh->SetWorldScale3D(FVector(1.1f));
	}
	else
	{
		S->Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		S->Mesh->SetWorldScale3D(FVector(InKind == "Hairball" ? .24f : InKind == "Ball" ? .13f : .09f));
		UMaterialInstanceDynamic* M = S->Mesh->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
		M->SetVectorParameterValue("Color", InKind == "Hairball" ? FLinearColor(.18f, .09f, .04f) : InKind == "Ball" ? FLinearColor(.55f, .9f, .05f) : FLinearColor(.3f, .3f, .32f));
	}
	NLSound::At(InBy, InKind == "Hairball" ? "Hairball" : "Shot", From, .7f, InKind == "Ball" ? .8f : 1);
	return S;
}

void AShot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	Velocity.Z -= 980 * DeltaSeconds;
	AddActorWorldRotation(FRotator(-600 * DeltaSeconds, 0, 200 * DeltaSeconds));
	const FVector A = GetActorLocation(), B = A + Velocity * DeltaSeconds;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Shot), false, this);
	Q.AddIgnoredActor(By);
	if (const APlayerCat* Cat = Cast<APlayerCat>(By); Cat && Cat->Car)
	{
		Q.AddIgnoredActor(Cat->Car);
	}
	const bool bHit = GetWorld()->SweepSingleByChannel(Hit, A, B, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Kind == "Hairball" ? 22 : 13), Q);
	SetActorLocation(bHit ? Hit.Location : B);
	if (Kind == "Yarn")
	{
		if (bHit)
		{
			Velocity = Velocity.MirrorByVector(Hit.ImpactNormal) * .42f;
		}
		if (Age > 1.5f)
		{
			Burst();
		}
		return;
	}
	if (bHit)
	{
		const FVector Push = Velocity.GetSafeNormal2D();
		if (APlayerCat* Cat = Cast<APlayerCat>(Hit.GetActor()))
		{
			Cat->Hurt(6, Push * 160 + FVector(0, 0, 120), By);
		}
		else if (AFolk* F = Cast<AFolk>(Hit.GetActor()))
		{
			if (Cast<APlayerCat>(By))
			{
				F->Hurt(Kind == "Hairball" ? 34 : HasUpgrade(TEXT("Band")) ? 19.6f : 14, Push * (Kind == "Hairball" ? 620 : 240) + FVector(0, 0, 200), By);
			}
		}
		else if (AProp* P = Cast<AProp>(Hit.GetActor()))
		{
			const int32 Cost = P->Hit(Push * 380 + FVector(0, 0, 160), Kind == "Hairball" ? 30 : 12);
			if (APlayerCat* C = Cast<APlayerCat>(By))
			{
				C->Bill(Cost);
				C->ShotBreaks += Cost > 0;
			}
		}
		else if (ACar* C = Cast<ACar>(Hit.GetActor()); C && C->Driver)
		{
			C->Bash(4);
		}
		NLSound::At(this, "Click", GetActorLocation(), .8f);
		ACity::Get(this)->Puff(GetActorLocation(), Kind == "Hairball" ? FLinearColor(.2f, .1f, .05f) : FLinearColor(.7f, .7f, .7f), .4f);
		Destroy();
	}
	else if (Age > 6)
	{
		Destroy();
	}
}

/** A yarn bomb. More yarn than you would think. */
bool AShot::HasUpgrade(const TCHAR* Name) const
{
	const UNLSave* Save = Cast<APlayerCat>(By) ? ANLGame::Get(this)->Save.Get() : nullptr;
	return Save && Save->Upgrades.Contains(Name);
}

void AShot::Burst()
{
	const FVector P = GetActorLocation();
	const float Reach = HasUpgrade(TEXT("Fuse")) ? 728 : 520;
	APlayerCat* Cat = Cast<APlayerCat>(By);
	TArray<FOverlapResult> Found;
	GetWorld()->OverlapMultiByObjectType(Found, P, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllDynamicObjects), FCollisionShape::MakeSphere(Reach));
	TSet<AActor*> Done;
	for (const FOverlapResult& R : Found)
	{
		AActor* A = R.GetActor();
		if (!A || Done.Contains(A))
		{
			continue;
		}
		Done.Add(A);
		const FVector D = (A->GetActorLocation() - P).GetSafeNormal() + FVector(0, 0, .6f);
		const float K = 1 - .6f * FMath::Clamp(FVector::Dist(A->GetActorLocation(), P) / Reach, 0.f, 1.f);
		if (AFolk* F = Cast<AFolk>(A))
		{
			F->Hurt(62 * K, D * 900 * K, By, true);
		}
		else if (AProp* Prop = Cast<AProp>(A))
		{
			const int32 Cost = Prop->Hit(D * 1100 * K, 60 * K);
			if (Cat)
			{
				Cat->Bill(Cost);
			}
		}
		else if (ACar* C = Cast<ACar>(A))
		{
			C->Bash(55 * K);
			C->Velocity += D.GetSafeNormal2D() * 700 * K;
		}
		else if (APlayerCat* Me = Cast<APlayerCat>(A))
		{
			Me->Hurt(14 * K, D * 520 * K, this);
		}
	}
	ACity* City = ACity::Get(this);
	const FLinearColor Colours[] = { FLinearColor(1, .25f, .15f), FLinearColor(1, .7f, .15f), FLinearColor(.95f, .92f, .85f), FLinearColor(.2f, .75f, .7f) };
	for (int32 i = 0; i < 26; ++i)
	{
		City->Puff(P + FMath::VRand() * 90, Colours[i % 4], FMath::FRandRange(1.f, 2.4f), FMath::VRand() * 620 + FVector(0, 0, 200));
	}
	NLSound::At(this, "Boom", P, 1);
	if (Cat)
	{
		Cat->Shake(FMath::Clamp(1.4f - FVector::Dist(P, Cat->Spot()) / 1500, 0.f, 1.f));
		Cat->LastBlast = P;
		Cat->BlastTime = GetWorld()->GetTimeSeconds();
	}
	ATown* Town = ATown::Get(this);
	Town->Crime(P, 1);
	Town->Noise(P, 3200, true);
	Destroy();
}
