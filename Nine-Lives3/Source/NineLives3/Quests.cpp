// Side quests and the neighbours in them. The quests themselves are data, in Content/Data/quests.json.
#include "Story.h"

#include "Cats.h"
#include "City.h"
#include "Dom/JsonObject.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NLGame.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Town.h"

namespace
{
	struct FNeighbour
	{
		const TCHAR* Name;
		const TCHAR* Species;
		FLinearColor Tint;
		const TCHAR* Place;
		float Out, Along; // From the front door: into the street, and to its right
		const TCHAR* Evening = nullptr; // Where they go once it gets dark
		float EveOut = 0, EveAlong = 0;
	};

	const FNeighbour Neighbours[] = {
		{ TEXT("Tofu"), TEXT("Tofu"), FLinearColor::White, TEXT("HouseSky"), 120, 260, TEXT("DecoTeal"), 120, -240 },
		{ TEXT("Hotteok"), TEXT("Hotteok"), FLinearColor::White, TEXT("BrickLow"), 120, -240 },
		{ TEXT("Potato"), TEXT("Potato"), FLinearColor::White, TEXT("HouseSand"), 120, 240 },
		{ TEXT("Beanie"), TEXT("Raccoon"), FLinearColor(.82f, .86f, .95f), TEXT("OfficeB"), 120, 300, TEXT("Arcade"), 130, -330 },
		{ TEXT("Mochi"), TEXT("Mochi"), FLinearColor::White, TEXT("DecoPink"), 120, -260, TEXT("Arcade"), 130, 330 },
		{ TEXT("Barley"), TEXT("Barley"), FLinearColor::White, TEXT("DecoTeal"), 120, 260 },
		{ TEXT("Tuna"), TEXT("Tuna"), FLinearColor::White, TEXT("HouseCoral"), 120, 240, TEXT("MilkBar"), 120, 300 },
		{ TEXT("Sundae"), TEXT("Sundae"), FLinearColor::White, TEXT("HouseMint"), 120, 240 } };

	bool IsBuddy(const FString& Name) { return Name == "Munji" || Name == "Leo"; }
}

FVector ANLStory::Outside(const FString& Place, float Out, float Along) const
{
	return Inside(Place, -160 - Out, Along);
}

void ANLStory::PlaceNeighbours()
{
	for (ACar* C : QuestCars)
	{
		if (IsValid(C) && !C->Driver)
		{
			C->Destroy();
		}
	}
	QuestCars.Reset();
	for (const FNeighbour& N : Neighbours)
	{
		if (!Cast(N.Name))
		{
			Actor(N.Name, N.Species, int32(ESide::Friend), Outside(N.Place, N.Out, N.Along), Game->City->Place(N.Place).Yaw, N.Tint);
		}
	}
	Regular("Matcha");
	Regular("Latte");
}

/** Whoever was called away for a scene goes back to their own spot, while nobody is looking. */
void ANLStory::SendHome()
{
	if (InScene() || InMission() || (HomeTime -= GetWorld()->GetDeltaSeconds()) > 0)
	{
		return;
	}
	HomeTime = 2;
	auto Back = [this](AFolk* F, const FVector& Spot, float Yaw)
	{
		const FVector P = Game->Cat->Spot();
		if (F && !F->bFollow && !F->IsDown() && FVector::Dist(F->GetActorLocation(), Spot) > 300 && FVector::Dist(F->GetActorLocation(), P) > 3000 && FVector::Dist(Spot, P) > 2000)
		{
			F->Post = Spot;
			F->SetActorLocationAndRotation(Spot, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
			F->GetCharacterMovement()->StopMovementImmediately();
		}
	};
	for (const FNeighbour& N : Neighbours)
	{
		const bool bOut = N.Evening && (Game->City->Hour > 18.5f || Game->City->Hour < 1);
		const TCHAR* Place = bOut ? N.Evening : N.Place;
		Back(Cast(N.Name), Outside(Place, bOut ? N.EveOut : N.Out, bOut ? N.EveAlong : N.Along), Game->City->Place(Place).Yaw);
	}
	if (Cast("Matcha")) { Back(Cast("Matcha"), Inside("MilkBar", 200, 330), 90); }
	if (Cast("Latte")) { Back(Cast("Latte"), Outside("MilkBar", 120, -150), -90); }
}

/** Matcha studies by the cafe window. Latte works up his courage outside the other one, clear of the milk round. */
AFolk* ANLStory::Regular(const FString& Name)
{
	const bool bMatcha = Name == "Matcha";
	AFolk* F = Actor(Name, Name, int32(ESide::Friend), bMatcha ? Inside("MilkBar", 200, 330) : Outside("MilkBar", 120, -150), bMatcha ? 90 : -90);
	F->BaseMove = bMatcha ? "Sit" : "Idle";
	return F;
}

/** Makes sure that everyone who speaks is standing by. */
void ANLStory::Arrange(const TArray<FLine>& L)
{
	Extras.Reset();
	for (const FLine& Q : L)
	{
		if (Q.Who.IsEmpty() || Q.Who == "You" || Extras.Contains(Q.Who))
		{
			continue;
		}
		AFolk* F = Cast(Q.Who);
		if (!F)
		{
			const FVector P = Game->Cat->Spot();
			F = IsBuddy(Q.Who) ? Buddy(Q.Who, P, 0, false) : Q.Who == "Olive" ? Actor("Olive", "TownCat", int32(ESide::Friend), P, 0, FLinearColor(.80f, .72f, .95f)) : Regular(Q.Who);
		}
		if (F->BaseMove == "Sleep")
		{
			F->BaseMove = "Idle";
		}
		Show(F);
		if (Extras.IsEmpty() && FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) > 420)
		{
			StandBy(F, 0);
		}
		Extras.Add(Q.Who); // Gather places everyone after the first
	}
}

void ANLStory::Company(const TArray<FString>& Names)
{
	for (const TCHAR* Name : { TEXT("Matcha"), TEXT("Latte") })
	{
		if (AFolk* F = Cast(Name))
		{
			const bool bCome = Names.Contains(Name);
			if (F->bFollow && !bCome)
			{
				Show(F);
				F->Post = F->GetActorLocation();
			}
			if (bCome)
			{
				F->BaseMove = "Idle";
			}
			F->bFollow = bCome;
		}
	}
}

/** Calls on several neighbours in any order. Each one has a line to say. */
FStep ANLStory::Visit(const FString& Goal, const TArray<FLine>& Said, bool bCars)
{
	FStep S;
	S.Goal = Goal;
	S.Prompt = TEXT("Talk");
	S.Hold = .001f;
	S.Reach = 230;
	S.Need = Said.Num();
	S.Begin = [this, Said, bCars]
	{
		Seen.Reset();
		HornTime = 0;
		for (int32 i = 0; bCars && i < Said.Num(); ++i)
		{
			const AFolk* F = Cast(Said[i].Who);
			const FNeighbour* N = nullptr;
			for (const FNeighbour& Q : Neighbours) { if (Said[i].Who == Q.Name) { N = &Q; } }
			if (F && N)
			{
				const FVector Kerb = Outside(N->Place, 245, N->Along) - FVector(0, 0, 70);
				ClearStreet(Kerb, 700);
				static const TCHAR* Kinds[] = { TEXT("Compact"), TEXT("Van"), TEXT("Compact") };
				ACar* C = Game->Town->AddCar(Kinds[i % 3], Kerb, Game->City->Place(N->Place).Yaw + 90, FLinearColor(.95f, .55f + .1f * i, .20f));
				C->bKeep = true;
				QuestCars.Add(C);
			}
		}
	};
	auto Next = [this, Said]
	{
		int32 Best = -1;
		float Least = 1e12f;
		for (int32 i = 0; i < Said.Num(); ++i)
		{
			const AFolk* F = Seen.Contains(i) ? nullptr : Cast(Said[i].Who);
			const float D = F ? FVector::DistSquared(F->GetActorLocation(), Game->Cat->Spot()) : 1e12f;
			if (D < Least)
			{
				Least = D;
				Best = i;
			}
		}
		return Best;
	};
	S.Where = [this, Said, Next] { const int32 i = Next(); return i < 0 ? Game->Cat->Spot() : Cast(Said[i].Who)->GetActorLocation(); };
	S.Got = [this] { return Seen.Num(); };
	S.Done = [this, Said, Next]
	{
		if (InScene())
		{
			return false;
		}
		if (QuestCars.Num() && (HornTime -= GetWorld()->GetDeltaSeconds()) < 0)
		{
			HornTime = 1.1f;
			const int32 i = FMath::RandHelper(QuestCars.Num());
			if (!Seen.Contains(i) && IsValid(QuestCars[i]) && FVector::Dist(QuestCars[i]->GetActorLocation(), Game->Cat->Spot()) < 5000)
			{
				QuestCars[i]->Honk();
			}
		}
		if (bTaken)
		{
			bTaken = false;
			if (const int32 i = Next(); i >= 0)
			{
				Seen.Add(i);
				Scene({ Said[i] });
			}
			return false;
		}
		return Seen.Num() >= Said.Num();
	};
	S.Cheat = [this, S] { Game->Cat->Place(S.Where() + FVector(110, 0, 10), 180); bTaken = true; };
	return S;
}

void ANLStory::LoadQuests()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/quests.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 cannot read quests.json"));
		return;
	}
	int32 Turn = 0; // Shares the errands out between the neighbours
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("quests")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FQuest Q;
		Q.Id = O->GetStringField(TEXT("id"));
		O->TryGetStringField(TEXT("after"), Q.After);
		Q.M.Title = O->GetObjectField(TEXT("title"))->GetStringField(TEXT("en"));
		Q.M.Giver = O->GetStringField(TEXT("giver"));
		Q.M.Pay = O->GetIntegerField(TEXT("pay"));
		Q.M.Start = FVector::ZeroVector;
		for (const TSharedPtr<FJsonValue>& W : O->GetArrayField(TEXT("steps")))
		{
			const TSharedPtr<FJsonObject> T = W->AsObject();
			const FString Kind = T->GetStringField(TEXT("kind"));
			const TSharedPtr<FJsonObject>* G = nullptr;
			const FString Goal = T->TryGetObjectField(TEXT("goal"), G) ? (*G)->GetStringField(TEXT("en")) : FString();
			FString Place;
			T->TryGetStringField(TEXT("place"), Place);
			int32 Seconds = 20;
			T->TryGetNumberField(TEXT("seconds"), Seconds);
			TArray<FLine> L;
			const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
			const bool bVisit = T->TryGetArrayField(TEXT("said"), Rows);
			if (bVisit || T->TryGetArrayField(TEXT("lines"), Rows))
			{
				for (const TSharedPtr<FJsonValue>& R : *Rows)
				{
					FString Who;
					if (!R->AsObject()->TryGetStringField(TEXT("who"), Who))
					{
						Who = Neighbours[Turn++ % UE_ARRAY_COUNT(Neighbours)].Name;
					}
					Q.bMunji |= Who == "Munji";
					L.Add({ Who == "Player" ? FString(TEXT("You")) : Who, R->AsObject()->GetStringField(TEXT("en")) });
				}
			}
			TFunction<FVector()> Where = [this, Place]
			{
				if (Place == "Beach") { return Game->City->Place("Beach").Pos + FVector(0, 0, 60); }
				if (Place == "Campus") { return Outside("OfficeA", 150, 0); } // The exam hall
				const AFolk* F = Cast(Place == "Cafe" ? FString(TEXT("Matcha")) : Place);
				return F ? F->GetActorLocation() : Outside("MilkBar", 150, 0);
			};
			FStep S;
			TArray<FString> With;
			if (Kind == "talk")
			{
				S = Talk(L, [this, L] { Arrange(L); });
			}
			else if (bVisit)
			{
				S = Visit(Goal, L, Kind == "hush");
			}
			else if (Kind == "go")
			{
				S = Go(Goal, Where, 260, [this, bNight = Place == "Beach"] { if (bNight) { Game->City->SetHour(21); Game->City->SetRain(0, true); Game->FadeIn(1.5f); } });
			}
			else if (Kind == "rush")
			{
				S = Go(Goal, Where, 400);
				S.Limit = Seconds;
			}
			else if (Kind == "drive")
			{
				S = Go(Goal, Where, 1500, [this] { Game->City->SetHour(21); Game->City->SetRain(0, true); Game->FadeIn(1.5f); });
				With = { "Matcha", "Latte" };
			}
			else if (Kind == "walk")
			{
				S.Goal = Goal;
				S.Need = 5;
				S.Begin = [this] { Count = 0; };
				S.Where = [this] { return Game->Town->CornerAt(2, 2, Count % 4); };
				S.Got = [this] { return Count; };
				S.Done = [this]
				{
					Count += FVector::Dist2D(Game->Town->CornerAt(2, 2, Count % 4), Game->Cat->Spot()) < 420;
					return Count >= 5;
				};
				S.Cheat = [this] { Game->Cat->Place(Game->Town->CornerAt(2, 2, Count % 4), 0); };
				With = { "Matcha", "Latte" };
			}
			else // Sitting and waiting: stay put and enjoy it
			{
				S.Goal = Goal;
				S.Need = Seconds;
				S.Begin = [this] { Rest = 0; };
				S.Got = [this] { return int32(Rest); };
				S.Done = [this, Seconds]
				{
					Rest += Game->Cat->Car || Game->Cat->GetVelocity().Size() > 60 ? 0 : GetWorld()->GetDeltaSeconds();
					return Rest >= Seconds;
				};
				S.Cheat = [this] { Rest += 5; };
				With = Kind == "sit" ? TArray<FString>{ "Matcha", "Latte" } : TArray<FString>{ "Latte" };
			}
			S.Begin = [this, With, First = S.Begin] { Company(With); if (First) { First(); } };
			Q.M.Steps.Add(S);
		}
		Quests.Add(MoveTemp(Q));
	}
}

const FMission* ANLStory::Current() const
{
	return Mission >= 0 ? &Missions[Mission] : Quest >= 0 ? &Quests[Quest].M : nullptr;
}

bool ANLStory::QuestDone(int32 i) const
{
	return Game->Save->Quests.Contains(Quests[i].Id);
}

bool ANLStory::QuestOpen(int32 i) const
{
	const int32 N = Game->Save->Mission;
	return N >= Tale::Dogs && !QuestDone(i) && (Quests[i].After.IsEmpty() || Game->Save->Quests.Contains(Quests[i].After))
		&& !(Quests[i].bMunji && (N == Tale::Rescue || N == Tale::Winter)); // She is not there to join in
}

void ANLStory::StartQuest(int32 Index)
{
	Quest = Index;
	At = 0;
	Game->Save->Tracked = Quests[Index].Id;
	NLSound::Play(this, "Pick", .8f);
	Game->Banner(Quests[Index].M.Title, TEXT("Side quest"));
	BeginStep();
}

/** The quest that somebody within reach would like to start. */
int32 ANLStory::QuestNear() const
{
	if (InMission() || Game->InRun() || Game->Cat->Car)
	{
		return -1;
	}
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		const AFolk* F = QuestOpen(i) ? Cast(Quests[i].M.Giver) : nullptr;
		// Munji and Leo are always close by, so they only ask after some attention. Otherwise nobody could pet them
		if (F && !F->IsHidden() && FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) < 230 && (!IsBuddy(Quests[i].M.Giver) || SincePet < 9))
		{
			return i;
		}
	}
	return -1;
}

/** Where the marker points between missions: the side quest the player picked, or the story. */
bool ANLStory::Lead(FVector& Out) const
{
	if (InMission() || Game->InRun())
	{
		return false;
	}
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		if (Quests[i].Id == Game->Save->Tracked && QuestOpen(i))
		{
			if (const AFolk* F = Cast(Quests[i].M.Giver))
			{
				Out = F->GetActorLocation();
				return true;
			}
		}
	}
	return NextStart(Out);
}

FString ANLStory::LeadName() const
{
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		if (Quests[i].Id == Game->Save->Tracked && QuestOpen(i))
		{
			return Quests[i].M.Giver;
		}
	}
	return Missions.IsValidIndex(Game->Save->Mission) ? Missions[Game->Save->Mission].Giver : FString();
}

// ------------------------------------------------------------- everyday talk

void ANLStory::LoadChats()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/neighbours.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 cannot read neighbours.json"));
		return;
	}
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("neighbours")))
	{
		TArray<FChat>& All = Chats.Add(V->AsObject()->GetStringField(TEXT("name")));
		for (const TSharedPtr<FJsonValue>& L : V->AsObject()->GetArrayField(TEXT("lines")))
		{
			All.Add({ int32(L->AsObject()->GetIntegerField(TEXT("level"))), L->AsObject()->GetStringField(TEXT("en")) });
		}
	}
}

/** 0 for a stranger, 1 for a friend, 2 for a close friend. */
int32 ANLStory::Bond(const FString& Name) const
{
	const int32 N = Game->Save->Friends.FindRef(Name);
	return N >= 8 ? 2 : N >= 3 ? 1 : 0;
}

AFolk* ANLStory::Chatty() const
{
	if (InMission() || InScene() || Game->InRun() || Game->Cat->Car || Game->Town->Paws() > 0)
	{
		return nullptr;
	}
	AFolk* Best = nullptr;
	float Least = 270; // A scene leaves the two of them 230 apart
	for (const auto& [Name, Unused] : Chats)
	{
		AFolk* F = Cast(Name);
		const float D = F && !F->IsHidden() && !F->IsDown() ? FVector::Dist(F->GetActorLocation(), Game->Cat->Spot()) : 1e9f;
		if (D < Least)
		{
			Least = D;
			Best = F;
		}
	}
	return Best;
}

/** One line each time, going through everything the two know each other well enough for. */
void ANLStory::Chat(AFolk* F)
{
	const FString Name = F->Title;
	const TArray<FChat>& All = Chats[Name];
	int32& Next = ChatAt.FindOrAdd(Name, FMath::RandHelper(All.Num()));
	do
	{
		Next = (Next + 1) % All.Num();
	} while (All[Next].Level > Bond(Name)); // Everyone has lines for strangers
	const int32 Was = Bond(Name);
	const double Now = GetWorld()->GetTimeSeconds();
	const double* Last = Told.Find(FName(*Name));
	if (!Last || Now - *Last > 45) // Friends are made over time, not by pressing a key quickly
	{
		Told.Add(FName(*Name), Now);
		++Game->Save->Friends.FindOrAdd(Name);
	}
	Scene({ { Name, All[Next].Text } });
	GiveTo = Name;
	GiveUntil = Now + 25;
	if (Bond(Name) > Was)
	{
		Game->Banner(Name, Bond(Name) == 2 ? TEXT("You are close friends now") : TEXT("You are friends now"));
		NLSound::Play(this, "Win", .5f);
		Game->SaveGame();
	}
}

// ------------------------------------------------------------- presents

namespace
{
	struct FTaste { const TCHAR *Name, *Loves, *Thanks; };
	const FTaste Tastes[] = {
		{ TEXT("Tofu"), TEXT("Pollock"), TEXT("Pollock! Pure protein, no fat. You understand me.") },
		{ TEXT("Hotteok"), TEXT("Sardine"), TEXT("A sardine! No, I won't put it in the pancakes. ...Would you eat that?") },
		{ TEXT("Potato"), TEXT("Flounder"), TEXT("A flounder! It lies flat all day and nobody complains. My hero.") },
		{ TEXT("Beanie"), TEXT("Somebody's phone"), TEXT("No way, this still works! And... forty-two missed calls now. I'll call their mum.") },
		{ TEXT("Mochi"), TEXT("Squid"), TEXT("Squid ink! Do you know what black dye costs these days? I love you!") },
		{ TEXT("Barley"), TEXT("An old boot"), TEXT("A BOOT! A real boot! It smells of everything! Best day ever!") },
		{ TEXT("Tuna"), TEXT("Mackerel"), TEXT("Mackerel. Good. With my name, people always bring me the other thing.") },
		{ TEXT("Sundae"), TEXT("Pufferfish"), TEXT("Where did you get this? I have the licence for it, you know. Come for soup tonight.") } };

	/** The one they love if the player has it, or else the cheapest. */
	FString Present(const UNLSave* Save, const FTaste& T)
	{
		if (Save->Bag.FindRef(T.Loves) > 0)
		{
			return T.Loves;
		}
		FString Best;
		int32 Least = MAX_int32;
		for (const FCatch& C : Catches)
		{
			if (Save->Bag.FindRef(C.Name) > 0 && C.Price < Least)
			{
				Least = C.Price;
				Best = C.Name;
			}
		}
		return Best;
	}
}

bool ANLStory::CanGive(const AFolk* F) const
{
	return F && F->Title == GiveTo && GetWorld()->GetTimeSeconds() < GiveUntil && Game->Save->Bag.Num() > 0;
}

void ANLStory::Give(AFolk* F)
{
	GiveTo.Reset(); // One present for each talk
	const FTaste* T = nullptr;
	for (const FTaste& Q : Tastes) { T = F->Title == Q.Name ? &Q : T; }
	const FString What = T ? Present(Game->Save, *T) : FString();
	if (What.IsEmpty())
	{
		return;
	}
	if (--Game->Save->Bag[What] <= 0) { Game->Save->Bag.Remove(What); }
	const bool bLoves = What == T->Loves;
	const int32 Was = Bond(F->Title);
	Game->Save->Friends.FindOrAdd(F->Title) += bLoves ? 3 : 1;
	NLSound::Play(this, bLoves ? "Win" : "Pick", .6f);
	F->Act(bLoves ? "Meow" : "Sit", 1, 2);
	Scene({ { F->Title, bLoves ? FString(T->Thanks) : FString::Printf(TEXT("For me? Thank you! Though if we're being honest, what I really love is this: %s."), T->Loves) } });
	if (Bond(F->Title) > Was)
	{
		Game->Banner(F->Title, Bond(F->Title) == 2 ? TEXT("You are close friends now") : TEXT("You are friends now"));
	}
	Game->SaveGame();
}
