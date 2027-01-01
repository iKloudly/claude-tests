// Part of the -NLPlay self-test: talking to residents, using things, and the six kindnesses with what comes of them. Run it alone with -Only=talk:
#include "Chatter.h"
#include "City.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

void ANLGame::WriteTalkTest()
{
	auto Add = [this](const FString& What, float Limit, TFunction<void()> First, TFunction<bool()> Done, TFunction<void(float)> Each = nullptr) { Play.Add({ TEXT("talk: ") + What, Limit, First, Done, Each }); };
	auto Photo = [this](const FString& Name, float At) { if (!bShot && StageTime > At) { bShot = true; Shot(Name); } };
	/** Puts the player in front of somebody, looking at them. */
	auto Stand = [this](FVector At, float Far)
	{
		const FVector P = Cat->Spot();
		FVector Way = (P - At).GetSafeNormal2D();
		if (const AFolk* F = Sitter2.Get()) { Way = F->GetActorForwardVector(); At = F->GetActorLocation(); }
		Cat->Place(At + Way * Far + FVector(0, 0, 10), (-Way).Rotation().Yaw);
		Cat->CameraYaw = (-Way).Rotation().Yaw + 24;
		Cat->CameraPitch = -10;
	};
	auto Ready = [this] { Story->SkipScene(); bShot = false; Said.Reset(); Town->ClearHeat(); EndEvent(); EventWait = 999; Open(EScreen::Play); };

	// ---- residents
	static const TCHAR* const Kinds[] = { TEXT("TownCat"), TEXT("Mouse"), TEXT("Raccoon"), TEXT("Dog"), TEXT("PoliceDog") };
	for (int32 i = 0; i < 5; ++i)
	{
		Add(FString::Printf(TEXT("a %s answers"), Kinds[i]), 6, [this, i, Ready, Stand]
		{
			Ready();
			City->SetHour(15);
			City->SetRain(0, true);
			const FVector At = City->Place("Park").Pos + FVector(-1500 + i * 60, 900, 60);
			AFolk* F = Town->AddFolk(Kinds[i], i == 4 ? ESide::Police : ESide::Civilian, At, 60);
			F->SetMind(EMind::Stroll);
			Sitter2 = F;
			Stand(At, 120);
		}, [this] { return Sitter2.IsValid() && Said.Num() == 1 && Sitter2->TalkTime > 0 && Sitter2->BubbleTime > 0 && bShot && StageTime > 2.4f; }, [this, i, Photo](float)
		{
			if (StageTime > .5f && Said.IsEmpty() && FMath::Fmod(StageTime, .5f) < .1f) { Tap(EKeys::E); }
			if (Sitter2.IsValid() && Sitter2->BubbleTime > 0) { Said.Add(Sitter2->Bubble); Photo(FString::Printf(TEXT("talk_%s"), Kinds[i]), 1.8f); }
		});
	}
	Add(TEXT("eight questions, eight answers, one sweet"), 40, [this, Ready, Stand]
	{
		Ready();
		if (Sitter2.IsValid()) { Sitter2->Destroy(); }
		const FVector At = City->Place("Park").Pos + FVector(-1500, 700, 60);
		AFolk* F = Town->AddFolk("TownCat", ESide::Civilian, At, 60);
		F->SetMind(EMind::Stroll);
		Sitter2 = F;
		Stand(At, 120);
		Mark.X = Count(TEXT("Candy"));
	}, [this] { return Said.Num() >= 8 && Count(TEXT("Candy")) == Mark.X + 1; }, [this](float)
	{
		if (Sitter2.IsValid())
		{
			if (Sitter2->BubbleTime > 0) { Said.Add(Sitter2->Bubble); }
			if (Resident() == Sitter2.Get() && TalkWait < 0 && !Answering.IsValid()) { Tap(EKeys::E); }
		}
	});
	Add(TEXT("sneaking behind somebody is still for pockets"), 5, [this, Ready]
	{
		Ready();
		if (Sitter2.IsValid()) { Sitter2->Destroy(); }
		const FVector At = City->Place("Park").Pos + FVector(-1500, 1100, 60);
		AFolk* F = Town->AddFolk("TownCat", ESide::Civilian, At, 60);
		F->SetMind(EMind::Stroll);
		Sitter2 = F;
	}, [this] { return Sitter2.IsValid() && Sitter2->bPicked; }, [this](float)
	{
		if (!Sitter2.IsValid()) { return; }
		Cat->SetActorLocation(Sitter2->GetActorLocation() - Sitter2->GetActorForwardVector() * 95);
		Press(EKeys::LeftControl, true);
		if (PocketTarget() == Sitter2.Get() && !Resident()) { Tap(EKeys::E); }
	});

	// ---- things
	for (const TCHAR* Kind : { TEXT("Vending"), TEXT("Fountain"), TEXT("Bench"), TEXT("Bin"), TEXT("Doorbell"), TEXT("Gramophone"), TEXT("Jukebox"), TEXT("Telescope"), TEXT("Phone"), TEXT("Piano"), TEXT("NoticeBoard"), TEXT("Food"), TEXT("CatFlap"), TEXT("Mailbox"), TEXT("Claw"), TEXT("Gumball") })
	{
		Add(FString::Printf(TEXT("%s does something"), Kind), 6, [this, Kind, Ready]
		{
			Ready();
			Sitter2 = nullptr;
			PopTime = 0;
			Swerve = 0; // Which side has been tried
			Fishes.Reset(); // Golden sardines would speak up too
		}, [this] { return !Said.IsEmpty() && bShot && StageTime > 1.6f; }, [this, Kind, Photo](float)
		{
			const int32 i = ThingNear();
			if (!Said.IsEmpty())
			{
				Photo(FString::Printf(TEXT("use_%s"), Kind), 1.3f);
			}
			else if (PopTime > 0) { Said.Add(PopText); StageTime = 0; }
			else if (i >= 0 && Things[i].Kind == Kind && StageTime > .3f) { Tap(EKeys::E); }
			else if (StageTime > .3f + Swerve * .25f && StageTime < 5)
			{
				// Walk round the first one until it can be reached
				const FThing* T = Things.FindByPredicate([Kind](const FThing& Q) { return Q.Kind == Kind; });
				if (!T) { return; }
				const FVector Way = FRotator(0, Swerve * 67, 0).Vector();
				Swerve += 1;
				Cat->Place(T->At + Way * (T->Reach - 25) + FVector(0, 0, 60), (-Way).Rotation().Yaw);
				Cat->CameraYaw = (-Way).Rotation().Yaw + 25;
				Cat->CameraPitch = -12;
			}
		});
	}

	// ---- kindnesses. Each of them talks first and is given something after that
	auto Kind = [this, Add, Ready, Stand, Photo](const TCHAR* What, const TCHAR* Name, const TCHAR* Key, int32 Want, float Hour, TFunction<void()> First)
	{
		Add(What, 14, [this, Name, Hour, First, Ready, Stand]
		{
			Ready();
			City->SetHour(Hour);
			Story->Reset();
			First();
			Sitter2 = Story->Cast(Name);
			Stand(FVector::ZeroVector, 150);
		}, [this, Key, Want] { return Story->Stage(Key) >= Want && bShot && !Story->InScene(); }, [this, Name, Photo](float)
		{
			if (Story->InScene())
			{
				if (Story->LineTime > 1.4f)
				{
					if (!bShot) { bShot = true; Shot(FString::Printf(TEXT("kind_%s"), Name)); }
					else { Tap(EKeys::Escape); }
				}
			}
			else if (StageTime > 1.2f && FMath::Fmod(StageTime, .7f) < .1f) { Tap(EKeys::E); }
		});
	};
	for (int32 i = 1; i <= 3; ++i) { Kind(*FString::Printf(TEXT("Tin is given something, day %d"), i), TEXT("Tin"), TEXT("Tin"), i, 15, [this] { ++Save->Day; Save->Money = 500; }); }
	Kind(TEXT("Fiddle is tipped"), TEXT("Fiddle"), TEXT("Fiddle"), 1, 15, [] {});
	Kind(TEXT("Fiddle plays a song"), TEXT("Fiddle"), TEXT("Fiddle"), 2, 15, [] {});
	Add(TEXT("the lost music is in a bin near the market"), 16, [this, Ready] { Ready(); Swerve = 0; Rummaged = 0; }, [this] { return Count(TEXT("Sheet music")) == 1; }, [this](float)
	{
		const int32 i = ThingNear();
		if (i >= 0 && Things[i].Kind == "Bin" && GetWorld()->GetTimeSeconds() > Things[i].Ready) { Tap(EKeys::E); return; }
		if (StageTime < 1 + Swerve * .4f) { return; }
		TArray<const FThing*> Near;
		for (const FThing& T : Things) { if (T.Kind == "Bin" && FVector::Dist2D(T.At, City->Place("Market").Pos) < 5200) { Near.Add(&T); } }
		if (Near.IsEmpty()) { return; }
		const int32 n = int32(Swerve);
		const FThing* T = Near[(n / 6) % Near.Num()];
		const FVector Way = FRotator(0, n * 67, 0).Vector();
		Swerve += 1;
		Cat->Place(T->At + Way * (T->Reach - 25) + FVector(0, 0, 60), (-Way).Rotation().Yaw);
	});
	Kind(TEXT("Fiddle gets the music back"), TEXT("Fiddle"), TEXT("Fiddle"), 3, 15, [] {});
	Add(TEXT("the voice in the vending machine comes out"), 20, [this, Ready] { Ready(); Story->Reset(); Save->Money = 500; StageTime = 0; }, [this] { return Story->Helped("Voice") && bShot && !Story->InScene(); }, [this](float)
	{
		if (Story->InScene())
		{
			if (Story->LineTime > 1.4f) { if (!bShot) { bShot = true; Shot(TEXT("kind_Dime")); } else { Tap(EKeys::Escape); } }
			return;
		}
		const FVector Bank = City->Place("Bank").Pos;
		const FThing* T = nullptr;
		for (const FThing& Q : Things) { if (Q.Kind == "Vending" && (!T || FVector::Dist2D(Q.At, Bank) < FVector::Dist2D(T->At, Bank))) { T = &Q; } }
		const int32 i = ThingNear();
		if (i >= 0 && &Things[i] == T) { Tap(EKeys::E); }
		else if (T && FMath::Fmod(StageTime, .4f) < .05f)
		{
			const FVector Way = FRotator(0, FMath::RandHelper(8) * 45, 0).Vector();
			Cat->Place(T->At + Way * 120 + FVector(0, 0, 60), (-Way).Rotation().Yaw);
		}
	});
	Kind(TEXT("the rookie gets a coffee"), TEXT("Rookie"), TEXT("Rookie"), 1, 22, [this] { Give(TEXT("Canned coffee")); });
	Kind(TEXT("Pip gets a fish"), TEXT("Pip"), TEXT("Pip"), 1, 22, [this] { Save->Bag.Add(TEXT("Sardine"), 1); });
	Add(TEXT("Button asks to be walked home"), 14, [this, Ready, Stand] { Ready(); City->SetHour(14); Story->Reset(); Sitter2 = Story->Cast("Button"); Stand(FVector::ZeroVector, 140); }, [this] { return Sitter2.IsValid() && Sitter2->bFollow && bShot; }, [this](float)
	{
		if (Story->InScene()) { if (Story->LineTime > 1.4f) { if (!bShot) { bShot = true; Shot(TEXT("kind_Button")); } else { Tap(EKeys::Escape); } } }
		else if (StageTime > 1.2f && FMath::Fmod(StageTime, .7f) < .1f) { Tap(EKeys::E); }
	});
	Add(TEXT("and gets there"), 16, [this]
	{
		bShot = false;
		const FVector Door = Story->Inside("BrickMid", -700, 0);
		Cat->Place(Door + FVector(0, 200, 10), -90);
		if (Sitter2.IsValid()) { Sitter2->SetActorLocation(Door + FVector(700, 0, 0), false, nullptr, ETeleportType::TeleportPhysics); }
	}, [this] { return Story->Helped("Button") && bShot && !Story->InScene(); }, [this](float)
	{
		if (Story->InScene()) { if (Story->LineTime > 1.4f) { if (!bShot) { bShot = true; Shot(TEXT("kind_ButtonHome")); } else { Tap(EKeys::Escape); } } }
		else { Press(EKeys::W, StageTime > .5f && FVector::Dist2D(Cat->Spot(), Story->Inside("BrickMid", -160, 0)) > 380); }
	});

	// ---- what comes of them
	Add(TEXT("a door opens during a chase"), 14, [this, Ready]
	{
		Ready();
		Story->Reset();
		Town->bNoPolice = false;
		Cat->Place(Story->Inside("HouseMint", -640, 300), City->Place("HouseMint").Yaw + 180);
		Town->AddHeat(3);
	}, [this] { return Story->IsRepaid("Button") && bShot && !Story->InScene(); }, [this](float)
	{
		const AFolk* M = Story->Cast("Mum");
		if (Story->InScene()) { if (Story->LineTime > 1.4f) { if (!bShot) { bShot = true; Shot(TEXT("pay_Button")); } else { Tap(EKeys::Escape); } } }
		else if (M && !M->IsHidden() && FVector::Dist(M->GetActorLocation(), Cat->Spot()) < 1500)
		{
			if (FVector::Dist(M->GetActorLocation(), Cat->Spot()) > 200) { WalkTo(M->GetActorLocation()); }
			else { Press(EKeys::W, false); if (FMath::Fmod(StageTime, .5f) < .1f) { Tap(EKeys::E); } }
		}
	});
	Add(TEXT("the rookie sees nobody"), 40, [this, Ready]
	{
		Ready();
		Story->Reset();
		Cat->Place(City->Place("Park").Pos + FVector(-1500, 900, 60), 60);
	}, [this] { return Story->IsRepaid("Rookie") && bShot && Town->Paws() == 0; }, [this](float)
	{
		if (!Story->IsRepaid("Rookie")) { Town->Heat = FMath::Max(Town->Heat, 1.8f); }
		const AFolk* R = Story->Cast("Rookie");
		if (Story->IsRepaid("Rookie") && R && !bShot && R->BubbleTime < 4.2f) { bShot = true; Shot(TEXT("pay_Rookie")); }
	});
	Add(TEXT("Pip pulls the player out of the sea"), 16, [this, Ready]
	{
		Ready();
		Town->bNoPolice = true;
		City->SetHour(23);
		Story->Reset();
		Cat->Place(City->Place("Pier").Pos + FVector(1500, 700, -100), 0);
	}, [this] { return Story->IsRepaid("Pip") && bShot && !Story->InScene(); }, [this](float)
	{
		if (Story->InScene() && Story->LineTime > 1.4f) { if (!bShot) { bShot = true; Shot(TEXT("pay_Pip")); } else { Tap(EKeys::Escape); } }
	});
	// Chapter eight up to the vault, and then the last fight
	auto Chapter = [this, Ready](int32 M) { Ready(); Save->Mission = M; Save->bLoud = false; Story->Reset(); Cat->Place(Story->Missions[M].Start + FVector(150, 0, 10), 180); Story->StartMission(M); };
	auto Onward = [this](int32 To) { if (Story->At < To && StageTime > 1) { if (Story->InScene()) { Story->SkipScene(); } else if (const FStep* S = Story->Step(); S && S->Cheat) { S->Cheat(); } } };
	Add(TEXT("Fiddle draws a guard out of the bank"), 30, [Chapter] { Chapter(Tale::Heist); }, [this] { return Story->IsRepaid("Fiddle") && Story->Cast("Dancer") && bShot && StageTime > 6; }, [this, Onward](float)
	{
		Onward(2);
		if (Story->At == 2 && Story->InScene())
		{
			if (Story->LineTime > 1.6f && Story->Line == 0) { Tap(EKeys::E); }
			else if (Story->LineTime > 1.6f && !bShot) { bShot = true; Shot(TEXT("pay_Fiddle")); }
		}
	});
	Add(TEXT("the mouse shows the way through the wall"), 30, [this] { bShot = false; Story->SkipScene(); }, [this] { return Story->IsRepaid("Voice") && bShot && FVector::Dist2D(Cat->Spot(), City->Place("Vault").Pos) < 1500; }, [this, Stand](float)
	{
		if (Story->InScene()) { if (Story->LineTime > 1.4f) { Tap(EKeys::Escape); } return; }
		if (Story->IsRepaid("Voice")) { if (!bShot && PopTime < 3.6f) { bShot = true; Shot(TEXT("pay_Dime")); } return; }
		if (AFolk* D = Story->Cast("Dime"); D && StageTime > 1.5f)
		{
			if (Sitter2 != D) { Sitter2 = D; Stand(FVector::ZeroVector, 150); Shot(TEXT("pay_DimeWaits")); }
			else if (FMath::Fmod(StageTime, .8f) < .1f) { Tap(EKeys::E); }
		}
	});
	Add(TEXT("the alley joins the last fight"), 60, [this, Chapter] { Sitter2 = nullptr; Story->Quit(); Chapter(Tale::Winter); Save->Kindness.Add(TEXT("Tin"), 3); Mark = FVector::ZeroVector; }, [this] { return Story->IsRepaid("Tin") && Mark.X > 13; }, [this, Onward](float Dt)
	{
		const FStep* S = Story->Step();
		const AFolk* Tin = Story->Cast("Tin");
		if (!Story->IsRepaid("Tin")) { Onward(99); return; }
		if (Story->InScene())
		{
			if (Story->LineTime > 1.6f)
			{
				if (!bShot) { bShot = true; Shot(TEXT("pay_Tin")); }
				else { Tap(EKeys::E); }
			}
			return;
		}
		if (S && Tin && !S->Goal.IsEmpty())
		{
			const float Was = Mark.X;
			Mark.X += Dt;
			if (int32(Was) != int32(Mark.X))
			{
				const AFolk* B = Story->Cast("Barks");
				UE_LOG(LogTemp, Display, TEXT("NL3 alley %.0f: Barks %.0f away with %.0f, Tin %.0f from him"), Mark.X, FVector::Dist(B->GetActorLocation(), Cat->Spot()), B->Health, FVector::Dist(B->GetActorLocation(), Tin->GetActorLocation()));
			}
			Cat->CameraYaw = (Story->Cast("Barks")->GetActorLocation() - Cat->Spot()).Rotation().Yaw;
			for (const float At : { 3.f, 6.f, 10.f }) { if (Was < At && Mark.X >= At) { Shot(FString::Printf(TEXT("pay_TinFight%d"), int32(At))); } }
		}
	});
	Add(TEXT("the album counts six kindnesses"), 3, [this] { Story->Quit(); }, [this]
	{
		int32 N = 0;
		for (const FKindness& K : Kindnesses()) { N += K.bFound && K.bRepaid; }
		return N == 6;
	});
}
