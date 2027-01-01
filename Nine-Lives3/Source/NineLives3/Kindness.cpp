// Six small kindnesses, and what comes of them much later. The game never says that there is anything to find.
#include "Chatter.h"
#include "City.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NLGame.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Sound/SoundWave.h"
#include "Story.h"
#include "Town.h"

namespace
{
	/** Save->Kindness counts how far each has come. There Helped it is done, and one more means that it has been paid back. */
	struct FDeed
	{
		const TCHAR* Key;
		int32 Helped;
		const TCHAR *Title, *Helping, *Repaid;
	};
	const FDeed KindDeeds[] = {
		{ TEXT("Tin"), 3, TEXT("Tin's tin"), TEXT("Three small gifts, and he calls you family now"), TEXT("Brought the whole back alley to the last fight, bad knees and all") },
		{ TEXT("Fiddle"), 3, TEXT("Verse two"), TEXT("Found Fiddle's lost music. It smelt of banana"), TEXT("Played for so long that a bank guard forgot he was one") },
		{ TEXT("Voice"), 5, TEXT("Do not press number two"), TEXT("Met the tenant of the vending machine"), TEXT("Dime knew a way through the wall. Hold your belly in") },
		{ TEXT("Rookie"), 1, TEXT("Coffee for a lamp post"), TEXT("The first present a young officer ever got"), TEXT("There was something in the rookie's eye, just the once") },
		{ TEXT("Button"), 1, TEXT("Following a butterfly"), TEXT("Walked Button home. It was the house that had moved"), TEXT("The family hid you and told the police there were no cats") },
		{ TEXT("Pip"), 1, TEXT("One fish between two"), TEXT("Shared a catch with somebody who had not had one all month"), TEXT("Pip's best catch so far is you") } };
	const FDeed* DeedOf(const FString& Key) { for (const FDeed& D : KindDeeds) { if (Key == D.Key) { return &D; } } return nullptr; }

	struct FSoul
	{
		const TCHAR *Name, *Key, *Species;
		FLinearColor Tint;
		TArray<const TCHAR*> Clothes;
		const TCHAR* Pose;
		float From, To, Size; // Hours, and To may be past midnight
		int32 Mission; // How far the story has to be
	};
	const TArray<FSoul>& Souls()
	{
		static const TArray<FSoul> All = {
			{ TEXT("Tin"), TEXT("Tin"), TEXT("TownCat"), FLinearColor(.50f, .43f, .36f), { TEXT("NeckScarf") }, TEXT("Sit"), 0, 24, 1.04f, 1 },
			{ TEXT("Fiddle"), TEXT("Fiddle"), TEXT("TownCat"), FLinearColor(1, .74f, .38f), { TEXT("HatBeret") }, TEXT("Sit"), 0, 24, .96f, 1 },
			{ TEXT("Rookie"), TEXT("Rookie"), TEXT("PoliceDog"), FLinearColor::White, {}, TEXT("Idle"), 20, 30, .84f, 2 },
			{ TEXT("Button"), TEXT("Button"), TEXT("TownCat"), FLinearColor(1, .90f, .74f), { TEXT("NeckBell") }, TEXT("Sit"), 7, 20, .58f, 2 },
			{ TEXT("Mum"), TEXT("Button"), TEXT("TownCat"), FLinearColor(1, .84f, .66f), { TEXT("HatFlowers") }, TEXT("Idle"), 7, 20, 1.02f, 2 },
			{ TEXT("Pip"), TEXT("Pip"), TEXT("TownCat"), FLinearColor(.52f, .60f, .72f), { TEXT("HatStraw") }, TEXT("Sit"), 19.5f, 30, .82f, 2 } };
		return All;
	}
	const FSoul* SoulOf(const FString& Name) { return Souls().FindByPredicate([&Name](const FSoul& S) { return Name == S.Name; }); }

	const TCHAR* const Coffees[] = { TEXT("Canned coffee"), TEXT("Iced americano") };
	const TCHAR* const Meals[] = { TEXT("Fish cake skewer"), TEXT("Tuna rice ball"), TEXT("Fish sausage"), TEXT("Strawberry milk"), TEXT("Spicy tteokbokki") };

	constexpr int32 Friendly = int32(ESide::Friend);
}

int32 ANLStory::Stage(const FString& Key) const
{
	return Game->Save ? Game->Save->Kindness.FindRef(Key) : 0;
}

bool ANLStory::Helped(const FString& Key) const
{
	return Stage(Key) >= DeedOf(Key)->Helped;
}

void ANLStory::Repay(const FString& Key)
{
	Game->Save->Kindness.Add(Key, DeedOf(Key)->Helped + 1);
	UE_LOG(LogTemp, Display, TEXT("NL3 kindness paid back: %s"), *Key);
}

bool ANLStory::IsRepaid(const FString& Key) const
{
	return Stage(Key) > DeedOf(Key)->Helped;
}

/** For the album, in the order of the list above. */
TArray<ANLGame::FKindness> ANLGame::Kindnesses() const
{
	TArray<FKindness> Out;
	for (const FDeed& D : KindDeeds)
	{
		FKindness& K = Out.AddDefaulted_GetRef();
		K.bFound = Story->Helped(D.Key);
		K.bRepaid = Story->IsRepaid(D.Key);
		K.Title = D.Title;
		K.Line = K.bRepaid ? D.Repaid : D.Helping;
	}
	return Out;
}

// ------------------------------------------------------------- where they are

FVector ANLStory::SoulSpot(const FString& Name, float& Yaw) const
{
	const FPlace Bank = Game->City->Place("Bank"), Park = Game->City->Place("Park"), Pier = Game->City->Place("Pier");
	if (Name == "Tin") { Yaw = Bank.Yaw; return Outside("Bank", 60, 820); }
	if (Name == "Fiddle") { Yaw = 60; return Park.Pos + FVector(-400, -800, 60); }
	if (Name == "Pip") { Yaw = Pier.Yaw; return Pier.Pos + FVector(-250, 330, 60); }
	if (Name == "Rookie")
	{
		const FTransform Lamp = Game->City->NearestLamp(Outside("MilkBar", 200, -900)); // The one that needs guarding
		const FVector Off = -Lamp.GetRotation().GetForwardVector();
		Yaw = Off.Rotation().Yaw;
		return Lamp.GetLocation() + Off * 80 + FVector(0, 0, 60);
	}
	if (Name == "Button" && !Helped("Button")) { Yaw = 0; return Game->City->Place("Market").Pos + FVector(-150, 500, 60); }
	Yaw = Game->City->Place("BrickMid").Yaw;
	return Outside("BrickMid", Name == "Mum" ? 60 : 130, Name == "Mum" ? -210 : -300);
}

AFolk* ANLStory::PlaceSoul(const FString& Name, FVector Where, float Yaw)
{
	const FSoul& S = *SoulOf(Name);
	AFolk* F = Actor(Name, S.Species, Friendly, Where, Yaw, S.Tint);
	TArray<FString> Clothes;
	for (const TCHAR* C : S.Clothes) { Clothes.Add(C); }
	F->Wear(Clothes);
	F->SetActorScale3D(FVector(S.Size));
	F->BaseMove = S.Pose;
	if (Name == "Fiddle")
	{
		if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/City/Kit/SM_Fiddle.SM_Fiddle"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(F);
			C->SetStaticMesh(M);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetupAttachment(F->GetMesh(), "neck");
			C->SetRelativeTransform(FTransform(FRotator(0, 0, 62), FVector(37, 8, 53), FVector(1.35f)).GetRelativeTransform(F->Rest("neck")));
			C->RegisterComponent();
		}
		Busk = nullptr;
		if (LoadObject<USoundWave>(nullptr, TEXT("/Game/Audio/S_Busk.S_Busk"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { Busk = NLSound::Loop(F, TEXT("Busk"), F->GetRootComponent()); }
	}
	return F;
}

bool ANLStory::SoulIsOut(const FString& Name) const
{
	const FSoul& S = *SoulOf(Name);
	const float H = Game->City->Hour;
	return Game->Save->Mission >= S.Mission && ((H >= S.From && H < S.To) || H + 24 < S.To) && !(Name == "Mum" && !Helped("Button"))
		&& Mission != Tale::Winter; // That night belongs to somebody else
}

/** A small thing that stands beside one of them. */
AActor* ANLStory::Belonging(const TCHAR* Kit, FVector Where, float Yaw)
{
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Where + FVector(0, 0, 90), Where - FVector(0, 0, 300), ECC_WorldStatic)) { Where.Z = Hit.ImpactPoint.Z; }
	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(Where, FRotator(0, Yaw, 0));
	A->SetMobility(EComponentMobility::Movable);
	A->GetStaticMeshComponent()->SetStaticMesh(ACity::Kit(Kit));
	A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Belongings.Add(A);
	return A;
}

void ANLStory::PlaceSouls()
{
	for (AActor* A : Belongings) { if (IsValid(A)) { A->Destroy(); } }
	Belongings.Reset();
	After = nullptr;
	bWalking = bAllies = false;
	SongTime = WallTime = RookieTime = 0;
	Away.Reset();
	for (const TCHAR* Name : { TEXT("Dime"), TEXT("Dancer"), TEXT("Crew1"), TEXT("Crew2") }) { Leave(Name); }
	for (const FSoul& S : Souls())
	{
		float Yaw = 0;
		const FVector There = SoulSpot(S.Name, Yaw);
		AFolk* F = PlaceSoul(S.Name, There, Yaw);
		ShowSoul(F, SoulIsOut(S.Name));
		const FVector Ahead = FRotator(0, Yaw, 0).Vector(), Right = FRotator(0, Yaw, 0).RotateVector(FVector::RightVector);
		if (F->Title == "Tin") { Belonging(TEXT("CoinCup"), There + Ahead * 62 + Right * 26, Yaw); }
		if (F->Title == "Fiddle") { Belonging(TEXT("CoinCup"), There + Ahead * 85 - Right * 30, Yaw + 40); }
		if (F->Title == "Pip")
		{
			Belonging(TEXT("FishRod"), There + Ahead * 110 + Right * 45, Yaw);
			Belonging(TEXT("Basket0"), There - Right * 80, Yaw);
		}
	}
}

void ANLStory::ShowSoul(AFolk* F, bool bShow)
{
	F->SetActorHiddenInGame(!bShow);
	F->SetActorEnableCollision(bShow);
	F->GetCharacterMovement()->SetComponentTickEnabled(bShow); // Or they would fall through the ground
}

// ------------------------------------------------------------- talking and giving

AFolk* ANLStory::SoulNear() const
{
	if (InMission() || InScene() || Game->InRun() || Game->Cat->Car || Game->Cat->bBoxed || Game->Town->Paws() > 0 || bWalking)
	{
		return nullptr;
	}
	AFolk* Best = nullptr;
	float Least = 275; // A scene leaves the two of them 230 apart
	for (const FSoul& S : Souls())
	{
		AFolk* F = Cast(S.Name);
		const float D = F && !F->IsHidden() ? FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) : 1e9f;
		if (D < Least)
		{
			Least = D;
			Best = F;
		}
	}
	return Best;
}

/** What the player could do for them right now, or an empty string. */
FString ANLStory::SoulNeed(const FString& Name) const
{
	const UNLSave* S = Game->Save;
	const bool bAsked = GiveTo == Name && GetWorld()->GetTimeSeconds() < GiveUntil;
	if (!bAsked)
	{
		return FString();
	}
	if (Name == "Tin" && Stage("Tin") < 3 && S->Kindness.FindRef(TEXT("TinDay")) != S->Day + 1)
	{
		for (const TCHAR* M : Meals) { if (Game->Count(M)) { return TEXT("Share your food"); } }
		return S->Money >= 5 ? TEXT("Put $5 in the tin") : FString();
	}
	if (Name == "Fiddle")
	{
		if (Stage("Fiddle") == 0) { return S->Money >= 5 ? TEXT("Tip $5") : FString(); }
		if (Stage("Fiddle") == 1) { return TEXT("Ask for a song"); }
		if (Stage("Fiddle") == 2 && Game->Count(TEXT("Sheet music"))) { return TEXT("Hand over the sheet music"); }
	}
	if (Name == "Rookie" && !Helped("Rookie"))
	{
		for (const TCHAR* C : Coffees) { if (Game->Count(C)) { return TEXT("Hand over your coffee"); } }
	}
	if (Name == "Button" && !Helped("Button")) { return TEXT("Walk them home"); }
	if (Name == "Pip" && !Helped("Pip") && S->Bag.Num()) { return TEXT("Share your catch"); }
	return FString();
}

/** The nearest door of Button's family, while somebody is after the player. */
bool ANLStory::SafeDoor(FVector& There, float& Yaw) const
{
	if (!Helped("Button") || Game->Town->Paws() == 0 || Game->Cat->Car || InScene() || Game->InRun() || Game->Save->Kindness.FindRef(TEXT("HidDay")) == Game->Save->Day + 1)
	{
		return false;
	}
	float Least = 2600;
	for (const TCHAR* House : { TEXT("BrickMid"), TEXT("HouseSky"), TEXT("BrickTall"), TEXT("HouseMint"), TEXT("BrickLow"), TEXT("HouseCoral"), TEXT("HouseSand"), TEXT("DecoGold"), TEXT("DecoTeal"), TEXT("OfficeA"), TEXT("Garage") })
	{
		const FVector P = Outside(House, 10, 0);
		if (const float D = FVector::Dist2D(P, Game->Cat->Spot()); D < Least)
		{
			Least = D;
			There = P;
			Yaw = Game->City->Place(House).Yaw;
		}
	}
	return Least < 2600;
}

bool ANLStory::OfferSoul(FString& Prompt) const
{
	if (InScene())
	{
		return false;
	}
	const FString Key = KeyName("Use") + TEXT("  ");
	if (const AFolk* M = Cast("Mum"); M && Away.Contains("Mum") && FVector::Dist(M->GetActorLocation(), Game->Cat->Spot()) < 260 && Game->Town->Paws() > 0 && !Game->Cat->Car)
	{
		Prompt = Key + TEXT("Hide inside");
		return true;
	}
	if (const AFolk* D = Cast("Dime"); D && WallTime > 0 && !Game->Cat->Car && FVector::Dist(D->GetActorLocation(), Game->Cat->Spot()) < 230)
	{
		Prompt = Key + TEXT("Follow the mouse into the wall");
		return true;
	}
	if (const AFolk* F = SoulNear())
	{
		const FString Need = SoulNeed(F->Title);
		Prompt = Key + (Need.IsEmpty() ? TEXT("Talk") : *Need);
		return true;
	}
	return false;
}

void ANLStory::UseSoul()
{
	if (const AFolk* M = Cast("Mum"); M && Away.Contains("Mum") && Game->Town->Paws() > 0)
	{
		HideInside();
		return;
	}
	if (Cast("Dime") && WallTime > 0)
	{
		ThroughTheWall();
		return;
	}
	AFolk* F = SoulNear();
	if (!F)
	{
		return;
	}
	const FString Name = F->Title, Need = SoulNeed(Name);
	if (!Need.IsEmpty())
	{
		GiveTo.Reset();
		DoKindness(Name);
		Game->SaveGame();
		return;
	}
	const int32 There = Stage(SoulOf(Name)->Key);
	const FString Key = SoulOf(Name)->Key;
	int32& Turn = ChatAt.FindOrAdd(Name, -1);
	++Turn;
	FString Say;
	if (Name == "Mum") { Say = TEXT("MumDone"); }
	else if (IsRepaid(Key) && Name != "Button") { Say = Name + TEXT("After"); }
	else if (Helped(Key)) { Say = Name + TEXT("Done"); }
	else if (Name == "Tin") { Say = Game->Save->Kindness.FindRef(TEXT("TinDay")) == Game->Save->Day + 1 ? FString(TEXT("TinSame")) : FString::Printf(TEXT("TinChat%d"), There); }
	else if (Name == "Fiddle") { Say = FString::Printf(TEXT("FiddleChat%d"), There); }
	else if (Name == "Rookie") { Say = FString::Printf(TEXT("RookieChat%d"), Turn % 3); }
	else if (Name == "Pip") { Say = FString::Printf(TEXT("PipChat%d"), Turn % 2); }
	else { Say = TEXT("ButtonChat"); }
	Scene(Chatter::Scene(Say));
	GiveTo = Name;
	GiveUntil = GetWorld()->GetTimeSeconds() + 40;
}

void ANLStory::DoKindness(const FString& Name)
{
	UNLSave* S = Game->Save;
	if (Name == "Tin")
	{
		TArray<FLine> L;
		bool bFood = false;
		for (const TCHAR* M : Meals)
		{
			if (!bFood && Game->Take(M)) { bFood = true; }
		}
		if (bFood) { L = Chatter::Scene(TEXT("TinFood")); }
		else { S->Money -= 5; }
		NLSound::Play(this, bFood ? "Pick" : "Coin", .8f, .8f);
		const int32 N = ++S->Kindness.FindOrAdd(TEXT("Tin"));
		S->Kindness.Add(TEXT("TinDay"), S->Day + 1);
		L.Append(Chatter::Scene(FString::Printf(TEXT("TinGive%d"), N)));
		Scene(L);
	}
	else if (Name == "Fiddle")
	{
		const int32 N = Stage("Fiddle");
		S->Kindness.Add(TEXT("Fiddle"), N + 1);
		if (N == 0)
		{
			S->Money -= 5;
			NLSound::Play(this, "Coin", .8f);
		}
		if (N == 2) { Game->Take(TEXT("Sheet music")); }
		Scene(Chatter::Scene(N == 0 ? TEXT("FiddleTip") : N == 1 ? TEXT("FiddleSong") : TEXT("FiddleSheet")));
		if (N > 0) { After = [this] { SongTime = 22; }; }
	}
	else if (Name == "Rookie")
	{
		for (const TCHAR* C : Coffees) { if (Game->Take(C)) { break; } }
		S->Kindness.Add(TEXT("Rookie"), 1);
		Scene(Chatter::Scene(TEXT("RookieGive")));
	}
	else if (Name == "Pip")
	{
		FString Fish;
		for (const auto& [Id, N] : S->Bag) { Fish = Fish.IsEmpty() || Id == "Sardine" ? Id : Fish; }
		if (--S->Bag[Fish] <= 0) { S->Bag.Remove(Fish); }
		S->Kindness.Add(TEXT("Pip"), 1);
		Scene(Chatter::Scene(TEXT("PipGive")));
	}
	else if (Name == "Button")
	{
		Scene(Chatter::Scene(TEXT("ButtonGo")));
		After = [this]
		{
			if (AFolk* F = Cast("Button"))
			{
				bWalking = F->bFollow = true;
				F->BaseMove = "Idle";
				HintTime = 5;
			}
		};
	}
}

/** Another coin for the machine by the bank, which has a tenant. */
void ANLStory::VoiceCoin(FVector There)
{
	const FVector Bank = Game->City->Place("Bank").Pos;
	float Least = 1e9f;
	for (const ANLGame::FThing& T : Game->Things) { if (T.Kind == "Vending") { Least = FMath::Min(Least, float(FVector::Dist2D(T.At, Bank))); } }
	if (FVector::Dist2D(There, Bank) > Least + 10 || Helped("Voice"))
	{
		if (Helped("Voice") && FVector::Dist2D(There, Bank) <= Least + 10 && Air.IsEmpty())
		{
			Radio(TEXT("Dime"), Chatter::Scene(TEXT("DimeDone"))[0].Text);
			AirGap = 1;
		}
		return;
	}
	const int32 N = ++Game->Save->Kindness.FindOrAdd(TEXT("Voice"));
	if (N < 5)
	{
		// Nobody to be seen yet
		Air.Reset();
		AirTime = 0;
		AirGap = 1.4f;
		Radio(TEXT("The vending machine"), Chatter::Scene(FString::Printf(TEXT("Dime%d"), N))[0].Text);
		return;
	}
	const FVector Out = (Game->Cat->Spot() - There).GetSafeNormal2D();
	Dime(There + Out * 40 + FVector(-Out.Y, Out.X, 0) * 105 + FVector(0, 0, 60), Out.Rotation().Yaw);
	Scene(Chatter::Scene(TEXT("Dime5")));
	After = [this]
	{
		if (AFolk* D = Cast("Dime")) { Game->City->Puff(D->GetActorLocation(), FLinearColor(.7f, .7f, .72f), .8f); }
		Leave("Dime");
		Game->SaveGame();
	};
}

AFolk* ANLStory::Dime(FVector There, float Yaw)
{
	AFolk* D = Actor("Dime", "Mouse", Friendly, There, Yaw, FLinearColor(.86f, .84f, .92f));
	D->Wear({ TEXT("NeckBow") });
	D->SetActorScale3D(FVector(.8f));
	return D;
}

// ------------------------------------------------------------- what comes of it

/** A scene that only plays for somebody who was kind. For everybody else the chapter goes straight on. */
FStep ANLStory::Maybe(const TCHAR* Key, const TCHAR* Said, TFunction<void()> First)
{
	FStep S;
	S.Begin = [this, Key = FString(Key), Said = FString(Said), First]
	{
		if (Helped(Key))
		{
			if (First) { First(); }
			Scene(Chatter::Scene(Said));
		}
	};
	S.Done = [this] { return !InScene(); };
	S.Cheat = [this] { SkipScene(); };
	return S;
}

/** Chapter eight: Fiddle plays outside the bank, and the last guard on the list would rather listen. */
void ANLStory::PlayForGuards()
{
	if (!Helped("Fiddle") || Foes.IsEmpty())
	{
		return;
	}
	AFolk* G = Foes.Pop();
	const FVector There = Outside("Bank", 520, 640);
	const float Yaw = Game->City->Place("Bank").Yaw;
	PlaceSoul("Fiddle", There, Yaw + 20);
	Away.Add("Fiddle");
	G->Beat.Reset();
	G->SetMind(EMind::Stand);
	G->Post = There + FRotator(0, Yaw, 0).Vector() * 190;
	G->SetActorLocationAndRotation(G->Post, FRotator(0, Yaw + 180, 0), false, nullptr, ETeleportType::TeleportPhysics);
	G->Calm(1e6f);
	G->BaseMove = "Dance";
	People.Add("Dancer", G);
	SongTime = 1e6f;
}

/** Chapter eight: the mouse from the vending machine waits by the wall of the bank. */
void ANLStory::OpenWall()
{
	if (!Helped("Voice"))
	{
		return;
	}
	const FPlace Bank = Game->City->Place("Bank");
	Dime(Outside("Bank", 60, -760), Bank.Yaw);
	WallTime = 1e6f;
	Radio(TEXT("Dime"), Chatter::Scene(TEXT("DimeHeist"))[0].Text);
}

void ANLStory::ThroughTheWall()
{
	WallTime = 0;
	Scene({ Chatter::Scene(TEXT("DimeHeist"))[1] });
	After = [this]
	{
		Leave("Dime");
		Repay("Voice");
		Game->FadeIn(1.6f);
		NLSound::Play(this, "Swipe1", .8f, .6f);
		Game->Cat->Place(Inside("Bank", 1610, 250) + FVector(0, 0, 110), Game->City->Place("Bank").Yaw + 180);
		Game->City->Puff(Game->Cat->Spot(), FLinearColor(.6f, .56f, .5f), 1.6f);
		Game->Pop(TEXT("Dust, cables and somebody's secret biscuit. And then you're out"));
		Game->PopTime = 4.5f;
	};
}

/** The last fight: Tin and two friends from the alley come round the corner. */
void ANLStory::BringAlley(FVector Near)
{
	PlaceSoul("Tin", Near + FVector(240, 380, 60), -60)->BaseMove = "Idle";
	Away.Add("Tin");
	AFolk* A = Actor("Crew1", "Raccoon", Friendly, Near + FVector(110, 470, 60), -60, FLinearColor(.92f, .80f, .70f));
	A->Wear({ TEXT("HatStraw") });
	A->Title = TEXT("Lid");
	AFolk* B = Actor("Crew2", "Mouse", Friendly, Near + FVector(350, 480, 60), -60, FLinearColor(1, .92f, .80f));
	B->Wear({ TEXT("NeckScarf") });
	B->Title = TEXT("Crumb");
	bAllies = true;
	Repay("Tin");
}

void ANLStory::TickAllies(float Dt)
{
	static const TCHAR* const Names[] = { TEXT("Tin"), TEXT("Crew1"), TEXT("Crew2") };
	// They go for whoever is close to the player and wait beside them otherwise, so that the fight stays in one place
	TArray<AFolk*> Up;
	for (AFolk* E : Foes) { if (IsValid(E) && !E->IsDown() && FVector::Dist2D(E->GetActorLocation(), Game->Cat->Spot()) < 1100) { Up.Add(E); } }
	const FVector Me = Game->Cat->Spot();
	Up.Sort([&Me](const AFolk& A, const AFolk& B) { return FVector::DistSquared(A.GetActorLocation(), Me) < FVector::DistSquared(B.GetActorLocation(), Me); });
	for (int32 i = 0; i < 3; ++i)
	{
		AFolk* F = Cast(Names[i]);
		if (!F)
		{
			continue;
		}
		AllyWait[i] -= Dt;
		const FVector P = F->GetActorLocation();
		F->Post = P;
		F->bFollow = true;
		F->Dash = P; // Steered from here
		AFolk* Foe = Up.Num() ? Up[i % Up.Num()] : nullptr;
		for (AFolk* E : Up) { if (i == 0 && E->bBoss) { Foe = E; } } // Tin wants the alderman himself
		const FVector D = (Foe ? Foe->GetActorLocation() : Me + FRotator(0, i * 120, 0).Vector() * 220) - P;
		const float Reach = !Foe ? 90 : Foe->bBoss ? 215 : 175;
		if (D.Size2D() > Reach - 20 && !F->IsActing())
		{
			// Straight at it, or round whatever is in the way
			FCollisionQueryParams Q(SCENE_QUERY_STAT(AllyFeel), false, F);
			if (Foe) { Q.AddIgnoredActor(Foe); }
			for (const float A : { 0.f, 35.f, -35.f, 70.f, -70.f, 110.f, -110.f })
			{
				FHitResult Hit;
				const FVector Way = FRotator(0, i == 1 ? -A : A, 0).RotateVector(D.GetSafeNormal2D()), Step = P + FVector(0, 0, 4);
				if (GetWorld()->SweepSingleByChannel(Hit, Step, Step + Way * FMath::Min(170.f, float(D.Size2D())), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(24), Q)) { continue; }
				F->GetCharacterMovement()->MaxWalkSpeed = 560;
				F->AddMovementInput(Way);
				break;
			}
		}
		if (!Foe || D.Size2D() > Reach || AllyWait[i] > 0)
		{
			continue;
		}
		AllyWait[i] = FMath::FRandRange(1.7f, 2.4f);
		F->SetActorRotation(FRotator(0, D.Rotation().Yaw, 0));
		F->Act(FMath::RandBool() ? "SwipeL" : "SwipeR");
		NLSound::At(this, "Swipe#", F->GetActorLocation(), .6f);
		if (Foe->Health > Foe->MaxHealth * .15f + 6) // The last blow is the player's
		{
			Foe->Hurt(Foe->bBoss ? 6 : 5, (Me - Foe->GetActorLocation()).GetSafeNormal2D() * 90 + FVector(0, 0, 60), F); // Towards the player, who has been waiting for this
		}
		if (F->BubbleTime <= 0 && FMath::FRand() < .45f) { F->Say(Chatter::Bit(Names[i], TEXT("fight")), 2.8f); }
	}
}

/** The rookie finds the player during a chase, and finds nobody. */
void ANLStory::TickRookie(float Dt)
{
	const APlayerCat* Cat = Game->Cat;
	if (RookieTime > 0)
	{
		AFolk* F = Cast("Rookie");
		const float Was = RookieTime;
		RookieTime -= Dt;
		if (F && Was > 3.4f && RookieTime <= 3.4f)
		{
			F->Say(Chatter::Bit(TEXT("Rookie"), TEXT("lie")), 5);
			F->Act("Talk", 1, 2.5f);
			NLSound::Voice(this, TEXT("Rookie"), TEXT("Scared"), F->GetActorLocation(), 1);
			Game->Town->ClearHeat();
			Repay("Rookie");
			Radio(TEXT("Leo"), Chatter::Scene(TEXT("RookieSaw"))[0].Text);
			AirGap = 4;
		}
		return;
	}
	ChaseTime = Game->Town->Paws() > 1 && !Cat->IsKnockedOut() ? ChaseTime + Dt : 0;
	if (!Helped("Rookie") || IsRepaid("Rookie") || ChaseTime < 14 || Cat->GetVelocity().Size2D() > 950)
	{
		return;
	}
	// Round the corner, in plain view
	const FVector P = Cat->Spot(), Way = FRotator(0, Cat->CameraYaw, 0).Vector();
	for (const float Turn : { 28.f, -28.f, 50.f, -50.f, 0.f }) // To the side, where neither the player nor a friend hides them
	{
		const FVector There = P + FRotator(0, Turn, 0).RotateVector(Way) * (Cat->Car ? 900 : 360);
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(RookieSpot), false, Cat);
		if (GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 40), There + FVector(0, 0, 40), ECC_WorldStatic, Q) || GetWorld()->OverlapBlockingTestByChannel(There + FVector(0, 0, 30), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(45), Q)
			|| !GetWorld()->LineTraceSingleByChannel(Hit, There, There - FVector(0, 0, 220), ECC_WorldStatic, Q))
		{
			continue;
		}
		AFolk* F = PlaceSoul("Rookie", There, (P - There).Rotation().Yaw);
		Away.Add("Rookie");
		F->Say(Chatter::Bit(TEXT("Rookie"), TEXT("see")), 2.4f);
		NLSound::Voice(this, TEXT("Rookie"), TEXT("Ask"), There, .9f);
		RookieTime = 6;
		return;
	}
}

/** Chapter eight and any night after: the sea gives the player back. */
void ANLStory::PipSaves()
{
	const float H = Game->City->Hour;
	if (!Helped("Pip") || Game->Cat->Car || Game->Cat->GetActorLocation().Z > -205 || !(Mission == Tale::Heist || H > 19.5f || H < 6))
	{
		return;
	}
	const FPlace Pier = Game->City->Place("Pier");
	const FVector There = Pier.Pos + FVector(-250, 330, 60);
	Game->Cat->Place(Pier.Pos + FVector(-250, 80, 60), Pier.Yaw);
	PlaceSoul("Pip", There, Pier.Yaw + 180)->BaseMove = "Idle";
	Away.Add("Pip");
	Game->Town->ClearHeat();
	Game->FadeIn(1.4f);
	Repay("Pip");
	Scene(Chatter::Scene(TEXT("PipSave")));
}

void ANLStory::HideInside()
{
	FVector Door = Outside("BrickMid", 10, 0);
	if (const AFolk* M = Cast("Mum")) { Door = M->GetActorLocation(); }
	const float Yaw = Cast("Mum") ? Cast("Mum")->GetActorRotation().Yaw : 0;
	const FVector Ahead = FRotator(0, Yaw, 0).Vector(), Right = FRotator(0, Yaw, 0).RotateVector(FVector::RightVector);
	Game->Town->ClearHeat();
	for (AFolk* F : Game->Town->Folk)
	{
		// They have gone off to look somewhere else
		if (IsValid(F) && F->Side == ESide::Police && !F->bKeep && FVector::Dist(F->GetActorLocation(), Door) < 3500) { F->Destroy(); }
	}
	Game->Save->Kindness.Add(TEXT("HidDay"), Game->Save->Day + 1);
	Repay("Button");
	Game->Cat->Place(Door + Ahead * 200, Yaw + 180);
	PlaceSoul("Button", Door + Right * 95 + Ahead * 20, Yaw)->BaseMove = "Idle";
	Away.Add("Button");
	Game->Cat->Health = FMath::Max(Game->Cat->Health, Game->Cat->MaxHealth * .6f);
	NLSound::Play(this, "Click", .8f, .7f);
	Game->FadeIn(2.2f);
	Scene(Chatter::Scene(TEXT("ButtonHid")));
}

void ANLStory::TickWalk(float Dt)
{
	AFolk* F = Cast("Button");
	const FVector Home = Outside("BrickMid", 100, 0);
	const float Far = F ? FVector::Dist2D(F->GetActorLocation(), Game->Cat->Spot()) : 1e9f;
	if (!F || InMission() || Game->InRun() || Far > 4500)
	{
		// Lost each other. Button knows the way back to the market, if nothing else
		bWalking = false;
		float Yaw = 0;
		const FVector There = SoulSpot("Button", Yaw);
		PlaceSoul("Button", There, Yaw);
		Game->Pop(TEXT("Button has gone back to the market to wait"));
		return;
	}
	const FVector P = F->GetActorLocation(), D = Home - P;
	if (D.Size2D() < 620 && Far < 700)
	{
		bWalking = F->bFollow = false;
		F->Post = P;
		Game->Save->Kindness.Add(TEXT("Button"), 1);
		PlaceSoul("Mum", Outside("BrickMid", 40, -60), Game->City->Place("BrickMid").Yaw);
		Away.Add("Mum");
		Away.Add("Button");
		Scene(Chatter::Scene(TEXT("ButtonHome")));
		Game->SaveGame();
		return;
	}
	if ((HintTime -= Dt) > 0)
	{
		return;
	}
	HintTime = 8.5f;
	const bool bAcross = FMath::Abs(D.X) > FMath::Abs(D.Y);
	const TCHAR* Way = ++Hints % 3 == 0 ? TEXT("walk") : D.Size2D() < 2800 ? TEXT("near") : bAcross ? (D.X < 0 ? TEXT("west") : TEXT("east")) : D.Y < 0 ? TEXT("inland") : TEXT("sea");
	F->Say(Chatter::Bit(TEXT("Button"), Way), 4.5f);
	NLSound::Voice(this, TEXT("Button"), D.Size2D() < 2800 ? TEXT("Happy") : TEXT("Ask"), P, .7f);
}

void ANLStory::TickSouls(float Dt)
{
	if (Game->Screen != EScreen::Play || InScene())
	{
		return;
	}
	if (After)
	{
		const TFunction<void()> Do = MoveTemp(After);
		After = nullptr;
		Do();
		return;
	}
	PipSaves();
	if (InScene())
	{
		return;
	}
	if (bWalking) { TickWalk(Dt); }
	if (bAllies) { TickAllies(Dt); }
	TickRookie(Dt);
	// Somebody holds a door open while the police are about
	FVector Door;
	float Yaw = 0;
	AFolk* M = Cast("Mum");
	if (!bWalking && SafeDoor(Door, Yaw))
	{
		if (!M || !Away.Contains("Mum") || FVector::Dist2D(M->GetActorLocation(), Door) > 1200)
		{
			M = PlaceSoul("Mum", Door, Yaw);
			Away.Add("Mum");
		}
		if (M->BubbleTime <= 0 && FVector::Dist(M->GetActorLocation(), Game->Cat->Spot()) < 1900)
		{
			M->Say(Chatter::Bit(TEXT("Mum"), TEXT("call")), 3.5f);
			M->Act("Meow");
			NLSound::Voice(this, TEXT("Mum"), TEXT("Ask"), M->GetActorLocation(), 1);
		}
	}
	// The music, and whoever stops for it
	AFolk* Player = Cast("Fiddle");
	SongTime -= Dt;
	bNearMusic = false;
	if (Player && !Player->IsHidden())
	{
		const float Far = FVector::Dist(Player->GetActorLocation(), Game->Cat->Spot());
		bNearMusic = Far < 1200 && IsValid(Busk);
		if (IsValid(Busk)) { Busk->SetVolumeMultiplier(Far > 4200 ? .001f : NLSound::Effects * (SongTime > 0 ? 2.2f : 1.4f)); }
		if ((CrowdTime -= Dt) < 0 && Far < 2600)
		{
			CrowdTime = SongTime > 0 ? 2.4f : 14;
			if (FMath::FRand() < .5f && Player->BubbleTime <= 0) { Player->Say(Chatter::Bit(TEXT("Fiddle"), TEXT("play")), 3.5f); }
			AFolk* G = Cast("Dancer");
			if (G && G->BubbleTime <= 0 && G->Mind == EMind::Stand) { G->Say(Chatter::Bit(TEXT("Guard"), TEXT("dance")), 3.5f); }
			for (AFolk* F : Game->Town->Folk)
			{
				if (SongTime > 0 && SongTime < 100 && IsValid(F) && F->Side == ESide::Civilian && F->Mind == EMind::Stroll && !F->bKeep && F->TalkTime <= 0 && FVector::Dist(F->GetActorLocation(), Player->GetActorLocation()) < 1100)
				{
					F->Attend(SongTime);
					F->Act("Dance", 1, SongTime);
					if (FMath::FRand() < .6f) { F->Say(Chatter::Bit(TEXT("Crowd"), TEXT("song")), 3); }
					break;
				}
			}
		}
	}
	// Everybody else keeps their hours, and changes over while nobody is looking
	if ((SoulTime -= Dt) > 0)
	{
		return;
	}
	SoulTime = 1.5f;
	const FVector P = Game->Cat->Spot();
	for (const FSoul& S : Souls())
	{
		AFolk* F = Cast(S.Name);
		float Turn = 0;
		const FVector Spot = SoulSpot(S.Name, Turn);
		if (!F || (bWalking && F->bFollow) || (InMission() && Away.Contains(S.Name)) || FVector::Dist(F->GetActorLocation(), P) < 2600 || FVector::Dist(Spot, P) < 2600)
		{
			continue;
		}
		if (Away.Remove(S.Name) || FVector::Dist2D(F->GetActorLocation(), Spot) > 200) { F = PlaceSoul(S.Name, Spot, Turn); }
		if (F->IsHidden() == SoulIsOut(S.Name)) { ShowSoul(F, SoulIsOut(S.Name)); }
	}
}
