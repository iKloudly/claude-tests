// The Crown Sardine: six missions, their scenes and the people in them.
#include "Story.h"
#include "Animal.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Camera/CameraActor.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraComponent.h"
#include "Cats.h"
#include "City.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "NLSound.h"
#include "Town.h"

namespace
{
	constexpr int32 Gang = int32(ESide::Gang), Guard = int32(ESide::Guard), Friend = int32(ESide::Friend);
}

ANLStory::ANLStory()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void ANLStory::Setup(ANLGame* InGame)
{
	Game = InGame;
	Column = GetWorld()->SpawnActor<AActor>();
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(Column);
	Column->SetRootComponent(M);
	M->SetMobility(EComponentMobility::Movable);
	M->SetStaticMesh(ACity::Kit("Marker"));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->RegisterComponent();
	Write();
}

FVector ANLStory::Inside(const FString& Place, float In, float Side) const
{
	const FPlace P = Game->City->Place(Place);
	const FRotator R(0, P.Yaw, 0);
	return P.Pos - R.Vector() * (160 + In) + R.RotateVector(FVector::RightVector) * Side + FVector(0, 0, 60);
}

FVector ANLStory::RoofOf(const FString& Place, float In, float Side) const
{
	FVector P = Inside(Place, In, Side);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 6000), P, ECC_WorldStatic))
	{
		P.Z = Hit.ImpactPoint.Z + 50;
	}
	return P;
}

// ------------------------------------------------------------- cast

AFolk* ANLStory::Cast(const FString& Name) const
{
	const TObjectPtr<AFolk>* F = People.Find(Name);
	return F && IsValid(*F) ? F->Get() : nullptr;
}

AFolk* ANLStory::Actor(const FString& Name, const FString& Species, int32 Side, FVector Where, float Yaw, FLinearColor Tint)
{
	Leave(Name);
	AFolk* F = Game->Town->AddFolk(Species, ESide(Side), Where, Yaw, Name);
	F->bKeep = true;
	F->SetTint(Tint);
	People.Add(Name, F);
	return F;
}

void ANLStory::Leave(const FString& Name)
{
	if (AFolk* F = Cast(Name))
	{
		F->Destroy();
	}
	People.Remove(Name);
}

AFolk* ANLStory::Foe(const FString& Species, int32 Side, FVector Where, float Yaw, const FString& Name)
{
	AFolk* F = Game->Town->AddFolk(Species, ESide(Side), Where, Yaw, Name);
	F->bKeep = true;
	Foes.Add(F);
	return F;
}

int32 ANLStory::Standing() const
{
	int32 N = 0;
	for (const AFolk* F : Foes)
	{
		N += IsValid(F) && !F->IsDown();
	}
	return N;
}

void ANLStory::ClearFoes()
{
	for (AFolk* F : Foes)
	{
		if (IsValid(F))
		{
			F->bKeep = false;
			if (!F->IsDown())
			{
				F->Destroy();
			}
		}
	}
	Foes.Reset();
}

void ANLStory::ClearStreet(FVector Where, float Radius)
{
	for (ACar* C : Game->Town->Cars)
	{
		if (IsValid(C) && C->bTraffic && !C->Driver && FVector::Dist2D(C->GetActorLocation(), Where) < Radius)
		{
			C->Destroy();
		}
	}
}

void ANLStory::Item(const FString& Kit, FVector Where, float Scale)
{
	DropItem();
	Prize = GetWorld()->SpawnActor<AActor>();
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(Prize);
	Prize->SetRootComponent(M);
	M->SetMobility(EComponentMobility::Movable);
	M->SetStaticMesh(ACity::Kit(Kit));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->RegisterComponent();
	M->SetWorldScale3D(FVector(Scale));
	Prize->SetActorLocation(Where);
}

void ANLStory::DropItem()
{
	if (Prize)
	{
		Prize->Destroy();
		Prize = nullptr;
	}
}

void ANLStory::OpenVault(bool bOpen)
{
	VaultWant = bOpen ? 1 : 0;
	if (!bOpen)
	{
		VaultSwing = 0;
		Game->City->SwingVault(0);
	}
}

void ANLStory::ParkOwnCar(FVector Where, float Yaw)
{
	if (IsValid(Ride) && !Ride->Driver)
	{
		Ride->Destroy();
		Ride = nullptr;
	}
	if (!IsValid(Ride))
	{
		ClearStreet(Where, 700);
		Ride = Game->Town->AddCar("Muscle", Where, Yaw, FLinearColor(1, .16f, .10f));
	}
	Ride->bKeep = Ride->bOwned = true;
}

// ------------------------------------------------------------- kinds of step

FStep ANLStory::Talk(const TArray<FLine>& L, TFunction<void()> First)
{
	FStep S;
	S.Begin = [this, L, First] { if (First) { First(); } Scene(L); };
	S.Done = [this] { return !InScene(); };
	S.Cheat = [this] { SkipScene(); };
	return S;
}

FStep ANLStory::Go(const FString& Goal, TFunction<FVector()> Where, float Reach, TFunction<void()> First)
{
	FStep S;
	S.Goal = Goal;
	S.Begin = First;
	S.Where = Where;
	S.Reach = Reach;
	S.Done = [this, Where, Reach]
	{
		const FVector D = Where() - Game->Cat->Spot();
		return D.Size2D() < Reach && FMath::Abs(D.Z) < 260;
	};
	S.Cheat = [this, Where]
	{
		if (Game->Cat->Car)
		{
			Game->Cat->Car->SetActorLocation(Where() + FVector(0, 0, 60));
		}
		else
		{
			Game->Cat->Place(Where() + FVector(0, 0, 10), 0);
		}
	};
	return S;
}

FStep ANLStory::Take(const FString& Goal, const FString& Kit, TFunction<FVector()> Where, const FString& Prompt, float Scale, TFunction<void()> Then)
{
	FStep S;
	S.Goal = Goal;
	S.Where = Where;
	S.Prompt = Prompt;
	S.Hold = .35f;
	S.Reach = 190;
	S.Begin = [this, Kit, Where, Scale] { bTaken = false; if (!Kit.IsEmpty()) { Item(Kit, Where() + FVector(0, 0, -5), Scale); } };
	S.Done = [this, Then]
	{
		if (!bTaken)
		{
			return false;
		}
		DropItem();
		NLSound::Play(this, "Fish", .7f);
		if (Then)
		{
			Then();
		}
		return true;
	};
	S.Cheat = [this, Where] { Game->Cat->Place(Where() + FVector(60, 0, 10), 0); bTaken = true; };
	return S;
}

FStep ANLStory::Fight(const FString& Goal, TFunction<void()> First)
{
	FStep S;
	S.Goal = Goal;
	S.Begin = First;
	S.Done = [this] { return Standing() == 0; };
	S.Where = [this]
	{
		const FVector P = Game->Cat->Spot();
		FVector Best = P;
		float Least = 1e12f;
		for (const AFolk* F : Foes)
		{
			if (IsValid(F) && !F->IsDown() && FVector::DistSquared(F->GetActorLocation(), P) < Least)
			{
				Least = FVector::DistSquared(F->GetActorLocation(), P);
				Best = F->GetActorLocation();
			}
		}
		return Best;
	};
	S.Cheat = [this]
	{
		const TArray<TObjectPtr<AFolk>> All = Foes;
		for (AFolk* F : All)
		{
			if (IsValid(F) && !F->IsDown())
			{
				F->Hurt(30, FVector::ZeroVector, Game->Cat, true);
			}
		}
	};
	S.Again = [this]
	{
		for (AFolk* F : Foes)
		{
			if (IsValid(F) && !F->IsDown())
			{
				F->Health = F->MaxHealth;
				F->SetActorLocation(F->Post);
				F->SetMind(F->Beat.Num() ? EMind::Patrol : EMind::Stand);
				F->Alert = 0;
			}
		}
	};
	return S;
}

FStep ANLStory::Shake(const FString& Goal, float Paws)
{
	FStep S;
	S.Goal = Goal;
	S.Begin = [this, Paws] { Game->Town->Heat = FMath::Max(Game->Town->Heat, Paws); Game->Town->AddHeat(.01f); };
	S.Done = [this] { return Game->Town->Paws() == 0; };
	S.Cheat = [this] { Game->Town->ClearHeat(); };
	S.Again = [this] {}; // Getting caught settles the matter
	return S;
}

// ------------------------------------------------------------- the script

void ANLStory::Write()
{
	const FVector Home = Game->City->Place("Home").Pos, Market = Game->City->Place("Market").Pos, Pier = Game->City->Place("Pier").Pos;
	const FVector Bank = Game->City->Place("Bank").Pos, Park = Game->City->Place("Park").Pos, Garage = Game->City->Place("Garage").Pos;
	const FVector Vault = Game->City->Place("Vault").Pos, Arcade = Game->City->Place("Arcade").Pos;
	auto Fixed = [](FVector P) { return [P] { return P; }; };
	auto Near = [this](const TCHAR* Who) { return [this, Who = FString(Who)] { const AFolk* F = Cast(Who); return F ? F->GetActorLocation() : FVector::ZeroVector; }; };

	// ---------------------------------------------------------------- 1
	{
		FMission M{ TEXT("Landing On Your Feet"), TEXT("Every stray needs an address."), FString(), Pier + FVector(0, 0, 60), 100 };
		M.Steps.Add(Talk({
			{ "", TEXT("Port Clawdia. Forty thousand cats, one good fishmonger, and a mayoral race with a single bulldog in it."), FVector(-17500, 15500, 5200), FVector(1000, 1500, 0) },
			{ "", TEXT("This is the Litterbox. The last quarter of the city nobody has managed to buy."), FVector(-11000, -2600, 1700), FVector(3000, 1200, 700) },
			{ "", TEXT("And this, at ten to five on a Tuesday, is somebody falling off a fish truck."), Pier + FVector(520, -760, 190), Pier + FVector(0, 0, 60) },
			{ "You", TEXT("Meow.  (Ow.)") } },
			[this, Pier] { Game->City->SetHour(16.8f); Game->Cat->Place(Pier + FVector(0, 0, 60), -90); Actor("Olive", "TownCat", Friend, Game->City->Place("Home").Pos + FVector(-180, 60, 60), 90, FLinearColor(.80f, .72f, .95f)); }));
		M.Steps.Add(Go(TEXT("Follow the smell of stew to Olive's Rooms. Hold Shift to sprint"), Near(TEXT("Olive")), 330));
		M.Steps.Add(Talk({
			{ "Olive", TEXT("You're late.") },
			{ "You", TEXT("Meow?  (For what?)") },
			{ "Olive", TEXT("For the room. Second floor, no smoking, no dogs, no jazz after midnight. You have a face like unpaid rent, so we'll start you on chores.") },
			{ "Olive", TEXT("My knitting's on the roof. The wind took it. The wind, or my temper.") },
			{ "Olive", TEXT("Jump at a wall and keep pushing. You're a cat. It'll come back to you.") } }));
		M.Steps.Add(Take(TEXT("Climb to Olive's roof and fetch her knitting. Jump at a wall and hold forward"), "Yarn", [this] { return RoofOf("Home", 420, 150); }, TEXT("Take the knitting"), 1.5f));
		M.Steps.Add(Talk({
			{ "", TEXT("A loudspeaker crackles somewhere below."), FVector(-10400, -2600, 1500), Market + FVector(0, 0, 100) },
			{ "Barks", TEXT("CITIZENS OF THE LITTERBOX! It is I, Alderman Barks! Monday's demolition is a GIFT! You're WELCOME!") },
			{ "You", TEXT("Meow.  (Oh, I don't like him at all.)") },
			{ "Olive", TEXT("He's put his campaign junk all over my market! If some of it were to break, dear, I would hear nothing. I'm very old.") } },
			[this, Market] { Actor("Barks", "Bulldog", Friend, Market + FVector(0, 550, 60), 145)->SetActorScale3D(FVector(1.3f)); }));
		{
			FStep S;
			S.Goal = TEXT("Wreck Barks's campaign goods in the market");
			S.Where = Fixed(Market);
			S.Begin = [this] { Leave("Barks"); Count = Game->Cat->Broken; };
			S.Need = 6;
			S.Got = [this] { return Game->Cat->Broken - Count; };
			S.Done = [this] { return Game->Cat->Broken - Count >= 6; };
			S.Cheat = [this, Market] { Game->Cat->Place(Market + FVector(0, 0, 60), 0); Game->Cat->Bill(45); };
			M.Steps.Add(S);
		}
		M.Steps.Add(Go(TEXT("Go back to Olive"), Near(TEXT("Olive")), 330));
		M.Steps.Add(Talk({
			{ "Olive", TEXT("Six items. I didn't hear a single one, and I counted.") },
			{ "Olive", TEXT("Listen. The alley has a deed. My grandmother hid it in the one thing no dog would ever look at twice: the Crown Sardine. Solid gold. Terribly ugly.") },
			{ "Olive", TEXT("Last night somebody took it. No deed, no alley. By Monday we're a car park.") },
			{ "You", TEXT("Meow.  (Is the stew still on?)") },
			{ "Olive", TEXT("Eat. Sleep. Then go and see Mabel at the Milk Bar. She hears everything, and she has dogs in.") } }));
		Missions.Add(M);
	}
	// ---------------------------------------------------------------- 2
	{
		FMission M{ TEXT("Dog Day Afternoon"), TEXT("Protection from what? From us."), TEXT("Mabel"), FVector::ZeroVector, 200 };
		M.Steps.Add(Talk({
			{ "Mabel", TEXT("You're Olive's new one. Sit. Not there, that stool's emotional.") },
			{ "Mabel", TEXT("Barks's boys are in the market collecting 'protection'. Last week they protected my window.") },
			{ "You", TEXT("Meow.  (How many?)") },
			{ "Mabel", TEXT("Three. Then more, once those three start crying. Claw, claw, slam. And when one winds up to hit you, dodge. Don't be proud.") } }));
		M.Steps.Add(Go(TEXT("Find the dogs in the market"), Fixed(Market + FVector(0, 0, 60)), 900, [this, Market]
		{
			Foe("Dog", Gang, Market + FVector(150, 100, 60), 180)->SetTint(FLinearColor(1, .85f, .7f));
			Foe("Dog", Gang, Market + FVector(-120, 260, 60), 150)->SetTint(FLinearColor(.7f, .6f, .55f));
			Foe("Dog", Gang, Market + FVector(60, -260, 60), 200);
		}));
		M.Steps.Add(Fight(TEXT("Teach the dogs some manners. Left click to claw, C to dodge"), [this]
		{
			for (AFolk* F : Foes) { if (IsValid(F)) { F->SetMind(EMind::Fight); F->Say(TEXT("Closed for business, kitty!")); } }
		}));
		M.Steps.Add(Talk({
			{ "Knuckles", TEXT("OI! Which one of you is losing to a CAT?") },
			{ "You", TEXT("Meow.  (All of them. It's been lovely.)") } },
			[this, Market] { Foe("Bulldog", Gang, Market + FVector(-900, 0, 60), 0, TEXT("Knuckles")); People.Add("Knuckles", Foes.Last()); Foes.Last()->MaxHealth = Foes.Last()->Health = 120; Foes.Last()->Power = 12; }));
		M.Steps.Add(Fight(TEXT("Beat Knuckles"), [this, Market]
		{
			Foe("Dog", Gang, Market + FVector(-1000, 250, 60), 0);
			Foe("Dog", Gang, Market + FVector(-1000, -250, 60), 0);
			for (AFolk* F : Foes) { if (IsValid(F) && !F->IsDown()) { F->SetMind(EMind::Fight); } }
		}));
		M.Steps.Add(Talk({
			{ "Knuckles", TEXT("All right! All right! The fish is at the bank! First Fidelity Fur! Boss put it in the big vault, deed and everything!") },
			{ "You", TEXT("Meow.  (See? Talking. It's so easy.)") },
			{ "Knuckles", TEXT("Take my slingshot. I don't want it. It's full of memories.") } },
			[this] { if (AFolk* K = Cast("Knuckles")) { K->SetMind(EMind::Stand); K->Side = ESide::Friend; K->Health = 1; K->Act("Sit", 1, 30); } }));
		{
			FStep S;
			S.Goal = TEXT("Hold right click to aim the slingshot, then fire. Break the vases from a distance");
			const FVector Row(Market.X, Market.Y + 550, 15); // An open aisle between the stalls
			S.Where = Fixed(Row);
			S.Begin = [this, Row] { for (int32 i = 0; i < 6; ++i) { Game->City->AddProp("Vase", FTransform(Row + FVector((i - 2.5f) * 90, 0, 0))); } Leave("Knuckles"); ClearFoes(); Game->Cat->bHas[0] = true; Game->Cat->Gadget = 0; Game->Cat->Ammo[0] = 40; Count = Game->Cat->ShotBreaks; Game->Pop(TEXT("Slingshot")); };
			S.Need = 3;
			S.Got = [this] { return Game->Cat->ShotBreaks - Count; };
			S.Done = [this] { if (Game->Cat->Ammo[0] < 3) { Game->Cat->Ammo[0] = 20; } return Game->Cat->ShotBreaks - Count >= 3; };
			S.Cheat = [this] { ++Game->Cat->ShotBreaks; };
			M.Steps.Add(S);
		}
		M.Steps.Add(Go(TEXT("Tell Mabel"), Near(TEXT("Mabel")), 260));
		M.Steps.Add(Talk({
			{ "Mabel", TEXT("First Fidelity Fur? Then you'll want wheels, brains and a very stupid plan.") },
			{ "Mabel", TEXT("Wrench has the garage up the road. He'll do for the wheels. The plan you seem to have covered.") },
			{ "Mabel", TEXT("Anything you need for that slingshot, I sell it. Don't ask why a milk bar sells it.") } }));
		Missions.Add(M);
	}
	// ---------------------------------------------------------------- 3
	{
		FMission M{ TEXT("Hot Wheels"), TEXT("Finders, keepers. Drivers, leavers."), TEXT("Wrench"), FVector::ZeroVector, 300 };
		const FVector Prized(-1600, 10005, 5);
		auto Get = [this, Prized]
		{
			if (!IsValid(Ride) || Ride->IsWreck())
			{
				ClearStreet(Prized, 900);
				Ride = Game->Town->AddCar("Muscle", Prized, 180, FLinearColor(1, .16f, .10f));
				Ride->bKeep = true;
			}
		};
		M.Steps.Add(Talk({
			{ "Wrench", TEXT("Mabel rang. Said you need a car that outruns the law. I said, define 'need'. She hung up.") },
			{ "Wrench", TEXT("There's a red one parked on Neon Strip. Open top, big engine. Belongs to Barks's accountant. Belonged.") },
			{ "You", TEXT("Meow.  (Does it have an alarm?)") },
			{ "Wrench", TEXT("It does. That's how you'll know it's the right one.") } }));
		{
			FStep S;
			S.Goal = TEXT("Steal the red car on Neon Strip");
			S.Begin = Get;
			S.Again = Get;
			S.Where = [this, Prized] { return IsValid(Ride) ? Ride->GetActorLocation() : Prized; };
			S.Done = [this, Get] { Get(); return Game->Cat->Car && Game->Cat->Car == Ride; };
			S.Cheat = [this] { Game->Cat->Place(Ride->DoorSpot(), 0); Game->Cat->EnterCar(Ride); };
			M.Steps.Add(S);
		}
		M.Steps.Add(Shake(TEXT("Lose the police. Get out of sight and stay there"), 2));
		{
			FStep S;
			S.Goal = TEXT("Drive the red car to Wrench's garage");
			const FVector Drop = Garage + FVector(0, 400, 0);
			S.Where = [this, Drop] { return !IsValid(Ride) || Game->Cat->Car == Ride ? Drop : Ride->GetActorLocation(); };
			S.Reach = 520;
			S.Begin = Get;
			S.Again = Get;
			S.Done = [this, Drop, Get] { Get(); return Game->Cat->Car == Ride && FVector::Dist2D(Ride->GetActorLocation(), Drop) < 520 && Ride->Velocity.Size() < 260; };
			S.Cheat = [this, Drop] { Game->Cat->EnterCar(Ride, false); Ride->Velocity = FVector::ZeroVector; Ride->SetActorLocation(Drop + FVector(0, 0, 60)); };
			M.Steps.Add(S);
		}
		M.Steps.Add(Talk({
			{ "Wrench", TEXT("Oh, she's beautiful. You've scratched her. She's still beautiful.") },
			{ "Wrench", TEXT("New plates, new paint, same paint. She's yours. I'll keep her outside Olive's, and nobody will notice, because nobody around here ever saw anything.") },
			{ "Wrench", TEXT("Now, brains. There's a mouse lives behind the arcade. Goes by Bit. Don't chase him, he hates it.") } },
			[this] { Game->Cat->LeaveCar(); if (IsValid(Ride)) { Ride->bOwned = true; } Game->Save->bOwnsCar = true; if (AFolk* W = Cast("Wrench")) { W->SetActorLocation(Game->City->Place("Garage").Pos + FVector(0, 60, 60)); W->Post = W->GetActorLocation(); } }));
		Missions.Add(M);
	}
	// ---------------------------------------------------------------- 4
	{
		FMission M{ TEXT("Quiet Paws"), TEXT("Nobody suspects the cardboard box."), TEXT("Bit"), FVector::ZeroVector, 350 };
		M.Steps.Add(Talk({
			{ "Bit", TEXT("Don't chase me. Okay. Hi. The vault has a keycard, and there is exactly one, and Barks wears it to parties.") },
			{ "Bit", TEXT("Tonight he's throwing himself a fundraiser in Fountain Park. He'll put his jacket down. He always puts his jacket down.") },
			{ "You", TEXT("Meow.  (And the guards?)") },
			{ "Bit", TEXT("Five. Hold Ctrl to sneak. Come up behind one and claw, and he'll have a lovely nap. Or find a cardboard box and get in it. I'm not joking. They never check.") } }));
		M.Steps.Add(Go(TEXT("Go to Fountain Park"), Fixed(Park + FVector(-1500, 900, 60)), 1100, [this, Park]
		{
			Game->City->SetHour(21.2f);
			Game->FadeIn(1);
			bSpotted = false;
			const FVector C = FVector(0, 2600, 60);
			const TArray<TArray<FVector>> Beats = {
				{ C + FVector(-900, -900, 0), C + FVector(900, -900, 0) }, { C + FVector(1500, -700, 0), C + FVector(1500, 900, 0) },
				{ C + FVector(900, 950, 0), C + FVector(-900, 950, 0) }, { C + FVector(-1500, 800, 0), C + FVector(-1500, -800, 0) }, { C + FVector(420, 420, 0), C + FVector(420, -420, 0), C + FVector(-420, -420, 0), C + FVector(-420, 420, 0) } };
			for (const TArray<FVector>& B : Beats)
			{
				AFolk* F = Foe("Dog", Guard, B[0], 0);
				F->SetTint(FLinearColor(.45f, .5f, .7f));
				F->Beat = B;
				F->SetMind(EMind::Patrol);
			}
			Game->Town->AddFolk("Bulldog", ESide::Friend, C + FVector(-60, -780, 0), 90, TEXT("Barks"))->bKeep = true;
			People.Add("Barks", Game->Town->Folk.Last());
			Cast("Barks")->BaseMove = "Dance";
		}));
		M.Steps.Add(Take(TEXT("Steal the keycard from Barks's jacket by the fountain. Stay out of sight"), "Goldbar", Fixed(FVector(0, 2600 + 395, 75)), TEXT("Take the keycard"), 1.3f));
		{
			FStep S = Go(TEXT("Slip out of the park"), Near(TEXT("Bit")), 1e9f);
			S.Done = [this] { return FVector::Dist2D(Game->Cat->Spot(), FVector(0, 2600, 0)) > 3300; };
			S.Cheat = [this] { Game->Cat->Place(Game->City->Place("Arcade").Pos + FVector(0, 100, 60), 90); };
			M.Steps.Add(S);
		}
		M.Steps.Add(Go(TEXT("Bring the keycard to Bit"), Near(TEXT("Bit")), 260, [this] { Leave("Barks"); }));
		M.Steps.Add(Talk({
			{ "Bit", TEXT("You got it. You actually got it. I had forty minutes booked for being disappointed.") },
			{ "Bit", TEXT("I need to see the roof wiring. Tallest building in town, cat. Rocco's been watching it for years. He'll be on top of the Milk Bar, being mysterious.") },
			{ "You", TEXT("Meow.  (Can we trust him?)") },
			{ "Bit", TEXT("Oh, no. No, no.") } },
			[this] { ClearFoes(); if (!bSpotted) { Game->Earn(150); Game->Pop(TEXT("Never seen: $150 bonus")); } }));
		Missions.Add(M);
	}
	// ---------------------------------------------------------------- 5
	{
		FMission M{ TEXT("Casing the Joint"), TEXT("Look, don't touch. Then touch."), TEXT("Rocco"), FVector::ZeroVector, 250 };
		M.Steps.Add(Talk({
			{ "Rocco", TEXT("So you're the stray. I pictured somebody taller.") },
			{ "Rocco", TEXT("I've wanted to rob that bank since I was a kitten. Olive never let me. She says I lack 'follow-through'.") },
			{ "You", TEXT("Meow.  (You know Olive?)") },
			{ "Rocco", TEXT("Everybody owes Olive. Me more than most. Climb the tower, photograph the wiring, and don't look down. Or do. It's a good view.") } }));
		M.Steps.Add(Go(TEXT("Climb First Fidelity Fur to the very top. Rest on the ledges"), [this] { return RoofOf("Bank", 1640, 160) - FVector(0, 0, 60); }, 420));
		{
			FStep S = Take(TEXT("Photograph the wiring. Hold E"), "", [this] { return RoofOf("Bank", 1640, 160) - FVector(0, 0, 60); }, TEXT("Photograph the wiring"));
			S.Hold = 1.6f;
			S.Reach = 480;
			M.Steps.Add(S);
		}
		M.Steps.Add(Go(TEXT("Take the photo back to Olive's. You land on your feet, so jump"), Near(TEXT("Olive")), 280, [this]
		{
			Actor("Rocco", "Rocco", Friend, Inside("Home", 380, -260), 40);
			Actor("Bit", "Mouse", Friend, Inside("Home", 760, 270), 120);
			NLSound::Play(this, "Click", 1);
		}));
		M.Steps.Add(Talk({
			{ "Bit", TEXT("Two ways in. Quiet: you walk in with the card, slip past the guards and crack the inner lock yourself. Nobody knows until breakfast.") },
			{ "Rocco", TEXT("Or loud. You knock everyone down and I give you a ball of yarn with some feelings packed into it.") },
			{ "Olive", TEXT("Whichever keeps you alive, dear. I've already changed the sheets.") } },
			[this] { Game->Cat->LeaveCar(); Game->Cat->Place(Inside("Home", 520, 120) + FVector(230, 0, 10), 180); })); // Clear of the table
		{
			FStep S;
			S.Goal = TEXT("Choose the plan");
			S.Begin = [this]
			{
				Count = 0;
				Game->Choose(TEXT("How do we do this?"), TEXT("You can't change your mind once the job starts."), TEXT("Quiet.  Sneak in and crack the lock"), TEXT("Loud.  Yarn bombs and bad manners"),
					[this](int32 A) { Game->Save->bLoud = A == 1; Count = 1; });
			};
			S.Done = [this] { return Count == 1; };
			S.Cheat = [this] { if (Game->Screen == EScreen::Choice) { Game->Items[Game->Save->bLoud ? 1 : 0].Act(); } };
			M.Steps.Add(S);
		}
		M.Steps.Add(Talk({
			{ "Olive", TEXT("Then it's settled. Tonight. And bring back my fish.") },
			{ "Rocco", TEXT("Funny thing, that deed. Read it before you hand it over, stray. Just a thought.") },
			{ "Olive", TEXT("Rocco. Hush.") } },
			[this] { if (Game->Save->bLoud) { Game->Cat->bHas[2] = true; Game->Cat->Ammo[2] = FMath::Max(Game->Cat->Ammo[2], 4); Game->Pop(TEXT("Yarn bombs")); } else { Game->Cat->bHas[3] = true; Game->Pop(TEXT("Laser pointer")); } }));
		Missions.Add(M);
	}
	// ---------------------------------------------------------------- 6
	{
		FMission M{ TEXT("Withdrawal Symptoms"), TEXT("You can't take it with you. Take it with you."), TEXT("Olive"), FVector::ZeroVector, 1000 };
		M.Steps.Add(Talk({
			{ "Olive", TEXT("Wrench has the car round the front of the bank. Bit's in the wires. I've made sandwiches.") },
			{ "You", TEXT("Meow.  (Fish?)") },
			{ "Olive", TEXT("Fish. Come home, dear.") } }));
		M.Steps.Add(Go(TEXT("Go to First Fidelity Fur"), Fixed(Bank + FVector(0, 350, 60)), 520, [this, Bank]
		{
			Game->City->SetHour(23);
			Game->FadeIn(1);
			OpenVault(false);
			bSpotted = false;
			Pins = 0;
			ParkOwnCar(Bank + FVector(0, 1005, 0), 180);
			const FVector L(6000, 0, 195);
			const TArray<TArray<FVector>> Beats = { { L + FVector(-850, -2450, 0), L + FVector(850, -2450, 0) }, { L + FVector(700, -3480, 0), L + FVector(-700, -3480, 0) },
				{ L + FVector(150, -2500, 0), L + FVector(150, -3350, 0) }, { L + FVector(-1080, -3300, 0), L + FVector(-1080, -2300, 0) } };
			for (const TArray<FVector>& B : Beats)
			{
				AFolk* F = Foe("Dog", Guard, B[0], 0);
				F->SetTint(FLinearColor(.45f, .5f, .7f));
				F->Beat = B;
				F->SetMind(EMind::Patrol);
			}
			Game->Town->bNoPolice = true;
		}));
		M.Steps.Add(Talk({
			{ "Bit", TEXT("I'm in your ear. Don't look for me. The card's opened the front door. Everything after that is you.") } }));
		{
			// The door: crack it, or blow it open
			FStep S;
			S.Goal = TEXT("Reach the vault and open it");
			const FVector Door(6000, -3560, 195);
			S.Where = Fixed(Door);
			S.Reach = 230;
			S.Hold = .35f;
			S.Prompt = TEXT("Open the vault");
			S.Begin = [this] { bTaken = false; bCracking = false; Pins = 0; };
			S.Done = [this, Door]
			{
				APlayerCat* Cat = Game->Cat;
				const bool bBlown = GetWorld()->GetTimeSeconds() - Cat->BlastTime < .5 && FVector::Dist(Cat->LastBlast, Door) < 750;
				if (bTaken && !bCracking && Pins < 4)
				{
					bTaken = false;
					if (Game->Save->bLoud)
					{
						// Plant one against the door
						AShot::Fire(Cat, "Yarn", Door + FVector(0, -60, 0), FVector(0, 0, 40));
						Game->Pop(TEXT("Stand back"));
					}
					else
					{
						bCracking = true;
						Notch = FMath::FRandRange(40.f, 320.f);
						Game->Pop(TEXT("Stop the needle in the gap"));
					}
				}
				if (Pins < 4 && !bBlown)
				{
					return false;
				}
				bCracking = false;
				OpenVault(true);
				NLSound::Play(this, bBlown ? "Boom" : "Win", .7f);
				return true;
			};
			S.Again = [this] { bCracking = false; };
			S.Cheat = [this, Door] { Game->Cat->Place(Door + FVector(0, 120, 0), -90); if (Game->Save->bLoud) { Game->Cat->LastBlast = Door; Game->Cat->BlastTime = GetWorld()->GetTimeSeconds(); } else { Pins = 4; } };
			M.Steps.Add(S);
		}
		M.Steps.Add(Take(TEXT("Take the Crown Sardine"), "Sardine", Fixed(Vault + FVector(-180, -170, 95)), TEXT("Take the Crown Sardine"), 2.2f));
		M.Steps.Add(Talk({
			{ "", TEXT("Solid gold. Terribly ugly. Something papery rattles inside."), Vault + FVector(330, 260, 190), Vault + FVector(-120, -120, 40) },
			{ "You", TEXT("Meow.  ('This deed was sold, fair and square, by... Olive Tabbins. To A. Barks. For the sum of...')") },
			{ "Bit", TEXT("...Oh. She sold it. She sold it herself. Is that... is that the date of the flood?") },
			{ "Rocco", TEXT("Told you to read it. She lost her nerve once, that's all. Kept the whole alley fed all winter on that money. Then she couldn't look at any of us.") },
			{ "Bit", TEXT("Lovely. Awful. Also, alarm. RUN.") } }));
		M.Steps.Add(Go(TEXT("Get out of the bank"), Fixed(Bank + FVector(0, 300, 60)), 480, [this]
		{
			Game->Town->bNoPolice = false;
			Game->Town->Heat = Game->Save->bLoud ? 4 : 3;
			Game->Town->AddHeat(.01f);
			for (AFolk* F : Foes) { if (IsValid(F) && !F->IsDown()) { F->SetMind(EMind::Fight); } }
		}));
		M.Steps.Add(Shake(TEXT("Lose the police. Your car is out front"), 2));
		M.Steps.Add(Go(TEXT("Take the deed home to Olive"), Fixed(Home + FVector(0, 500, 60)), 700, [this] { ClearFoes(); }));
		M.Steps.Add(Talk({
			{ "Barks", TEXT("There's my fish! Paid for it, signed for it, and I'd have had this flea pit FLAT by Monday!") },
			{ "Olive", TEXT("I sold you the paper, Barks. I never sold you the alley.") },
			{ "Barks", TEXT("What's the DIFFERENCE?") },
			{ "You", TEXT("Meow.  (Me. I'm the difference.)") } },
			[this, Home]
			{
				Game->Town->ClearHeat();
				Game->Town->bNoPolice = Game->Town->bQuiet = true;
				ClearStreet(Home, 5000);
				Game->Cat->Place(Home + FVector(0, 480, 60), 0);
				AFolk* B = Actor("Barks", "Bulldog", Gang, Home + FVector(620, 560, 60), 180);
				B->SetActorScale3D(FVector(1.3f));
				B->bBoss = true;
				B->MaxHealth = B->Health = 300;
				B->Power = 11;
				B->Bounty = 500;
				Actor("Olive", "TownCat", Friend, Home + FVector(-180, 60, 60), 60, FLinearColor(.80f, .72f, .95f));
			}));
		{
			FStep S = Fight(TEXT("Beat Alderman Barks. His third swing is the big one"), [this, Home]
			{
				AFolk* B = Cast("Barks");
				Foes.Add(B);
				Foe("Dog", Gang, Home + FVector(900, 250, 60), 180);
				Foe("Dog", Gang, Home + FVector(900, 850, 60), 180);
				for (AFolk* F : Foes) { if (IsValid(F)) { F->SetMind(EMind::Fight); } }
			});
			M.Steps.Add(S);
		}
		M.Steps.Add(Talk({
			{ "Barks", TEXT("Fine. FINE. Keep it. The drains are terrible anyway.") },
			{ "Olive", TEXT("I should have told you. I was ashamed, and then I was busy, and then I was ashamed again.") },
			{ "Olive", TEXT("It's in your paws now. Whoever signs that deed tonight owns every brick from here to the market. I won't tell you what to write.") } },
			[this] { ClearFoes(); if (AFolk* B = Cast("Barks")) { B->Side = ESide::Friend; B->Health = 1; B->SetMind(EMind::Stand); B->Act("Sit", 1, 60); } }));
		{
			FStep S;
			S.Goal = TEXT("Sign the deed");
			S.Begin = [this]
			{
				Count = 0;
				Game->Choose(TEXT("Whose name goes on the deed?"), TEXT("The ink is wet and the whole alley is watching."), TEXT("Everybody's.  The alley owns itself"), TEXT("Mine.  I did the work"),
					[this](int32 A) { Game->Save->Ending = A + 1; Count = 1; });
			};
			S.Done = [this] { return Count == 1; };
			S.Cheat = [this] { if (Game->Screen == EScreen::Choice) { Game->Items[Game->bScripted && Game->Save->bLoud ? 1 : 0].Act(); } };
			M.Steps.Add(S);
		}
		{
			FStep S;
			S.Begin = [this, Market]
			{
				const FVector A(-11000, -2600, 1700), B(3000, 1200, 700);
				if (Game->Save->Ending == 1)
				{
					Scene({ { "", TEXT("Forty-one signatures, two paw prints, and something that may have been gravy."), A, B },
						{ "", TEXT("On Monday the bulldozers arrived to find a street party in the way. They stayed for the stew."), Market + FVector(-1500, 1300, 420), Market },
						{ "Olive", TEXT("There's a room on the second floor. No smoking, no dogs. You can have the jazz.") },
						{ "You", TEXT("Meow.  (Home.)") } });
				}
				else
				{
					Scene({ { "", TEXT("One signature. It took up most of the page."), A, B },
						{ "", TEXT("Rent went up on Tuesday. Only a little. That's how it starts."), Market + FVector(-1500, 1300, 420), Market },
						{ "Olive", TEXT("Well. You'll want the big room, then. Landlord.") },
						{ "You", TEXT("Meow.  (It's very quiet up here.)") } });
				}
			};
			S.Done = [this] { return !InScene(); };
			S.Cheat = [this] { SkipScene(); };
			M.Steps.Add(S);
		}
		Missions.Add(M);
	}
	// Mission givers stand still, so their places can be used as start points
	Missions[1].Start = Inside("MilkBar", 560, 0);
	Missions[2].Start = Inside("Garage", 420, 0);
	Missions[3].Start = Inside("Arcade", 520, 0);
	Missions[4].Start = RoofOf("MilkBar", 380, 0);
	Missions[5].Start = Inside("Home", 520, 120);
}

/** Puts everybody at home for the current point in the story. */
void ANLStory::Reset()
{
	SkipScene();
	ClearFoes();
	DropItem();
	for (const TCHAR* N : { TEXT("Olive"), TEXT("Mabel"), TEXT("Wrench"), TEXT("Bit"), TEXT("Rocco"), TEXT("Barks"), TEXT("Knuckles") })
	{
		Leave(N);
	}
	Mission = -1;
	bCracking = false;
	Game->Town->bNoPolice = Game->Town->bQuiet = false;
	OpenVault(false);
	Actor("Olive", "TownCat", Friend, Inside("Home", 520, 120), 90, FLinearColor(.80f, .72f, .95f));
	Actor("Mabel", "TownCat", Friend, Inside("MilkBar", 560, 0), -90, FLinearColor(1, .62f, .70f));
	Actor("Wrench", "Raccoon", Friend, Inside("Garage", 420, 0), 90);
	Actor("Bit", "Mouse", Friend, Inside("Arcade", 520, 0), 90);
	Actor("Rocco", "Rocco", Friend, RoofOf("MilkBar", 380, 0), -90);
	if (Game->Save->bOwnsCar)
	{
		ParkOwnCar(Game->City->Place("Home").Pos + FVector(900, 245, -10), 180);
	}
	else if (IsValid(Ride) && !Ride->Driver)
	{
		Ride->Destroy();
		Ride = nullptr;
	}
}

// ------------------------------------------------------------- running

const FStep* ANLStory::Step() const
{
	return InMission() && Missions[Mission].Steps.IsValidIndex(At) ? &Missions[Mission].Steps[At] : nullptr;
}

void ANLStory::StartMission(int32 Index)
{
	Mission = Index;
	At = 0;
	bTaken = false;
	NLSound::Play(this, "Pick", .8f);
	Game->Banner(Missions[Index].Title, Missions[Index].Line);
	BeginStep();
}

void ANLStory::BeginStep()
{
	StepTime = HoldTime = 0;
	bTaken = false;
	Checkpoint = Game->Cat->Car ? Game->Cat->Car->DoorSpot() : Game->Cat->GetActorLocation();
	if (const FStep* S = Step(); S && S->Begin)
	{
		S->Begin();
	}
}

void ANLStory::Finish()
{
	const FMission& M = Missions[Mission];
	const int32 Done = Mission;
	Mission = -1;
	Game->Save->Mission = FMath::Max(Game->Save->Mission, Done + 1);
	Game->Earn(M.Pay);
	Game->Banner(TEXT("Mission complete"), M.Title + FString::Printf(TEXT("   +$%d"), M.Pay));
	NLSound::Play(this, "Win", .9f);
	Reset();
	Game->SaveGame();
	if (Done == Missions.Num() - 1)
	{
		Game->Open(EScreen::Ending);
	}
}

void ANLStory::Quit()
{
	const bool bIndoors = Game->Cat->Car != nullptr;
	if (bIndoors)
	{
		Game->Cat->LeaveCar();
	}
	Reset();
	Game->Town->ClearHeat();
}

void ANLStory::Retry()
{
	Game->Cat->Place(Checkpoint + FVector(0, 0, 8), Game->Cat->CameraYaw);
	HoldTime = 0;
	if (const FStep* S = Step(); S && S->Again)
	{
		S->Again();
	}
}

bool ANLStory::Target(FVector& Out) const
{
	const FStep* S = Step();
	if (!S || !S->Where || InScene())
	{
		return false;
	}
	Out = S->Where();
	return true;
}

bool ANLStory::NextStart(FVector& Out) const
{
	const int32 N = Game->Save->Mission;
	if (InMission() || N >= Missions.Num() || Game->InRun())
	{
		return false;
	}
	const AFolk* F = Missions[N].Giver.IsEmpty() ? nullptr : Cast(Missions[N].Giver);
	Out = F ? F->GetActorLocation() : Missions[N].Start;
	return true;
}

bool ANLStory::Offer(FString& Prompt) const
{
	if (InScene())
	{
		return false;
	}
	FVector P;
	if (NextStart(P))
	{
		if (!Game->Cat->Car && FVector::Dist(P, Game->Cat->Spot()) < 230)
		{
			Prompt = KeyName("Use") + (Game->Town->Paws() ? TEXT("  Lose the police first") : TEXT("  Talk"));
			return true;
		}
		return false;
	}
	const FStep* S = Step();
	if (S && S->Hold > 0 && !bCracking && !Game->Cat->Car && FVector::Dist(S->Where(), Game->Cat->Spot()) < S->Reach)
	{
		Prompt = TEXT("Hold ") + KeyName("Use") + TEXT("  ") + S->Prompt;
		return true;
	}
	return false;
}

void ANLStory::Use()
{
	FVector P;
	if (NextStart(P) && FVector::Dist(P, Game->Cat->Spot()) < 230)
	{
		if (Game->Town->Paws() == 0)
		{
			StartMission(Game->Save->Mission);
		}
		else
		{
			NLSound::Play(this, "Bad", .5f);
		}
	}
}

void ANLStory::Marker()
{
	FVector P;
	const bool bOn = (Target(P) || NextStart(P)) && Game->Screen == EScreen::Play && !InScene();
	Column->SetActorHiddenInGame(!bOn);
	if (bOn)
	{
		const float Far = FVector::Dist2D(P, Game->Cat->Spot());
		Column->SetActorLocation(P - FVector(0, 0, 48));
		const float W = FMath::GetMappedRangeValueClamped(FVector2D(400, 9000), FVector2D(.45f, 2.6f), Far);
		Column->SetActorScale3D(FVector(W, W, FMath::GetMappedRangeValueClamped(FVector2D(400, 6000), FVector2D(1.4f, 26), Far)));
	}
}

void ANLStory::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Game || !Game->Cat)
	{
		return;
	}
	Marker();
	if (Prize)
	{
		Prize->AddActorWorldRotation(FRotator(0, 80 * DeltaSeconds, 0));
	}
	if (VaultSwing < VaultWant)
	{
		VaultSwing = FMath::Min(1.f, VaultSwing + DeltaSeconds * .6f);
		Game->City->SwingVault(VaultSwing);
	}
	if (InScene())
	{
		TickScene(DeltaSeconds);
	}
	const FStep* S = Step();
	if (!S || Game->Cat->IsKnockedOut())
	{
		return;
	}
	StepTime += DeltaSeconds;
	for (const AFolk* F : Foes)
	{
		bSpotted |= IsValid(F) && F->Side == ESide::Guard && F->Mind == EMind::Fight && !F->IsDown();
	}
	APlayerCat* Cat = Game->Cat;
	FString Unused;
	if (S->Hold > 0 && !InScene())
	{
		const bool bNear = !bCracking && !Cat->Car && FVector::Dist(S->Where(), Cat->Spot()) < S->Reach;
		HoldTime = bNear && Cat->Input.bUseHeld ? HoldTime + DeltaSeconds : 0;
		if (HoldTime > S->Hold)
		{
			HoldTime = 0;
			bTaken = true;
		}
	}
	if (bCracking)
	{
		Cat->GetVelocity();
		Needle = FMath::Fmod(Needle + DeltaSeconds * (120 + Pins * 38), 360.f);
		if (FVector::Dist(S->Where(), Cat->Spot()) > 330)
		{
			bCracking = false;
		}
		else if (Cat->Input.bUse && StepTime > .5f)
		{
			if (FMath::Abs(FMath::FindDeltaAngleDegrees(Needle, Notch)) < 19)
			{
				++Pins;
				Notch = FMath::Fmod(Notch + FMath::FRandRange(110.f, 250.f), 360.f);
				NLSound::Play(this, "Click", 1, 1 + Pins * .12f);
			}
			else
			{
				NLSound::Play(this, "Bad", .5f);
				Game->Town->Noise(Cat->Spot(), 1300);
			}
		}
	}
	const int32 Was = At;
	if (S->Done())
	{
		if (At == Was && InMission())
		{
			if (!S->Goal.IsEmpty())
			{
				NLSound::Play(this, "Coin", .5f);
			}
			if (++At >= Missions[Mission].Steps.Num())
			{
				Finish();
			}
			else
			{
				BeginStep();
			}
		}
	}
}

// ------------------------------------------------------------- scenes

void ANLStory::Scene(const TArray<FLine>& L)
{
	Lines = L;
	Line = 0;
	LineTime = 0;
	SceneSide = 0;
	LastOther.Reset();
	APlayerCat* Cat = Game->Cat;
	Cat->LeaveCar();
	Cat->bFrozen = true;
	Cat->Input = FCatInput();
	// Whoever has just been knocked out leaves the stage
	const TArray<TObjectPtr<AFolk>> Everyone = Game->Town->Folk;
	for (AFolk* F : Everyone)
	{
		const FString* Name = nullptr;
		for (const auto& [Key, Other] : People) { if (Other == F) { Name = &Key; } }
		if (IsValid(F) && F->IsDown() && !Name && FVector::Dist2D(F->GetActorLocation(), Cat->GetActorLocation()) < 700)
		{
			F->Destroy();
		}
	}
	for (const FLine& Q : L)
	{
		// Turn the two of them to face each other
		AFolk* const F = Cast(Q.Who);
		if (F && !LastOther.IsEmpty() && Q.Who != LastOther && !F->IsDown())
		{
			F->SetActorRotation(FRotator(0, (Cat->GetActorLocation() - F->GetActorLocation()).Rotation().Yaw, 0)); // Everyone else looks on
		}
		if (F && LastOther.IsEmpty() && FVector::Dist(F->GetActorLocation(), Cat->GetActorLocation()) < 1200)
		{
			LastOther = Q.Who;
			// Give them room, on whichever side is clear
			const FVector P = F->GetActorLocation();
			auto Crowded = [this, F](FVector At)
			{
				for (const auto& [Name, Other] : People)
				{
					if (IsValid(Other) && Other != F && FVector::Dist(Other->GetActorLocation(), At) < 190) { return true; }
				}
				return false;
			};
			FCollisionQueryParams Alone(SCENE_QUERY_STAT(SceneAlone), false, F);
			Alone.AddIgnoredActor(Cat);
			auto Tight = [this, &Alone](FVector At) { return GetWorld()->OverlapBlockingTestByChannel(At + FVector(0, 0, 40), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(75), Alone); };
			if (FVector::Dist2D(P, Cat->GetActorLocation()) < 215 * F->GetActorScale3D().Z || Crowded(Cat->GetActorLocation()) || Tight(Cat->GetActorLocation()))
			{
				FVector Way = (Cat->GetActorLocation() - P).GetSafeNormal2D();
				Way = Way.IsNearlyZero() ? F->GetActorForwardVector() : Way;
				FCollisionQueryParams Room(SCENE_QUERY_STAT(SceneRoom), false, F);
				Room.AddIgnoredActor(Cat);
				bool bMoved = false;
				for (int32 Try = 0; Try < 16 && !bMoved; ++Try)
				{
					const float Turns[] = { 0, 40, -40, 80, -80, 130, -130, 180 };
					const float A = Turns[Try % 8];
					const FVector To = P + FRotator(0, A, 0).RotateVector(Way) * 230 * F->GetActorScale3D().Z;
					FHitResult Hit;
					const FVector Up(0, 0, 6);
					if ((Try > 7 || !Tight(To)) && !GetWorld()->OverlapBlockingTestByChannel(To + Up, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(28), Room)
						&& !GetWorld()->LineTraceSingleByChannel(Hit, P + Up, To + Up, ECC_WorldStatic, Room) && !Crowded(To))
					{
						Cat->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics);
						bMoved = true;
					}
				}
			}
			const FVector D = Cat->GetActorLocation() - P;
			F->SetActorRotation(FRotator(0, D.Rotation().Yaw, 0));
			Cat->SetActorRotation(FRotator(0, (-D).Rotation().Yaw, 0));
		}
	}
	Game->Eye->SetActorHiddenInGame(false);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(Game->Eye);
	}
	Game->FadeIn(.45f);
}

void ANLStory::NextLine()
{
	if (LineTime < .15f)
	{
		return;
	}
	LineTime = 0;
	if (++Line >= Lines.Num())
	{
		SkipScene();
	}
}

void ANLStory::SkipScene()
{
	if (!InScene())
	{
		return;
	}
	Lines.Reset();
	Game->EyeLight->SetIntensity(0);
	Game->Cat->bFrozen = false;
	Game->Cat->CameraYaw = Game->Cat->GetActorRotation().Yaw;
	Game->Cat->CameraPitch = -14;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(Game->Cat);
	}
	Game->FadeIn(.35f);
}

/**
 * Finds a camera that shows all of A, or of A and B, with nothing in the way.
 * Returns a penalty. 100 or more means something is hidden.
 */
float ANLStory::Compose(AAnimal* A, AAnimal* B, bool bBoth, FVector& From, FVector& To)
{
	TArray<FVector> Points;
	auto Outline = [&Points](const AAnimal* X)
	{
		const FBoxSphereBounds Box = X->GetMesh()->Bounds;
		const float Long = FMath::Clamp(FMath::Max(Box.BoxExtent.X, Box.BoxExtent.Y), 45.f, 130.f), Feet = X->GetActorLocation().Z - 44 * X->GetActorScale3D().Z;
		const float Top = FMath::Clamp(Box.Origin.Z + Box.BoxExtent.Z, Feet + 70, Feet + 210);
		const FVector P = X->GetActorLocation(), F = X->GetActorForwardVector();
		for (const float I : { -1.f, 1.f })
		{
			const FVector Q = P + F * Long * I;
			Points.Add(FVector(Q.X, Q.Y, Feet));
			Points.Add(FVector(Q.X, Q.Y, FMath::Lerp(Feet, Top, .55f)));
			Points.Add(FVector(Q.X, Q.Y, Top));
		}
		Points.Add(FVector(P.X, P.Y, Top));
	};
	Outline(A);
	if (bBoth)
	{
		Outline(B);
	}
	FBox Whole(Points);
	const FVector Middle = Whole.GetCenter();
	const FVector D = B ? (B->GetActorLocation() - A->GetActorLocation()).GetSafeNormal2D() : A->GetActorForwardVector();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SceneCamera), false, A);
	if (bBoth)
	{
		Q.AddIgnoredActor(B);
	}
	FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	for (const ECollisionChannel C : { ECC_WorldDynamic, ECC_Pawn, ECC_PhysicsBody, ECC_Vehicle })
	{
		Solid.AddObjectTypesToQuery(C);
	}
	const float Wide = FMath::Tan(FMath::DegreesToRadians(Game->Eye->GetCameraComponent()->FieldOfView / 2)), High = Wide * 9 / 16;
	float Best = 1e9f;
	const float BothTurns[] = { 90, 72, 108, 55, 125 }, OneTurns[] = { 42, 55, 30, 68, 82 };
	for (const float Side : { 1.f, -1.f })
	{
		for (const float Turn : bBoth ? BothTurns : OneTurns)
		{
			for (const float Tilt : { 9.f, 18.f, 32.f })
			{
				const FVector Back = FRotator(Tilt, D.Rotation().Yaw + Turn * Side, 0).Vector();
				for (float Far = 170; Far < 760; Far += 30)
				{
					// The words cover the bottom of the picture, so aim a little low
					const FVector Eye = Middle + Back * Far, Aim = Middle - FVector(0, 0, Far * High * .08f);
					const FRotator Look = (Aim - Eye).Rotation();
					bool bFits = true;
					for (const FVector& P : Points)
					{
						const FVector V = Look.UnrotateVector(P - Eye);
						const float X = V.Y / (V.X * Wide), Y = V.Z / (V.X * High);
						bFits &= V.X > 40 && FMath::Abs(X) < .86f && Y < .70f && Y > -.60f;
					}
					if (!bFits)
					{
						continue;
					}
					float Score = Far * .02f + FMath::Abs(Turn - (bBoth ? 90 : 42)) * .15f + (Tilt - 9) * .35f + (Side == SceneSide ? 0 : 14);
					if (GetWorld()->OverlapAnyTestByObjectType(Eye, FQuat::Identity, Solid, FCollisionShape::MakeSphere(22), Q))
					{
						Score += 1000;
					}
					for (const auto& [Name, Other] : People)
					{
						// Nobody else's ears in the picture
						Score += IsValid(Other) && Other != A && Other != B && FVector::Dist(Other->GetActorLocation(), Eye) < 260 ? 60 : 0;
					}
					for (const FVector& P : Points)
					{
						FHitResult Hit;
						const FVector Near = P + (Middle - P) * .25f + FVector(0, 0, 6);
						Score += GetWorld()->LineTraceSingleByObjectType(Hit, Eye, Near, Solid, Q) ? 100 : 0;
					}
					if (Score < Best)
					{
						Best = Score;
						From = Eye;
						To = Aim;
						BestSide = Side;
					}
					break; // The nearest distance that fits
				}
			}
		}
	}
	if (Line == 0 || SceneSide == 0)
	{
		SceneSide = BestSide; // Stay on one side of the conversation
	}
	return Best;
}

void ANLStory::TickScene(float DeltaSeconds)
{
	const FLine& L = Lines[Line];
	APlayerCat* Cat = Game->Cat;
	AAnimal* Speaker = L.Who == "You" ? static_cast<AAnimal*>(Cat) : Cast(L.Who);
	if (LineTime == 0)
	{
		if (Speaker)
		{
			Speaker->Act(L.Who == "You" ? "Meow" : "Talk", 1, FMath::Clamp(L.Text.Len() * .045f, .8f, 4.f));
			const float Voice = L.Who == "You" ? CatKinds[Cat->CatIndex].Voice : L.Who == "Olive" ? 1.1f : L.Who == "Mabel" ? 1.25f : L.Who == "Rocco" ? .7f : L.Who == "Bit" ? 1.9f : .8f;
			NLSound::Play(this, L.Who == "Barks" || L.Who == "Knuckles" ? "Bark2" : "Meow#", L.Who == "You" ? .6f : .25f, Voice);
		}
		// Choose the shot for this line
		FVector From = L.From, To = L.At;
		if (From.IsZero())
		{
			AAnimal* A = Speaker ? Speaker : static_cast<AAnimal*>(Cat);
			AAnimal* B = A == Cat ? static_cast<AAnimal*>(Cast(LastOther)) : static_cast<AAnimal*>(Cat);
			B = B && FVector::Dist(A->GetActorLocation(), B->GetActorLocation()) < 900 ? B : nullptr;
			// Open on everybody, then cut between them
			const bool bBoth = B && (Line % 3 == 0 || L.Who.IsEmpty());
			ShotScore = Compose(A, B, bBoth, From, To);
			if (bBoth && ShotScore >= 100)
			{
				FVector From2, To2;
				if (const float Alone = Compose(A, B, false, From2, To2); Alone < ShotScore)
				{
					ShotScore = Alone;
					From = From2;
					To = To2;
				}
			}
		}
		else
		{
			ShotScore = 0;
		}
		Game->Eye->SetActorLocationAndRotation(From, (To - From).Rotation());
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			PC->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
		if (Line == 0)
		{
			Game->FadeIn(.45f);
		}
	}
	Game->EyeLight->SetIntensity(7 * Game->City->Night());
	LineTime += DeltaSeconds;
	if (AFolk* F = Cast(LastOther); F && !F->IsDown())
	{
		F->GetCharacterMovement()->StopMovementImmediately();
		F->SetActorRotation(FRotator(0, (Cat->GetActorLocation() - F->GetActorLocation()).Rotation().Yaw, 0));
	}
	// A slow push in, so nothing sits quite still
	Game->Eye->AddActorWorldOffset(Game->Eye->GetActorForwardVector() * DeltaSeconds * (L.From.IsZero() ? 3 : 90));
	if (LineTime > FMath::Clamp(1.6f + L.Text.Len() * .058f, 2.2f, 11.f))
	{
		NextLine();
	}
}
