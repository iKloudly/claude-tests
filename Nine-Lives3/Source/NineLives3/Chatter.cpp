// Everyday talk with anybody in town, and the small things there are to use. What is said is data, in Content/Data/chatter.json.
#include "Chatter.h"

#include "Cats.h"
#include "City.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NLGame.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundWave.h"
#include "Story.h"
#include "Town.h"

namespace
{
	struct FBook
	{
		TArray<Chatter::FSaid> People, Things, Bits;
		TMap<FString, TArray<FLine>> Scenes;

		FBook()
		{
			FString Text;
			TSharedPtr<FJsonObject> Data;
			if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/chatter.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
			{
				UE_LOG(LogTemp, Error, TEXT("NL3 cannot read chatter.json"));
				return;
			}
			auto Read = [&Data](const TCHAR* Group, TArray<Chatter::FSaid>& Out)
			{
				for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(Group))
				{
					const TSharedPtr<FJsonObject> O = V->AsObject();
					Chatter::FSaid& S = Out.AddDefaulted_GetRef();
					FString When;
					S.Who = O->GetStringField(TEXT("who"));
					S.Text = O->GetStringField(TEXT("en"));
					O->TryGetStringField(TEXT("mood"), S.Mood);
					O->TryGetStringField(TEXT("gives"), S.Gives);
					O->TryGetStringField(TEXT("when"), When);
					When.ParseIntoArray(S.When, TEXT(" "));
					S.bRare = S.When.Remove(TEXT("rare")) > 0;
				}
			};
			Read(TEXT("people"), People);
			Read(TEXT("things"), Things);
			Read(TEXT("bits"), Bits);
			for (const auto& [Key, V] : Data->GetObjectField(TEXT("scenes"))->Values)
			{
				TArray<FLine>& L = Scenes.Add(FString(Key));
				for (const TSharedPtr<FJsonValue>& R : V->AsArray()) { L.Add({ R->AsObject()->GetStringField(TEXT("who")), R->AsObject()->GetStringField(TEXT("en")) }); }
			}
		}
	};

	const FBook& Book()
	{
		static const FBook B;
		return B;
	}

	/** What can be used, by the names of the models that stand for it. */
	struct FUseKind
	{
		const TCHAR *Mesh, *Kind;
		float Reach;
	};
	const FUseKind UseKinds[] = {
		{ TEXT("SM_Vending"), TEXT("Vending"), 150 }, { TEXT("SM_Fountain"), TEXT("Fountain"), 420 }, { TEXT("SM_bench_wood_a"), TEXT("Bench"), 130 }, { TEXT("SM_Bench"), TEXT("Bench"), 130 },
		{ TEXT("SM_Dumpster"), TEXT("Bin"), 190 }, { TEXT("SM_Mailbox"), TEXT("Mailbox"), 120 }, { TEXT("SM_Phone"), TEXT("Phone"), 150 }, { TEXT("SM_Piano"), TEXT("Piano"), 200 },
		{ TEXT("SM_NoticeBoard"), TEXT("NoticeBoard"), 170 }, { TEXT("SM_CatFlap"), TEXT("CatFlap"), 120 }, { TEXT("SM_Gramophone"), TEXT("Gramophone"), 150 }, { TEXT("SM_Jukebox"), TEXT("Jukebox"), 160 },
		{ TEXT("SM_Claw"), TEXT("Claw"), 150 }, { TEXT("SM_Gumball"), TEXT("Gumball"), 120 }, { TEXT("SM_Booth2"), TEXT("Food"), 230 } };

	int32 PriceOf(const FString& Kind) { return Kind == "Vending" ? 2 : Kind == "Food" ? 3 : Kind == "Fountain" || Kind == "Claw" || Kind == "Gumball" ? 1 : 0; }

	FString PromptOf(const FString& Kind, bool bRecord)
	{
		static const TMap<FString, FString> All = {
			{ TEXT("Vending"), TEXT("Vending machine, $2") }, { TEXT("Fountain"), TEXT("Make a wish, $1") }, { TEXT("Bench"), TEXT("Sit for a bit") }, { TEXT("Bin"), TEXT("Rummage") },
			{ TEXT("Mailbox"), TEXT("Look at the post") }, { TEXT("Phone"), TEXT("Pick up the phone") }, { TEXT("Piano"), TEXT("Play the piano") }, { TEXT("NoticeBoard"), TEXT("Read the notices") },
			{ TEXT("CatFlap"), TEXT("Put your head through") }, { TEXT("Claw"), TEXT("Try the claw, $1") }, { TEXT("Gumball"), TEXT("Turn the handle, $1") }, { TEXT("Food"), TEXT("Buy a fish cake skewer, $3") },
			{ TEXT("Doorbell"), TEXT("Ring the bell") }, { TEXT("Telescope"), TEXT("Look through the telescope") } };
		return Kind == "Gramophone" || Kind == "Jukebox" ? (bRecord ? TEXT("Stop the music") : TEXT("Play some music")) : All.FindRef(Kind);
	}

	/** A sound that may not have been made yet, or else one that has. */
	void Chime(const UObject* World, const TCHAR* Name, const TCHAR* Or, float Volume = .7f, float Pitch = 1)
	{
		const bool bHas = LoadObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/S_%s.S_%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet) != nullptr;
		NLSound::Play(World, bHas ? Name : Or, Volume, Pitch);
	}

	FString KindOf(const AFolk* F)
	{
		if (F->Side == ESide::Friend) { return F->Title; }
		return F->Species.Contains(TEXT("Cat")) ? TEXT("cat") : F->Species == "PoliceDog" ? TEXT("police") : F->Species == "Mouse" ? TEXT("mouse") : F->Species == "Raccoon" ? TEXT("raccoon") : TEXT("dog");
	}
}

const TArray<Chatter::FSaid>& Chatter::People() { return Book().People; }
const TArray<Chatter::FSaid>& Chatter::Things() { return Book().Things; }
TArray<FLine> Chatter::Scene(const FString& Key) { return Book().Scenes.FindRef(Key); }

FString Chatter::Bit(const FString& Who, const FString& When)
{
	TArray<const FSaid*> Fit;
	for (const FSaid& S : Book().Bits) { if (S.Who == Who && S.When.Contains(When)) { Fit.Add(&S); } }
	return Fit.IsEmpty() ? FString() : Fit[FMath::RandHelper(Fit.Num())]->Text;
}

// ------------------------------------------------------------- folk

/** Stops for a chat. Whoever is lying down stays there. */
void AFolk::Attend(float Seconds)
{
	TalkTime = Seconds;
	if (!bLounge)
	{
		ActTime = 0;
	}
}

/** Clothes from the shop, by the names of their models, so that somebody can be told from the crowd. */
void AFolk::Wear(const TArray<FString>& Clothes)
{
	for (const FString& Name : Clothes)
	{
		const bool bNeck = Name.StartsWith(TEXT("Neck"));
		const FName Bone = bNeck ? "neck" : "head";
		const FTransform Fit = bNeck ? FTransform(FRotator(45, 0, 0), FVector(33.5f, 0, 67.5f)) : FTransform(FVector(50, 0, 80));
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(ACity::Kit(Name));
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(GetMesh(), Bone);
		C->SetRelativeTransform(Fit.GetRelativeTransform(Rest(Bone)));
		C->SetCullDistance(9000);
		C->RegisterComponent();
	}
}

// ------------------------------------------------------------- what fits the moment

TSet<FString> ANLGame::Moment(const AFolk* F) const
{
	TSet<FString> T;
	const float H = City->Hour;
	T.Add(H >= 6 && H < 11 ? TEXT("morning") : H >= 11 && H < 14 ? TEXT("noon") : H >= 14 && H < 17.5f ? TEXT("afternoon") : H >= 17.5f && H < 21 ? TEXT("evening") : TEXT("night"));
	if (H < 4) { T.Add(TEXT("late")); }
	if (City->Raining() > .4f) { T.Add(TEXT("rain")); }
	bool bDressed = false;
	for (const FString& W : Cat->Worn) { if (!W.IsEmpty()) { T.Add(W); bDressed = true; } }
	T.Add(bDressed ? TEXT("dressed") : TEXT("bare"));
	const FVector P = Cat->Spot();
	if (Save->bOwnsCar) { T.Add(TEXT("owncar")); }
	if (const ACar* Mine = Story->OwnCar(); Mine && FVector::Dist(Mine->GetActorLocation(), P) < 800) { T.Add(TEXT("car")); }
	const double Now = GetWorld()->GetTimeSeconds();
	for (const auto& [Deed, When] : Deeds) { if (Now - When < (Deed == "drove" ? 60 : 240)) { T.Add(Deed.ToString()); } }
	for (int32 i = 0; i <= Tale::Count; ++i) { T.Add((Save->Mission >= i ? TEXT("from") : TEXT("before")) + FString::FromInt(i)); }
	if (Save->Mission >= Tale::Count) { T.Add(Save->Ending == 1 ? TEXT("shared") : TEXT("kept")); }
	if (Save->Money >= 800) { T.Add(TEXT("rich")); }
	if (Save->Money < 10) { T.Add(TEXT("poor")); }
	if (Cat->Health < Cat->MaxHealth * .45f) { T.Add(TEXT("hurt")); }
	if (Cat->Treat == ETreat::Coffee) { T.Add(TEXT("coffee")); }
	for (const TCHAR* Place : { TEXT("Beach"), TEXT("Market"), TEXT("Park"), TEXT("Pier") }) { if (FVector::Dist2D(City->Place(Place).Pos, P) < 2600) { T.Add(FString(Place).ToLower()); } }
	for (const TCHAR* Name : { TEXT("Munji"), TEXT("Leo") })
	{
		if (const AFolk* B = Story->Cast(Name); B && !B->IsHidden() && FVector::Dist(B->GetActorLocation(), P) < 700) { T.Add(FString(Name).ToLower()); }
	}
	for (const TCHAR* Key : { TEXT("Tin"), TEXT("Fiddle"), TEXT("Voice"), TEXT("Rookie"), TEXT("Button"), TEXT("Pip") }) { if (!Story->Stage(Key)) { T.Add(FString(TEXT("not")) + Key); } }
	if (F && F->bShopping) { T.Add(TEXT("bags")); }
	return T;
}

/** A line that suits the moment and has not been heard yet. Only asks for lines about one thing, such as being asleep. */
const Chatter::FSaid* ANLGame::Fresh(const TArray<Chatter::FSaid>& All, const FString& Who, TSet<FString> Now, const FString& Only, float RareOdds)
{
	const bool bRare = FMath::FRand() < RareOdds;
	if (!Only.IsEmpty()) { Now.Add(Only); }
	for (int32 Try = 0; Try < 3; ++Try) // Rare ones, the rest, and the rest all over again
	{
		if (Try == 0 && !bRare) { continue; }
		TArray<const Chatter::FSaid*> Fit;
		float Sum = 0;
		for (const Chatter::FSaid& S : All)
		{
			if (S.Who != Who || S.bRare != (Try == 0) || (!Only.IsEmpty() && !S.When.Contains(Only)) || S.When.ContainsByPredicate([&Now](const FString& W) { return !Now.Contains(W); })) { continue; }
			Fit.Add(&S);
		}
		if (Try == 2)
		{
			for (const Chatter::FSaid* S : Fit) { if (S != LastSaid || Fit.Num() == 1) { Heard.Remove(S); } }
		}
		Fit.RemoveAll([this](const Chatter::FSaid* S) { return Heard.Contains(S); });
		for (const Chatter::FSaid* S : Fit) { Sum += 1 + 2 * S->When.Num(); } // What fits exactly comes up more often
		Sum *= FMath::FRand();
		for (const Chatter::FSaid* S : Fit)
		{
			if ((Sum -= 1 + 2 * S->When.Num()) <= 0 || S == Fit.Last())
			{
				Heard.Add(S);
				LastSaid = S;
				return S;
			}
		}
	}
	return nullptr;
}

// ------------------------------------------------------------- talking to anybody

/** Whoever would answer if the player said something now. */
AFolk* ANLGame::Resident() const
{
	if (Cat->Car || Cat->IsSneaking() || Cat->IsClimbing() || Cat->IsAiming() || Town->Paws() > 0 || InRun() || FishState || Story->InScene())
	{
		return nullptr; // Creeping up on somebody is for their pockets
	}
	const FVector P = Cat->GetActorLocation(), Ahead = Cat->GetActorForwardVector();
	auto Score = [&](const AActor* A)
	{
		const FVector D = A->GetActorLocation() - P;
		return FMath::Abs(D.Z) > 130 ? 1e9f : float(D.Size2D() - 80 * (D.GetSafeNormal2D() | Ahead));
	};
	AFolk* Best = nullptr;
	float Least = 1e8f;
	for (AFolk* F : Town->Folk)
	{
		if (!IsValid(F) || F->IsDown() || F->IsHidden() || F->Ride || F->bFollow || FVector::Dist2D(F->GetActorLocation(), P) > 190 || Score(F) > Least)
		{
			continue;
		}
		const bool bCalm = F->Mind == EMind::Stand || F->Mind == EMind::Stroll || F->Mind == EMind::Patrol;
		const bool bCivil = F->Side == ESide::Civilian && !F->bKeep && F != Victim && F != Racer && F != Thief;
		const bool bPatrol = F->Side == ESide::Police && !F->bKeep;
		static const TArray<FString> Hosts = { TEXT("Olive"), TEXT("Mabel"), TEXT("Wrench"), TEXT("Bit"), TEXT("Rocco") };
		const bool bHost = F->Side == ESide::Friend && !Story->InMission() && Hosts.Contains(F->Title);
		if (bCalm && (bCivil || bPatrol || bHost))
		{
			Best = F;
			Least = Score(F);
		}
	}
	if (!Best || Town->NearestCar(P, 130)) // Anything that was on this key before still is
	{
		return nullptr;
	}
	for (const TCHAR* Name : { TEXT("Munji"), TEXT("Leo") })
	{
		if (const AFolk* B = Story->Cast(Name); B && !B->IsHidden() && FVector::Dist(B->GetActorLocation(), P) < 175 && Score(B) < Least) { return nullptr; }
	}
	for (TActorIterator<AProp> It(GetWorld()); It; ++It)
	{
		if (It->Kind == "CardBox" && FVector::Dist(It->GetActorLocation(), P) < 130) { return nullptr; }
	}
	return Best;
}

void ANLGame::Greet(AFolk* F)
{
	if (TalkWait > 0)
	{
		return;
	}
	TalkWait = 1.1f;
	Answering = F;
	F->Attend(7);
	F->BubbleTime = FMath::Min(F->BubbleTime, .1f);
	if (Cat->GetVelocity().Size2D() < 60) { Cat->Act("Talk", 1, .7f); }
	NLSound::Voice(this, TEXT("You"), TEXT("Ask"), Cat->Spot(), .5f);
}

void ANLGame::Answer(AFolk* F)
{
	const FString Who = KindOf(F);
	const bool bAsleep = F->bLounge && F->BaseMove == "Sleep", bHost = F->Side == ESide::Friend;
	const int32 Asked = ++F->Asked;
	const bool bGift = Asked == 7 && !bAsleep && !bHost;
	const Chatter::FSaid* S = Fresh(Chatter::People(), Who, Moment(F), bAsleep ? TEXT("asleep") : bGift ? TEXT("gift") : Asked > 3 && Asked % 3 && (Asked < 9 || Asked % 4 == 0) ? TEXT("tired") : FString(), Asked > 3 ? 0 : .06f);
	if (!S)
	{
		return;
	}
	const float Seconds = FMath::Clamp(2.2f + S->Text.Len() * .045f, 3.f, 7.f);
	F->Attend(Seconds + .4f);
	F->Say(S->Text, Seconds);
	if (!bAsleep) { F->Act("Talk", 1, FMath::Min(2.4f, Seconds * .5f)); }
	NLSound::Voice(this, bHost ? F->Title : F->Species, *S->Mood, F->GetActorLocation(), .8f);
	if (bGift)
	{
		Give(TEXT("Candy"));
		Pop(TEXT("A sweet, for the bag"));
	}
	UE_LOG(LogTemp, Display, TEXT("NL3 %s said: %s"), *Who, *S->Text);
}

// ------------------------------------------------------------- things to use

/** Finds everything in town that does something. */
void ANLGame::FindThings()
{
	Things.Reset();
	auto Add = [this](const FString& Kind, FVector At, float Reach, UInstancedStaticMeshComponent* Set, AActor* Loose)
	{
		if (!Things.ContainsByPredicate([&](const FThing& T) { return T.Kind == Kind && FVector::Dist(T.At, At) < (Kind == "Bench" ? 130 : 60); })) // Benches have a finer one on top
		{
			FThing& T = Things.AddDefaulted_GetRef();
			T.Kind = Kind;
			T.At = At;
			T.Reach = Reach;
			T.Set = Set;
			T.Loose = Loose;
		}
	};
	TInlineComponentArray<UInstancedStaticMeshComponent*> Sets(City);
	for (const FUseKind& K : UseKinds)
	{
		for (UInstancedStaticMeshComponent* S : Sets)
		{
			if (!S->GetStaticMesh() || S->GetStaticMesh()->GetName() != K.Mesh) { continue; }
			const FVector Middle = S->GetStaticMesh()->GetBounds().Origin;
			for (int32 i = 0; i < S->GetInstanceCount(); ++i)
			{
				FTransform T;
				S->GetInstanceTransform(i, T, true);
				const FVector M = T.TransformPosition(Middle);
				const int32 Was = Things.Num();
				Add(K.Kind, FVector(M.X, M.Y, T.GetLocation().Z), K.Reach, S, nullptr);
				if (Things.Num() > Was)
				{
					Things.Last().Root = T.GetLocation();
					Things.Last().Front = FCString::Strcmp(K.Mesh, TEXT("SM_bench_wood_a")) ? T.GetRotation().GetForwardVector() : -T.GetRotation().GetRightVector() * T.GetScale3D().Z; // That one was made sideways
				}
			}
		}
	}
	for (TActorIterator<AProp> It(GetWorld()); It; ++It) { if (It->Kind == "Bin") { Add(TEXT("Bin"), It->GetActorLocation(), 110, nullptr, *It); } }
	for (const TCHAR* House : { TEXT("BrickMid"), TEXT("HouseSky"), TEXT("BrickTall"), TEXT("HouseMint"), TEXT("BrickLow"), TEXT("HouseCoral"), TEXT("HouseSand"), TEXT("DecoGold"), TEXT("DecoTeal") })
	{
		Add(TEXT("Doorbell"), Story->Inside(House, -40, 75) - FVector(0, 0, 60), 125, nullptr, nullptr);
	}
	if (!Telescope)
	{
		const FVector P = City->Place("Pier").Pos + FVector(240, -480, 0); // Away from those who fish
		FHitResult Hit;
		GetWorld()->LineTraceSingleByChannel(Hit, P + FVector(0, 0, 200), P - FVector(0, 0, 300), ECC_WorldStatic);
		Telescope = GetWorld()->SpawnActor<AStaticMeshActor>(Hit.bBlockingHit ? Hit.ImpactPoint : P, FRotator(0, 90, 0));
		Telescope->SetMobility(EComponentMobility::Movable);
		Telescope->GetStaticMeshComponent()->SetStaticMesh(ACity::Kit("RoofScope"));
	}
	Add(TEXT("Telescope"), Telescope->GetActorLocation(), 140, nullptr, nullptr);
	TMap<FString, int32> Sums;
	for (const FThing& T : Things) { ++Sums.FindOrAdd(T.Kind); }
	FString Text;
	for (const auto& [Kind, N] : Sums) { Text += FString::Printf(TEXT("%s %d, "), *Kind, N); }
	UE_LOG(LogTemp, Display, TEXT("NL3 things to use: %s"), *Text);
}

/** The thing in front of the player, or -1. */
int32 ANLGame::ThingNear() const
{
	if (Cat->Car || Cat->bBoxed || Cat->IsClimbing() || Cat->IsAiming() || InRun() || FishState || Save->Mission == 0 || Town->Paws() > 0 || Story->InScene() || Resting >= 0)
	{
		return -1;
	}
	const FVector P = Cat->GetActorLocation(), Ahead = Cat->GetActorForwardVector();
	int32 Best = -1;
	float Least = 1e9f;
	for (int32 i = 0; i < Things.Num(); ++i)
	{
		const FThing& T = Things[i];
		if (FVector::DistSquared2D(T.At, P) > FMath::Square(T.Reach + 60)) { continue; }
		const FVector At = T.Loose.IsValid() ? T.Loose->GetActorLocation() : T.At, D = At - P;
		if (D.Size2D() > T.Reach || D.Z > 60 || D.Z < -140 || (D.Size2D() > 50 && (D.GetSafeNormal2D() | Ahead) < .25f) || D.Size2D() > Least || (T.Kind == "Vending" && (D | T.Front) > 0)) { continue; }
		bool bThere = T.Loose.IsValid() || (!T.Set.IsValid() && T.Kind != "Bin");
		for (int32 k = 0; T.Set.IsValid() && !bThere && k < T.Set->GetInstanceCount(); ++k) // A car may have taken it along
		{
			FTransform Q;
			bThere = T.Set->GetInstanceTransform(k, Q, true) && Q.GetLocation().Equals(T.Root, 5);
		}
		if (T.Kind == "Bench")
		{
			for (const AFolk* F : Town->Folk) { bThere &= !IsValid(F) || F->IsHidden() || !F->bLounge || FVector::Dist2D(F->GetActorLocation(), At) > 150; }
		}
		if (bThere)
		{
			Best = i;
			Least = D.Size2D();
		}
	}
	return Best;
}

FString ANLGame::ThingPrompt(int32 i) const
{
	return PromptOf(Things[i].Kind, bRecord);
}

void ANLGame::UseThing(int32 Index)
{
	FThing& T = Things[Index];
	const FString Kind = T.Kind;
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < ThingWait)
	{
		return;
	}
	ThingWait = Now + .7;
	const int32 Price = PriceOf(Kind);
	if (Save->Money < Price)
	{
		NLSound::Play(this, "Bad", .5f);
		Pop(Kind == "Vending" ? TEXT("No money. You could swear the machine sighed") : TEXT("Your pockets are empty. Even the fluff has left"));
		return;
	}
	Save->Money -= Price;
	// Bins need time to fill up again, and people do not like their bell being played with
	const bool bAgain = Now < T.Ready;
	T.Uses = bAgain ? T.Uses + 1 : 1;
	FString Only;
	if (Kind == "Bin")
	{
		const bool bLost = Story->Stage(TEXT("Fiddle")) == 2 && !Count(TEXT("Sheet music")) && FVector::Dist2D(T.At, City->Place("Market").Pos) < 5200;
		Only = bAgain ? TEXT("empty") : bLost && ++Rummaged >= 2 ? TEXT("sheet") : TEXT("");
		T.Ready = bAgain ? T.Ready : Now + 240;
	}
	else if (Kind == "Doorbell")
	{
		Only = T.Uses >= 3 ? TEXT("empty") : TEXT("");
		T.Ready = Now + 25;
	}
	else if (Kind == "Gramophone" || Kind == "Jukebox")
	{
		bRecord = !bRecord;
		RecordAt = T.At;
		Only = bRecord ? TEXT("") : TEXT("off");
	}
	TSet<FString> Fits = Moment(nullptr);
	const Chatter::FSaid* S = Fresh(Chatter::Things(), Kind, Fits, Only, .12f);
	if (!S)
	{
		return;
	}
	const FVector D = T.At - Cat->GetActorLocation();
	Cat->SetActorRotation(FRotator(0, D.Rotation().Yaw, 0));
	if (Kind == "Bench")
	{
		// Up on the seat, looking the way it faces
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(BenchSeat), false, Cat);
		GetWorld()->LineTraceSingleByChannel(Hit, T.At + FVector(0, 0, 160), T.At, ECC_WorldStatic, Q);
		const FVector Up = (Hit.bBlockingHit ? Hit.ImpactPoint : T.At + FVector(0, 0, 45)) + FVector(0, 0, 50) + T.Front.GetSafeNormal2D() * 12; // Clear of the backrest
		Cat->SetActorLocationAndRotation(Up, T.Front.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Cat->GetCharacterMovement()->StopMovementImmediately();
		// The box that stops people is higher than the planks of the finer bench
		const float Seat = T.Set.IsValid() && T.Set->GetStaticMesh()->GetName() == "SM_bench_wood_a" ? 44.6f * T.Front.Size() : 48;
		Cat->GetMesh()->SetRelativeLocation(FVector(0, 0, -47 - FMath::Clamp(Up.Z - 50 - T.At.Z - Seat, 0.f, 60.f)));
		Cat->Act("Sit", 1, 600);
		Resting = 0;
		RestAt = Cat->GetActorLocation();
	}
	else if (Kind == "Piano" || Kind == "Bin" || Kind == "Claw") { Cat->Act("SwipeL", .8f); }
	else if (Kind == "Doorbell") { Cat->Act("SwipeR", .8f); }
	else if (Kind == "Telescope" || Kind == "NoticeBoard" || Kind == "Phone" || Kind == "CatFlap") { Cat->Act("Sit", 1, 2.2f); }
	static const TMap<FString, TPair<const TCHAR*, const TCHAR*>> Sounds = {
		{ TEXT("Vending"), { TEXT("Vend"), TEXT("Coin") } }, { TEXT("Fountain"), { TEXT("Splash"), TEXT("Coin") } }, { TEXT("Doorbell"), { TEXT("Bell"), TEXT("Click") } }, { TEXT("Phone"), { TEXT("Dial"), TEXT("Click") } },
		{ TEXT("Piano"), { TEXT("Piano"), TEXT("Pick") } }, { TEXT("Food"), { TEXT("Coin"), TEXT("Coin") } }, { TEXT("Claw"), { TEXT("Vend"), TEXT("Coin") } }, { TEXT("Gumball"), { TEXT("Vend"), TEXT("Coin") } }, { TEXT("Bin"), { TEXT("Swipe1"), TEXT("Swipe1") } } };
	const auto* Snd = Sounds.Find(Kind);
	Chime(this, Snd ? Snd->Key : TEXT("Click"), Snd ? Snd->Value : TEXT("Click"));
	if (S->Gives == "heal") { Cat->Health = FMath::Min(Cat->MaxHealth, Cat->Health + 20); }
	else if (S->Gives.StartsWith(TEXT("+"))) { Earn(FCString::Atoi(*S->Gives + 1)); }
	else if (!S->Gives.IsEmpty())
	{
		const bool bTwo = S->Gives.StartsWith(TEXT("2 "));
		Give(bTwo ? S->Gives.RightChop(2) : S->Gives, bTwo ? 2 : 1);
	}
	Pop(S->Text);
	PopTime = FMath::Clamp(2 + S->Text.Len() * .05f, 3.4f, 7.f);
	UE_LOG(LogTemp, Display, TEXT("NL3 %s: %s"), *Kind, *S->Text);
	if (Kind == "Vending" && !Story->InMission())
	{
		Story->VoiceCoin(T.At);
	}
}

// ------------------------------------------------------------- every frame

void ANLGame::TickChatter(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const float H = City->Hour;
	if (LastHour >= 0 && H < LastHour - 6) { ++Save->Day; }
	LastHour = H;
	// What the town has seen the player do lately
	int32 Fish = 0;
	for (const auto& [Name, N] : Save->Caught) { Fish += N; }
	const int32 Sums[3] = { Cat->Damage, Cat->Defeated, Fish };
	const FName Names[3] = { "broke", "fought", "fished" };
	for (int32 i = 0; i < 3; ++i)
	{
		if (DeedSums[i] >= 0 && Sums[i] > DeedSums[i]) { Deeds.Add(Names[i], Now); }
		DeedSums[i] = Sums[i];
	}
	if (Town->Paws() > 0) { Deeds.Add("chased", Now); }
	if (Cat->Car) { Deeds.Add("drove", Now); }

	if ((TalkWait -= Dt) < .62f && Answering.IsValid())
	{
		AFolk* F = Answering.Get();
		Answering = nullptr;
		if (!F->IsDown() && F->Mind != EMind::Flee && Town->Paws() == 0) { Answer(F); }
	}
	if (Resting >= 0)
	{
		Resting += Dt;
		Cat->Health = FMath::Min(Cat->MaxHealth, Cat->Health + 4 * Dt);
		const FCatInput& I = Cat->Input;
		if ((Resting > .4f && (!I.Move.IsNearlyZero() || I.bJump || I.bAttack || I.bDodge)) || Cat->Car || FVector::Dist2D(Cat->GetActorLocation(), RestAt) > 50 || Cat->HurtTime < .1f || Story->InScene() || !Cat->IsActing())
		{
			Resting = -1;
			Cat->GetMesh()->SetRelativeLocation(FVector(0, 0, -47));
			if (Cat->IsActing()) { Cat->Act("Idle", 1, .01f); }
		}
	}
}

/** A new save knows nothing of the last one. */
void ANLGame::ForgetChatter()
{
	LastHour = Resting = -1;
	Cat->GetMesh()->SetRelativeLocation(FVector(0, 0, -47));
	Deeds.Reset();
	Answering = nullptr;
	Rummaged = 0;
	for (int32& N : DeedSums) { N = -1; }
	FindThings();
}
