#include "NLGame.h"

#include "Components/PointLightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cats.h"
#include "City.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformMisc.h"
#include "InputKeyEventArgs.h"
#include "NLHud.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "PlayerCat.h"
#include "NLSound.h"
#include "Story.h"
#include "Tongue.h"
#include "Town.h"
#include "UnrealClient.h"

namespace
{
	// The self-tests never touch the player's own saves
	FString SlotName(int32 Slot)
	{
		static const bool bPlayTest = FParse::Param(FCommandLine::Get(), TEXT("NLPlay")) || FParse::Param(FCommandLine::Get(), TEXT("NLMenus")) || FParse::Param(FCommandLine::Get(), TEXT("NLFaces"));
		return Slot < 0 ? FString(TEXT("SelfTest")) : FString::Printf(TEXT("%s%d"), bPlayTest ? TEXT("SelfTestSlot") : TEXT("Story"), Slot + 1); // Before 0.3.0 it was "Slot", with another story
	}
	const TCHAR* PrefsName = TEXT("Settings");
}

/** Remembers whether hands are on the keyboard or on a gamepad. */
bool ANLController::InputKey(const FInputKeyEventArgs& Params)
{
	const bool bUsed = Params.Key.IsAnalog() ? FMath::Abs(Params.AmountDepressed) > (Params.Key.IsGamepadKey() ? .35f : 1.5f) : Params.Event == IE_Pressed;
	bPadLast = bUsed ? Params.Key.IsGamepadKey() : bPadLast;
	return Super::InputKey(Params);
}

ANLGame::ANLGame()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = nullptr;
	HUDClass = ANLHud::StaticClass();
	PlayerControllerClass = ANLController::StaticClass();
}

ANLGame* ANLGame::Get(const UObject* World)
{
	return World->GetWorld()->GetAuthGameMode<ANLGame>();
}

void ANLGame::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const TCHAR* Line = FCommandLine::Get();
	bTest = FParse::Param(Line, TEXT("NLTest"));
	bTour = FParse::Param(Line, TEXT("NLTour"));
	bStoryTest = FParse::Param(Line, TEXT("NLStory"));
	bTownTest = FParse::Param(Line, TEXT("NLTown"));
	bStoryBot = FParse::Param(Line, TEXT("Story"));
	bPlayTest = FParse::Param(Line, TEXT("NLPlay")) || FParse::Param(Line, TEXT("NLMenus")) || FParse::Param(Line, TEXT("NLFaces")); // Uses real keys, so it is not scripted
	bQuestTest = FParse::Param(Line, TEXT("NLQuests"));
	bScripted = bTest || bTour || bStoryTest || bTownTest || bQuestTest;
}

void ANLGame::StartPlay()
{
	GAreScreenMessagesEnabled = false; // Engine notes for developers do not belong on a player's screen
	City = GetWorld()->SpawnActor<ACity>();
	City->Build();
	Town = GetWorld()->SpawnActor<ATown>();
	Eye = GetWorld()->SpawnActor<ACameraActor>();
	Eye->GetCameraComponent()->SetFieldOfView(62);
	Eye->GetCameraComponent()->bConstrainAspectRatio = false;
	EyeLight = NewObject<UPointLightComponent>(Eye);
	EyeLight->SetupAttachment(Eye->GetCameraComponent());
	EyeLight->SetIntensityUnits(ELightUnits::Candelas);
	EyeLight->SetIntensity(0);
	EyeLight->SetLightColor(FLinearColor(1, .88f, .72f));
	EyeLight->SetAttenuationRadius(1100);
	EyeLight->SetCastShadows(false);
	EyeLight->SetSpecularScale(.2f);
	EyeLight->SetRelativeLocation(FVector(-40, 110, 90));
	EyeLight->RegisterComponent();
	EdgeLight = NewObject<UPointLightComponent>(Eye);
	EdgeLight->SetupAttachment(Eye->GetRootComponent());
	EdgeLight->SetUsingAbsoluteLocation(true);
	EdgeLight->SetIntensityUnits(ELightUnits::Candelas);
	EdgeLight->SetIntensity(0);
	EdgeLight->SetAttenuationRadius(420);
	EdgeLight->SetSourceRadius(18);
	EdgeLight->SetCastShadows(false);
	EdgeLight->RegisterComponent();
	Prefs = bScripted || bPlayTest ? nullptr : Cast<UNLPrefs>(UGameplayStatics::LoadGameFromSlot(PrefsName, 0));
	const bool bFirstRun = !Prefs;
	if (!Prefs)
	{
		Prefs = NewObject<UNLPrefs>();
	}
	Save = NewObject<UNLSave>();
	for (int32 i = 0; i < 4; ++i)
	{
		Save->Ammo.Add(0);
		Save->Has.Add(false);
	}
	Super::StartPlay();
#if !WITH_EDITOR
	GAreScreenMessagesEnabled = false; // Engine notices are for developers
#endif
	const FPlace Home = City->Place("Home");
	Cat = GetWorld()->SpawnActor<APlayerCat>(Home.Pos + FVector(0, 0, 60), FRotator(0, Home.Yaw, 0));
	Cat->bScripted = bScripted;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	PC->Possess(Cat);
	Story = GetWorld()->SpawnActor<ANLStory>();
	Story->Setup(this);
	Town->Open(Cat);
	Story->Reset();
	ApplyPrefs(!bScripted && !bPlayTest);
	Real = FPlatformTime::Seconds();
	if (bTest || bTour)
	{
		// These two judge the streets and movement on their own
		Screen = EScreen::Play;
		if (bTest)
		{
			Town->WantFolk = Town->WantCars = 0;
			for (AFolk* F : Town->Folk) { if (!F->bKeep) { F->Destroy(); } }
			for (ACar* C : Town->Cars) { C->Destroy(); }
		}
		return;
	}
	if (bStoryTest || bTownTest || bQuestTest)
	{
		NewGame(-1, 0);
		if (bQuestTest)
		{
			Save->Mission = Tale::Dogs;
			Story->SkipScene();
			Story->Reset();
		}
		if (bTownTest)
		{
			Story->Quit();
			Story->SkipScene();
			Cat->Place(City->Place("MilkBar").Pos + FVector(0, 0, 60), 180);
		}
		return;
	}
	Open(EScreen::Title);
	FadeIn(2.5f);
	if (bPlayTest)
	{
		for (int32 i = 0; i < 3; ++i)
		{
			UGameplayStatics::DeleteGameInSlot(SlotName(i), 0);
		}
		BuildMenu();
		FParse::Param(FCommandLine::Get(), TEXT("NLMenus")) ? WriteMenuTour() : FParse::Param(FCommandLine::Get(), TEXT("NLFaces")) ? WriteFaces() : WritePlayTest();
	}
}

// ------------------------------------------------------------- saving

UNLSave* ANLGame::Peek(int32 Slot)
{
	return Cast<UNLSave>(UGameplayStatics::LoadGameFromSlot(SlotName(Slot), 0));
}

void ANLGame::NewGame(int32 Slot, int32 CatIndex)
{
	PickedSlot = Slot;
	Save = NewObject<UNLSave>();
	Save->CatIndex = CatIndex;
	for (int32 i = 0; i < 4; ++i)
	{
		Save->Ammo.Add(0);
		Save->Has.Add(false);
	}
	Begin();
	HelpTime = 60;
	Story->StartMission(0);
	SaveGame();
}

void ANLGame::LoadGame(int32 Slot)
{
	if (UNLSave* S = Peek(Slot))
	{
		PickedSlot = Slot;
		Save = S;
		Begin();
		// Two lines on where the story was
		const FString Next = Story->LeadName();
		Recap[0] = Save->Mission > 0 && Story->Missions.IsValidIndex(Save->Mission - 1) ? FString::Printf(TEXT("You finished '%s'"), *Story->Missions[Save->Mission - 1].Title) : FString(TEXT("You had only just fallen off the truck"));
		Recap[1] = Save->Mission >= Tale::Count ? FString(TEXT("The story is told. The town is yours to wander")) : Next.IsEmpty() ? FString(TEXT("Your story starts on the pier")) : FString::Printf(TEXT("%s wants a word"), *Next);
		RecapTime = 9;
	}
}

void ANLGame::Begin()
{
	const FPlace Home = City->Place("Home");
	StopFishing();
	EndEvent();
	EventWait = 75;
	bRecord = false;
	Town->ClearHeat();
	Story->Reset();
	Cat->Revive();
	Cat->Worn = Save->Worn;
	Cat->SetCat(Save->CatIndex);
	Cat->Health = Cat->MaxHealth;
	Cat->Damage = Save->Damage;
	Cat->Defeated = Save->Defeated;
	for (int32 i = 0; i < 4; ++i)
	{
		Cat->Ammo[i] = Save->Ammo.IsValidIndex(i) ? Save->Ammo[i] : 0;
		Cat->bHas[i] = Save->Has.IsValidIndex(i) && Save->Has[i];
	}
	Cat->Place(Home.Pos + FVector(0, 0, 60), Home.Yaw);
	AddSpots(); // Here and not at start-up, when the roofs cannot be found yet
	City->SetHour(Save->Hour);
	ForgetChatter();
	MoneyShown = Save->Money;
	RunGates.Reset();
	Open(EScreen::Play);
	FadeIn(1.2f);
	for (AActor* A : Fishes)
	{
		if (A)
		{
			A->Destroy();
		}
	}
	Fishes.Reset();
	for (int32 i = 0; i < City->Sardines.Num(); ++i)
	{
		Fishes.Add(nullptr);
		if (Save->Sardines >> i & 1)
		{
			continue;
		}
		AActor* A = GetWorld()->SpawnActor<AActor>();
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(A);
		A->SetRootComponent(M);
		M->SetMobility(EComponentMobility::Movable);
		M->SetStaticMesh(ACity::Kit("Sardine"));
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCullDistance(12000);
		M->RegisterComponent();
		A->SetActorLocation(City->Sardines[i]);
		Fishes[i] = A;
	}
}

void ANLGame::SaveGame()
{
	if (!Save || Screen == EScreen::Title)
	{
		return;
	}
	Save->CatIndex = Cat->CatIndex;
	Save->Hour = City->Hour;
	Save->Damage = Cat->Damage;
	Save->Defeated = Cat->Defeated;
	for (int32 i = 0; i < 4; ++i)
	{
		Save->Ammo[i] = Cat->Ammo[i];
		Save->Has[i] = Cat->bHas[i];
	}
	if (!UGameplayStatics::SaveGameToSlot(Save, SlotName(PickedSlot), 0))
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 could not save"));
		Pop(TEXT("Could not save"));
		return;
	}
	SaveShown = 2;
}

/** New players see the controls for the first minute. After that it is up to them. */
bool ANLGame::ShowsHints() const
{
	return Prefs->bHints || (HelpTime > 0 && Save->Mission < 1);
}

void ANLGame::ToggleHints()
{
	Prefs->bHints = !ShowsHints();
	HelpTime = 0;
	StorePrefs();
}

void ANLGame::StorePrefs()
{
	if (bScripted || bPlayTest)
	{
		return;
	}
	Prefs->Keys.Reset();
	for (const FKeyBind& B : KeyBinds())
	{
		if (B.Key != B.Default)
		{
			Prefs->Keys.Add(B.Action, B.Key.GetFName());
		}
	}
	UGameplayStatics::SaveGameToSlot(Prefs, PrefsName, 0);
}

void ANLGame::ApplyPrefs(bool bVideo)
{
	Tongue::Choose(FParse::Param(FCommandLine::Get(), TEXT("Korean")) ? ETongue::Korean : ETongue(FMath::Clamp(Prefs->Tongue, 0, int32(ETongue::Count) - 1)));
	Cat->LookSpeed = Prefs->Look;
	Cat->bInvertY = Prefs->bInvertY;
	Cat->bShakeOn = Prefs->bShake;
	Cat->bActionOn = Prefs->bAction;
	NLSound::Effects = Prefs->Effects;
	NLSound::Music = Prefs->Music;
	for (FKeyBind& B : KeyBinds())
	{
		const FName* K = Prefs->Keys.Find(B.Action);
		B.Key = K && FKey(*K).IsValid() ? FKey(*K) : B.Default;
	}
	City->SetMirror(Prefs->Quality > 0);
	if (bVideo && GEngine && !GIsEditor)
	{
		UGameUserSettings* U = GEngine->GetGameUserSettings();
		U->SetOverallScalabilityLevel(FMath::Clamp(Prefs->Quality, 0, 2) + 1); // Unreal's own lowest level loses the shadows and the fur
		if (!FParse::Param(FCommandLine::Get(), TEXT("windowed")))
		{
			U->SetFullscreenMode(Prefs->bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			U->SetScreenResolution(Prefs->bFullscreen ? U->GetDesktopResolution() : FIntPoint(1600, 900));
		}
		U->ApplySettings(false);
	}
}

// ------------------------------------------------------------- play

void ANLGame::Give(const FString& Item, int32 Number)
{
	Save->Items.FindOrAdd(Item) += Number;
}

bool ANLGame::Take(const FString& Item, int32 Number)
{
	int32* Has = Save->Items.Find(Item);
	if (!Has || *Has < Number)
	{
		return false;
	}
	if ((*Has -= Number) == 0)
	{
		Save->Items.Remove(Item);
	}
	return true;
}

void ANLGame::Earn(int32 Dollars)
{
	Save->Money += Dollars;
	NLSound::Play(this, "Coin", .4f);
}

void ANLGame::Pop(const FString& Text)
{
	PopText = Text;
	PopTime = 2.2f;
}

void ANLGame::Banner(const FString& Title, const FString& Line, bool bGood)
{
	BannerTitle = Title;
	BannerLine = Line;
	bBannerGood = bGood;
	BannerTime = 4.2f;
}

void ANLGame::PlayerDown()
{
	const bool bBusted = Town->Paws() > 0;
	const int32 Fine = bBusted ? FMath::Min(Save->Money, 60 * Town->Paws()) : 0;
	Save->Money -= Fine;
	if (--Save->Lives <= 0)
	{
		// Nine Lives Insurance pays out, for a price
		Save->Lives = 9;
		Save->Money = Save->Money / 2;
		Banner(TEXT("Policy renewed"), TEXT("Nine Lives Insurance sent you nine more, and a bill for half your money"), false);
	}
	else if (Fine)
	{
		Pop(FString::Printf(TEXT("Fined $%d"), Fine));
	}
	Town->ClearHeat();
	Cat->Revive();
	FadeIn(1);
	RunGates.Reset();
	RunThen = nullptr;
	if (Story->InMission())
	{
		Story->Retry();
	}
	else
	{
		const FPlace Home = City->Place("Home");
		Cat->Place(Home.Pos + FVector(0, 0, 60), Home.Yaw);
	}
	SaveGame();
}

void ANLGame::AddSpots()
{
	Spots.Reset();
	const FLinearColor Gold(1, .60f, .12f), Pink(1, .45f, .62f), Teal(.16f, .85f, .75f);
	auto Free = [this] { return !Story->InMission() && !InRun() && Save->Mission > 0; };
	const FVector Home = City->Place("Home").Pos, Garage = City->Place("Garage").Pos, Bar = City->Place("MilkBar").Pos;
	Spots.Add({ Story->Inside("Home", 900, 420), 190, TEXT("Change cat"), TEXT("H"), Pink, [this] { Open(EScreen::Cats); }, Free });
	Spots.Add({ Story->Inside("Home", 880, -380), 190, TEXT("Nap until dawn or dusk"), FString(), Pink, [this]
	{
		const float H = City->Hour;
		City->SetHour(H > 6 && H < 18.5f ? 19.2f : 7.5f);
		Cat->Health = Cat->MaxHealth;
		FadeIn(2.2f);
		SaveGame();
		Pop(TEXT("Saved"));
	}, Free });
	Spots.Add({ Story->Inside("MilkBar", 560, -330), 210, TEXT("Mabel's shop"), TEXT("M"), Gold, [this] { Open(EScreen::Shop); }, [this] { return !InRun() && Save->Mission > Tale::Dogs; } });
	Spots.Add({ Story->Inside("MilkBar", 560, 330), 210, TEXT("Order at the café"), TEXT("C"), Pink, [this] { Open(EScreen::Cafe); }, [this] { return !InRun() && Save->Mission >= Tale::Dogs; } });
	Spots.Add({ Garage + FVector(420, -340, 60), 200, TEXT("Wrench's workshop"), TEXT("W"), FLinearColor(1, .5f, .15f), [this] { Open(EScreen::Garage); }, [this, Free] { return Free() && Save->bOwnsCar; } });
	AddRoofSpots();
	const FVector Pier = City->Place("Pier").Pos;
	if (!Rod)
	{
		Rod = GetWorld()->SpawnActor<AStaticMeshActor>(Pier + FVector(210, 440, 18), FRotator(0, 90, 0));
		Rod->SetMobility(EComponentMobility::Movable);
		Rod->GetStaticMeshComponent()->SetStaticMesh(ACity::Kit("FishRod"));
	}
	Spots.Add({ Pier + FVector(250, 330, 60), 190, TEXT("Fish off the pier"), TEXT("F"), Teal, [this] { StartFishing(); }, [this, Free] { return Free() && !FishState; } });
	Spots.Add({ City->Place("Market").Pos + FVector(-1150, 0, 60), 260, TEXT("Sell your catch"), TEXT("$"), FLinearColor(1, .72f, .2f), [this] { SellCatch(); }, [this, Free] { return Free() && Save->Bag.Num() > 0; } });
	Spots.Add({ Story->Inside("Arcade", 510, 510), 170, TEXT("Sardine Drop, $2 a go"), TEXT("A"), FLinearColor(.75f, .55f, 1), [this]
	{
		if (Save->Money < 2)
		{
			Pop(TEXT("Two dollars. You do not have two dollars"));
			return;
		}
		Save->Money -= 2;
		NLSound::Play(this, "Coin", .6f);
		StartArcade();
	}, Free });
	const FVector Rack = Story->Inside("DecoPink", -245, 230) - FVector(0, 0, 60);
	if (!Stall)
	{
		Stall = GetWorld()->SpawnActor<AStaticMeshActor>(Rack, FRotator(0, City->Place("DecoPink").Yaw, 0));
		Stall->SetMobility(EComponentMobility::Movable);
		Stall->GetStaticMeshComponent()->SetStaticMesh(ACity::Kit("ClothesRack"));
	}
	Spots.Add({ Story->Inside("DecoPink", -335, 230), 170, TEXT("Try on clothes"), TEXT("V"), FLinearColor(.75f, .55f, 1), [this] { Open(EScreen::Wardrobe); }, [this] { return !InRun() && Save->Mission > 0; } });
	Spots.Add({ Bar + FVector(420, 60, 60), 190, TEXT("Milk round"), TEXT("D"), Teal, [this]
	{
		TArray<FVector> Gates;
		FVector P = Cat->Spot();
		float Far = 0;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector N = Town->CornerAt(FMath::RandHelper(5), FMath::RandHelper(4), FMath::RandHelper(4));
			if (FVector::Dist2D(N, P) < 2500) { --i; continue; }
			Far += FMath::Abs(N.X - P.X) + FMath::Abs(N.Y - P.Y);
			Gates.Add(N);
			P = N;
		}
		StartRun(TEXT("Milk round"), Gates, 16 + Far / 440, false, 260, [this](bool bWon, float)
		{
			if (bWon)
			{
				++Save->Deliveries;
				Earn(120);
				Banner(TEXT("Delivered"), TEXT("Not a drop spilled   +$120"));
			}
		});
	}, [this, Free] { return Free() && Save->Mission > Tale::Dogs; } });
	Spots.Add({ Garage + FVector(520, 60, 60), 260, TEXT("Street race"), TEXT("R"), FLinearColor(1, .25f, .18f), [this]
	{
		ACar* Mine = nullptr;
		auto Find = [&] { Mine = nullptr; for (ACar* C : Town->Cars) { if (IsValid(C) && C->bOwned && !C->IsWreck()) { Mine = C; } } };
		Find();
		if (!Mine)
		{
			Story->ParkOwnCar(FVector(600, -ATown::Lane, 80), 0); // Wrench has a spare
			Find();
		}
		if (Mine)
		{
			Mine->Health = FMath::Max(Mine->Health, Mine->MaxHealth * .9f);
		}
		if (Mine && !Cat->Car && !Mine->IsWreck())
		{
			Story->ClearStreet(FVector(600, -ATown::Lane, 80), 900);
			Mine->Velocity = FVector::ZeroVector;
			Mine->SetActorLocationAndRotation(FVector(600, -ATown::Lane, 80), FRotator(0, 0, 0));
			Cat->EnterCar(Mine, false);
		}
		TArray<FVector> Gates;
		for (const FIntPoint P : { FIntPoint(3, 2), FIntPoint(3, 1), FIntPoint(2, 1), FIntPoint(1, 1), FIntPoint(1, 2), FIntPoint(1, 3), FIntPoint(1, 4), FIntPoint(2, 4), FIntPoint(3, 4), FIntPoint(3, 3), FIntPoint(3, 2), FIntPoint(2, 2) })
		{
			Gates.Add(Town->Node(P) + FVector(0, 0, 60));
		}
		StartRun(TEXT("Street race"), Gates, 90, true, 640, [this](bool bWon, float Time)
		{
			if (bWon)
			{
				const bool bBest = Save->RaceBest == 0 || Time < Save->RaceBest;
				Save->RaceBest = bBest ? Time : Save->RaceBest;
				Earn(250);
				Banner(bBest ? TEXT("New best time") : TEXT("Finished"), FString::Printf(TEXT("%.1f seconds   +$250"), Time));
			}
		});
	}, [this, Free] { return Free() && Save->bOwnsCar; } });
	Spots.Add({ Garage + FVector(-480, 40, 60), 200, TEXT("Taxi shift"), TEXT("X"), Gold, [this]
	{
		static const TCHAR* const Fares[][2] = {
				{ TEXT("The pier, please. I have a date. Do I smell of fish? Be honest."), TEXT("Not a scratch. Are you sure you're a taxi?") },
				{ TEXT("I'm late for work. I was late yesterday too. Please hurry, but emotionally."), TEXT("My boss isn't in yet! I love you!") },
				{ TEXT("Follow that car! ...Sorry. I've always wanted to say that."), TEXT("Best ride of my life. I'm telling everyone.") },
				{ TEXT("Can you turn the radio down? Oh. That's your purring."), TEXT("I nearly fell asleep. Five stars.") },
				{ TEXT("My sofa just got delivered. I'm the one who has to meet it."), TEXT("Home! Do you want the box? I'm keeping the box, sorry.") },
				{ TEXT("Anywhere but home. The washing-up is there."), TEXT("Oh. This is my house. Fine. Fine.") } };
		ACar* Mine = Story->OwnCar();
		if (!Mine || Mine->IsWreck())
		{
			Story->ParkOwnCar(FVector(600, -ATown::Lane, 80), 0);
			Mine = Story->OwnCar();
		}
		if (!Mine)
		{
			return;
		}
		Mine->Health = Mine->MaxHealth; // Nobody hails a wreck
		Story->ClearStreet(FVector(600, -ATown::Lane, 80), 900);
		Mine->Velocity = FVector::ZeroVector;
		Mine->SetActorLocationAndRotation(FVector(600, -ATown::Lane, 80), FRotator::ZeroRotator);
		Cat->EnterCar(Mine, false);
		TArray<FVector> Gates;
		TArray<FString> Said;
		FVector P(600, 0, 60);
		float Far = 0;
		const int32 First = FMath::RandHelper(UE_ARRAY_COUNT(Fares));
		while (Gates.Num() < 6) // Three fares, each with a place to pick up and a place to drop off
		{
			const FVector N = Town->Node(FIntPoint(FMath::RandHelper(5), FMath::RandHelper(5))) + FVector(0, 0, 60);
			if (FVector::Dist2D(N, P) < 4000)
			{
				continue;
			}
			Far += FMath::Abs(N.X - P.X) + FMath::Abs(N.Y - P.Y);
			Said.Add(Fares[(First + Gates.Num() / 2) % UE_ARRAY_COUNT(Fares)][Gates.Num() % 2]);
			Gates.Add(N);
			P = N;
		}
		StartRun(TEXT("Taxi shift"), Gates, 30 + Far / 640, true, 640, [this](bool bWon, float)
		{
			const int32 Paid = RunAt / 2 * 60 + (bWon ? 60 : 0); // Late is late, but nobody rides for free
			if (Paid > 0)
			{
				Earn(Paid);
				Banner(bWon ? TEXT("Shift over") : TEXT("Out of time"), FString::Printf(TEXT("Fares counted   +$%d"), Paid));
			}
		});
		RunSaid = Said;
	}, [this, Free] { return Free() && Save->bOwnsCar; } });
	const FVector Roof = Story->RoofOf("Home", 300, -350);
	Spots.Add({ Roof, 200, TEXT("Rooftop trial"), TEXT("T"), Teal, [this]
	{
		// Hop to the nearest roof that has not been used yet
		TArray<FVector> Gates;
		TArray<FBox2D> Left = City->RoofBoxes();
		FVector2D P(Cat->Spot());
		Left.RemoveAll([P](const FBox2D& B) { return B.IsInside(P); });
		for (int32 i = 0; i < 7 && Left.Num(); ++i)
		{
			Left.Sort([P](const FBox2D& A, const FBox2D& B) { return A.ComputeSquaredDistanceToPoint(P) < B.ComputeSquaredDistanceToPoint(P); });
			P = Left[0].GetCenter() + FVector2D(0, 200);
			Left.RemoveAt(0);
			FHitResult Hit;
			GetWorld()->LineTraceSingleByChannel(Hit, FVector(P, 6000), FVector(P, 0), ECC_WorldStatic);
			Gates.Add(Hit.ImpactPoint + FVector(0, 0, 50));
		}
		StartRun(TEXT("Rooftop trial"), Gates, 130, false, 300, [this](bool bWon, float Time)
		{
			if (bWon)
			{
				const bool bBest = Save->RoofBest == 0 || Time < Save->RoofBest;
				Save->RoofBest = bBest ? Time : Save->RoofBest;
				Earn(200);
				Banner(bBest ? TEXT("New best time") : TEXT("Finished"), FString::Printf(TEXT("%.1f seconds   +$200"), Time));
			}
		});
	}, Free });
	static const TMap<FString, EIcon> Signs = { { TEXT("H"), EIcon::House }, { TEXT("M"), EIcon::Slingshot }, { TEXT("C"), EIcon::Cup }, { TEXT("W"), EIcon::Wrench }, { TEXT("F"), EIcon::Fish }, { TEXT("$"), EIcon::Coin },
		{ TEXT("A"), EIcon::Pad }, { TEXT("V"), EIcon::Hanger }, { TEXT("D"), EIcon::Present }, { TEXT("R"), EIcon::Flag }, { TEXT("X"), EIcon::Car }, { TEXT("T"), EIcon::Moon } };
	for (FSpot& Q : Spots) { Q.Icon = Signs.FindRef(Q.Letter, EIcon::Paw); }
	AddShops();
}

bool ANLGame::OfferUse(FString& Prompt)
{
	if (Screen != EScreen::Play)
	{
		return false;
	}
	if ((Town->Paws() > 0 && Story->OfferSoul(Prompt)) || Story->Offer(Prompt) || Story->OfferSoul(Prompt)) // A hiding place comes before anybody who only says no
	{
		return true;
	}
	if (Cat->Car)
	{
		return false;
	}
	for (const FSpot& S : Spots)
	{
		if (S.Shown() && FVector::Dist(S.At, Cat->Spot()) < S.Reach)
		{
			Prompt = KeyName("Use") + TEXT("  ") + S.Prompt;
			return true;
		}
	}
	if (EventKind == 2 && Victim.IsValid() && FVector::Dist(Victim->GetActorLocation(), Cat->Spot()) < 260)
	{
		Prompt = KeyName("Use") + TEXT("  Lend them $5");
		return true;
	}
	if (const int32 i = ThingNear(); i >= 0)
	{
		Prompt = KeyName("Use") + TEXT("  ") + ThingPrompt(i);
		return true;
	}
	if (Story->OfferChat(Prompt))
	{
		return true;
	}
	if (EventKind == 3)
	{
		Prompt = KeyName("Use") + TEXT("  Race Munji to the fountain");
		return true;
	}
	if (PocketTarget())
	{
		Prompt = KeyName("Use") + TEXT("  Pick a pocket");
		return true;
	}
	if (Resident())
	{
		Prompt = KeyName("Use") + TEXT("  Talk");
		return true;
	}
	return false;
}

void ANLGame::Use()
{
	FString Unused;
	if (Town->Paws() > 0 && Story->OfferSoul(Unused))
	{
		Story->UseSoul();
		return;
	}
	if (Story->Offer(Unused))
	{
		Story->Use();
		return;
	}
	if (Story->OfferSoul(Unused))
	{
		Story->UseSoul();
		return;
	}
	for (const FSpot& S : Spots)
	{
		if (S.Shown() && FVector::Dist(S.At, Cat->Spot()) < S.Reach)
		{
			NLSound::Play(this, "Pick", .6f);
			S.Do();
			return;
		}
	}
	const bool bStranger = EventKind == 2 && Victim.IsValid() && FVector::Dist(Victim->GetActorLocation(), Cat->Spot()) < 260;
	const int32 Thing = bStranger ? -1 : ThingNear();
	if (Thing >= 0)
	{
		UseThing(Thing);
	}
	else if (!bStranger && Story->OfferChat(Unused))
	{
		Story->UseChat();
	}
	else if (bStranger || EventKind == 3)
	{
		AnswerEvent();
	}
	else if (AFolk* F = PocketTarget())
	{
		PickPocket(F);
	}
	else if (AFolk* R = Resident())
	{
		Greet(R);
	}
}

float ANLGame::FishNear() const
{
	float Least = 1e9f;
	for (const AActor* A : Fishes)
	{
		Least = IsValid(A) ? FMath::Min(Least, float(FVector::Dist(A->GetActorLocation(), Cat->Spot()))) : Least;
	}
	return Least;
}

void ANLGame::StartRun(const FString& Name, const TArray<FVector>& Gates, float Seconds, bool bCar, float Reach, TFunction<void(bool, float)> Then)
{
	RunName = Name;
	RunSaid.Reset();
	RunGates = Gates;
	RunAt = 0;
	Seconds *= (Prefs->bGentle ? 1.4f : 1) * (!bCar ? 1 : Prefs->DriveStyle == 0 ? 1.45f : Prefs->DriveStyle == 1 ? 1.3f : 1.1f); // The limits were set for faster cars
	RunLeft = RunLimit = Seconds;
	bRunCar = bCar;
	RunReach = Reach;
	RunThen = Then;
	Banner(Name, FString::Printf(TEXT("%d stops in %.0f seconds"), Gates.Num(), Seconds));
}

void ANLGame::TickRun(float DeltaSeconds)
{
	if (!GateMark)
	{
		GateMark = GetWorld()->SpawnActor<AActor>();
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(GateMark);
		GateMark->SetRootComponent(M);
		M->SetMobility(EComponentMobility::Movable);
		M->SetStaticMesh(ACity::Kit("Marker"));
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->RegisterComponent();
	}
	GateMark->SetActorHiddenInGame(!InRun());
	if (!bTest)
	{
		Town->WantCars = InRun() && bRunCar ? 6 : 13; // Give racers some room
	}
	const bool bOnFoot = InRun() && bRunCar && !Cat->Car;
	if (bOnFoot && !bLostCar)
	{
		Pop(TEXT("Grab another car!"));
	}
	bLostCar = bOnFoot;
	if (!InRun())
	{
		if (Racer.IsValid()) // However the race ended, she comes back
		{
			Racer->Dash = FVector::ZeroVector;
			Racer = nullptr;
		}
		return;
	}
	RunLeft -= DeltaSeconds;
	const FVector G = RunGates[RunAt];
	if (Racer.IsValid() && FVector::Dist2D(G, Racer->GetActorLocation()) < RunReach) { RunLeft = 0; } // Munji got there first
	GateMark->SetActorLocation(G - FVector(0, 0, 50));
	GateMark->SetActorScale3D(FVector(RunReach / 110, RunReach / 110, bRunCar ? 5 : 8));
	if (FVector::Dist2D(G, Cat->Spot()) < RunReach && FMath::Abs(G.Z - Cat->Spot().Z) < 320)
	{
		NLSound::Play(this, "Coin", .6f, 1 + RunAt * .05f);
		if (RunSaid.IsValidIndex(RunAt))
		{
			Pop(RunSaid[RunAt]);
			PopTime = 4.5f;
		}
		++RunAt;
	}
	if (RunAt >= RunGates.Num() || RunLeft <= 0)
	{
		const bool bWon = RunAt >= RunGates.Num();
		RunGates.Reset();
		if (!bWon)
		{
			Banner(TEXT("Out of time"), RunName, false);
			NLSound::Play(this, "Lose", .6f);
		}
		else
		{
			NLSound::Play(this, "Win", .8f);
		}
		if (RunThen)
		{
			RunThen(bWon, RunLimit - RunLeft);
		}
		SaveGame();
	}
}

void ANLGame::TickSardines(float DeltaSeconds)
{
	for (int32 i = 0; i < Fishes.Num(); ++i)
	{
		AActor* A = Fishes[i];
		if (!A)
		{
			continue;
		}
		const float D = FVector::Dist(A->GetActorLocation(), Cat->Spot());
		if (D > 9000)
		{
			continue;
		}
		A->AddActorWorldRotation(FRotator(0, 110 * DeltaSeconds, 0));
		if (D < 120 && !Story->InScene())
		{
			A->Destroy();
			Fishes[i] = nullptr;
			Save->Sardines |= 1 << i;
			const int32 N = FMath::CountBits(uint64(uint32(Save->Sardines)));
			NLSound::Play(this, "Fish", .9f);
			if (N == Fishes.Num())
			{
				Earn(1000);
				Banner(TEXT("Every last sardine"), TEXT("Port Clawdia has nothing left to hide   +$1000"));
			}
			else
			{
				Earn(50);
				Pop(FString::Printf(TEXT("Golden sardine   %d of %d"), N, Fishes.Num()));
			}
			SaveGame();
		}
	}
}

// ------------------------------------------------------------- menus

void ANLGame::Open(EScreen S)
{
	if (S == EScreen::Settings || S == EScreen::Keys || S == EScreen::Cats || S == EScreen::Slots)
	{
		if (Screen != EScreen::Settings && Screen != EScreen::Keys)
		{
			Before = Screen;
		}
	}
	const EScreen Last = Screen;
	Screen = S;
	bAtTitle = S == EScreen::Title || (bAtTitle && S != EScreen::Play);
	Pick = 0;
	Capture = -1;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bPlay = S == EScreen::Play;
	const bool bFromTitle = Before == EScreen::Title || Before == EScreen::Slots;
	const bool bLive = bPlay || S == EScreen::Title || ((S == EScreen::Slots || S == EScreen::Cats || S == EScreen::Settings || S == EScreen::Keys) && bFromTitle);
	UGameplayStatics::SetGamePaused(this, !bLive && S != EScreen::Cats && S != EScreen::Wardrobe);
	Cat->bFrozen = !bPlay || Story->InScene();
	PC->SetShowMouseCursor(!bPlay);
	if (bPlay)
	{
		PC->SetInputMode(FInputModeGameOnly());
		if (!Story->InScene())
		{
			PC->SetViewTarget(Cat);
		}
	}
	else
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Mode);
	}
	if (S == EScreen::Title)
	{
		PC->SetViewTarget(Eye);
		City->SetHour(18.6f);
		if (Last != EScreen::Slots && Last != EScreen::Settings) { Story->Welcome(); }
	}
	if (S == EScreen::Photo)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		FVector From;
		PC->GetPlayerViewPoint(From, PhotoLook);
		PhotoLook.Roll = 0;
		PhotoZoom = 74;
		bPhotoBare = false;
		Eye->SetActorLocationAndRotation(From, PhotoLook);
		PC->SetViewTarget(Eye);
	}
	if (S == EScreen::Cats)
	{
		PickedCat = Pick = Cat->CatIndex;
		PC->SetViewTarget(Eye);
	}
	if (S == EScreen::Wardrobe)
	{
		PC->SetViewTarget(Eye);
	}
	else if (Last == EScreen::Wardrobe)
	{
		Cat->Dress(Save->Worn);
	}
	BuildMenu();
	if (HasCards() && Last != S)
	{
		Say(0);
	}
	if (!bPlay && Last != S)
	{
		NLSound::Play(this, "Pick", .4f);
	}
}

void ANLGame::Choose(const FString& Title, const FString& Text, const FString& A, const FString& B, TFunction<void(int32)> Then)
{
	ChoiceTitle = Title;
	ChoiceText = Text;
	ChoiceThen = Then;
	Open(EScreen::Choice);
	Items.Reset();
	for (int32 i = 0; i < 2; ++i)
	{
		FMenuItem M;
		M.Label = i ? B : A;
		M.Act = [this, i]
		{
			const TFunction<void(int32)> Then = ChoiceThen;
			Open(EScreen::Play);
			Then(i);
		};
		Items.Add(M);
	}
}

void ANLGame::BuildMenu()
{
	Items.Reset();
	auto Add = [this](const FString& Label, TFunction<void()> Act, bool bOn = true, const FString& Value = FString(), TFunction<void(int32)> Nudge = nullptr)
	{
		FMenuItem M;
		M.Label = Label;
		M.Value = Value;
		M.Act = Act;
		M.Nudge = Nudge;
		M.bOn = bOn;
		Items.Add(M);
	};
	auto Percent = [](float V) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100)); };
	auto Sell = [this, &Add](const FString& Label, int32 Cost, bool bOn, TFunction<void()> Give)
	{
		Add(Label, [this, Cost, Give]
		{
			if (Save->Money < Cost)
			{
				NLSound::Play(this, "Bad", .5f);
				return;
			}
			Save->Money -= Cost;
			Give();
			NLSound::Play(this, "Coin", .7f);
			SaveGame();
			const int32 P = Pick;
			BuildMenu();
			Pick = FMath::Min(P, Items.Num() - 1);
		}, bOn && Save->Money >= Cost, FString::Printf(TEXT("$%d"), Cost));
	};
	switch (Screen)
	{
	case EScreen::Title:
		Add(TEXT("Play"), [this] { Open(EScreen::Slots); });
		Add(TEXT("Settings"), [this] { Open(EScreen::Settings); });
		Add(TEXT("Quit"), [] { FPlatformMisc::RequestExit(false); });
		break;
	case EScreen::Slots:
		for (int32 i = 0; i < 3; ++i)
		{
			const UNLSave* S = Peek(i);
			if (S)
			{
				Add(FString::Printf(TEXT("%d.  %s.  %s"), i + 1, CatKinds[FMath::Clamp(S->CatIndex, 0, 5)].Name, S->Mission >= Tale::Count ? TEXT("Story finished") : *FString::Printf(TEXT("Mission %d of 9"), S->Mission + 1)),
					[this, i] { LoadGame(i); });
			}
			else
			{
				Add(FString::Printf(TEXT("%d.  New game"), i + 1), [this, i] { PickedSlot = i; Before = EScreen::Slots; Open(EScreen::Cats); });
			}
		}
		for (int32 i = 0; i < 3; ++i)
		{
			if (Peek(i))
			{
				Add(FString::Printf(TEXT("Start slot %d again"), i + 1), [this, i]
				{
					PickedSlot = i;
					Choose(TEXT("Start again?"), FString::Printf(TEXT("This replaces the save in slot %d once you pick a cat."), i + 1), TEXT("Keep my save"), TEXT("Start again"), [this](int32 A)
					{
						if (A) // The question closed into the game. Picking a cat must still be a new game, not a change of clothes
						{
							Screen = EScreen::Slots;
							bAtTitle = true;
						}
						Open(A ? EScreen::Cats : EScreen::Title);
					});
				});
			}
		}
		break;
	case EScreen::Cats:
		for (int32 i = 0; i < 6; ++i)
		{
			Add(CatKinds[i].Name, [this, i]
			{
				if (Before == EScreen::Play)
				{
					Cat->SetCat(i);
					Open(EScreen::Play);
					SaveGame();
				}
				else
				{
					NewGame(PickedSlot, i);
				}
			});
		}
		break;
	case EScreen::Quests:
	{
		auto Row = [this](const FString& Name, const FString& Value, bool bCan, TFunction<void()> Act)
		{
			FMenuItem M;
			M.Label = Name;
			M.Value = Value;
			M.bOn = bCan;
			M.Act = Act;
			Items.Add(M);
		};
		auto Follow = [this](const FString& Id) { return [this, Id] { Save->Tracked = Id; Open(EScreen::Play); }; };
		if (const FMission* M = Story->Current())
		{
			Row(M->Title, TEXT("Doing it now"), true, [this] { Open(EScreen::Play); });
		}
		const bool bBusy = Story->InMission();
		bool bSide = false;
		for (int32 i = 0; i < Story->Quests.Num(); ++i)
		{
			bSide |= Story->QuestOpen(i) && Story->Quests[i].Id == Save->Tracked;
		}
		if (Story->Mission < 0 && Save->Mission < Story->Missions.Num())
		{
			const FMission& M = Story->Missions[Save->Mission];
			Row(M.Title, bBusy || bSide ? TEXT("Story") : TEXT("Following"), !bBusy, Follow(FString()));
		}
		for (int32 i = 0; i < Story->Quests.Num(); ++i)
		{
			if (Story->QuestOpen(i) && i != Story->Quest)
			{
				Row(Story->Quests[i].M.Title, !bBusy && Story->Quests[i].Id == Save->Tracked ? FString(TEXT("Following")) : Story->Quests[i].M.Giver, !bBusy, Follow(Story->Quests[i].Id));
			}
		}
		for (int32 i = 0; i < Story->Quests.Num() && Items.Num() < 12; ++i)
		{
			if (Story->QuestDone(i))
			{
				Row(Story->Quests[i].M.Title, TEXT("Done"), false, nullptr);
			}
		}
		if (Items.IsEmpty())
		{
			Row(TEXT("Nothing left to do. Go and enjoy the sun"), FString(), true, [this] { Open(EScreen::Play); });
		}
		break;
	}
	case EScreen::Pause:
		Add(TEXT("Keep playing"), [this] { Open(EScreen::Play); });
		Add(TEXT("Map"), [this] { Open(EScreen::Map); });
		Add(TEXT("Quest list"), [this] { Open(EScreen::Quests); });
		Add(TEXT("Bag"), [this] { Open(EScreen::Bag); });
		Add(TEXT("Take a photo"), [this] { Open(EScreen::Photo); });
		Add(TEXT("Travel album"), [this] { Open(EScreen::Album); });
		if (Story->InMission() && Save->Mission > 0)
		{
			Add(TEXT("Leave this mission"), [this] { Open(EScreen::Play); Story->Quit(); });
		}
		if (InRun())
		{
			Add(TEXT("Give up this run"), [this] { RunGates.Reset(); Open(EScreen::Play); });
		}
		Add(TEXT("Settings"), [this] { Open(EScreen::Settings); });
		Add(TEXT("Save and leave to title"), [this]
		{
			SaveGame();
			if (Story->InMission())
			{
				Story->Quit();
			}
			Town->ClearHeat();
			RunGates.Reset();
			Cat->LeaveCar();
			Before = EScreen::Title;
			Open(EScreen::Title);
		});
		break;
	case EScreen::Settings:
	{
		auto Slide = [this](float& V, float Step, float Lo, float Hi) { return [this, &V, Step, Lo, Hi](int32 D) { V = FMath::Clamp(V + D * Step, Lo, Hi); ApplyPrefs(false); }; };
		static const TCHAR* Levels[] = { TEXT("Low"), TEXT("Medium"), TEXT("High") };
		Add(TEXT("Language"), nullptr, true, Prefs->Tongue == int32(ETongue::Korean) ? TEXT("한국어") : TEXT("English"), [this](int32 D)
		{
			Prefs->Tongue = (Prefs->Tongue + D + int32(ETongue::Count)) % int32(ETongue::Count);
			ApplyPrefs(false);
		});
		Add(TEXT("Look speed"), nullptr, true, Percent(Prefs->Look), Slide(Prefs->Look, .1f, .2f, 3));
		Add(TEXT("Sound effects"), nullptr, true, Percent(Prefs->Effects), Slide(Prefs->Effects, .1f, 0, 1));
		Add(TEXT("Music"), nullptr, true, Percent(Prefs->Music), Slide(Prefs->Music, .1f, 0, 1));
		Add(TEXT("Graphics"), nullptr, true, Levels[FMath::Clamp(Prefs->Quality, 0, 2)], [this](int32 D) { Prefs->Quality = FMath::Clamp(FMath::Min(Prefs->Quality, 2) + D, 0, 2); ApplyPrefs(true); });
		Add(TEXT("Full screen"), nullptr, true, Prefs->bFullscreen ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bFullscreen = !Prefs->bFullscreen; ApplyPrefs(true); });
		Add(TEXT("Flip vertical look"), nullptr, true, Prefs->bInvertY ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bInvertY = !Prefs->bInvertY; ApplyPrefs(false); });
		Add(TEXT("Camera shake"), nullptr, true, Prefs->bShake ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bShake = !Prefs->bShake; ApplyPrefs(false); });
		Add(TEXT("Motion blur"), nullptr, true, Prefs->bBlur ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bBlur = !Prefs->bBlur; ApplyPrefs(false); });
		Add(TEXT("Action camera"), nullptr, true, Prefs->bAction ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bAction = !Prefs->bAction; ApplyPrefs(false); });
		Add(TEXT("Gentle mode"), nullptr, true, Prefs->bGentle ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bGentle = !Prefs->bGentle; ApplyPrefs(false); });
		Add(TEXT("Reduce flashes"), nullptr, true, Prefs->bCalm ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bCalm = !Prefs->bCalm; ApplyPrefs(false); });
		static const TCHAR* Drives[] = { TEXT("Easy"), TEXT("Normal"), TEXT("Sporty") };
		Add(TEXT("Driving"), nullptr, true, Drives[FMath::Clamp(Prefs->DriveStyle, 0, 2)], [this](int32 D) { Prefs->DriveStyle = (Prefs->DriveStyle + D + 3) % 3; ApplyPrefs(false); });
		Add(TEXT("Show controls"), nullptr, true, Prefs->bHints ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bHints = !Prefs->bHints; HelpTime = 0; ApplyPrefs(false); });
		Add(TEXT("Controls"), [this] { Open(EScreen::Keys); });
		Add(TEXT("Back"), [this] { StorePrefs(); Open(Before); });
		break;
	}
	case EScreen::Keys:
		for (int32 i = 0; i < KeyBinds().Num(); ++i)
		{
			Add(KeyBinds()[i].Label, [this, i] { Capture = i; }, true, KeyLabel(KeyBinds()[i].Key));
		}
		Add(TEXT("Restore defaults"), [this] { for (FKeyBind& B : KeyBinds()) { B.Key = B.Default; } StorePrefs(); BuildMenu(); });
		Add(TEXT("Back"), [this] { StorePrefs(); Open(EScreen::Settings); });
		break;
	case EScreen::Map:
		Add(TEXT("Back"), [this] { Open(EScreen::Play); });
		break;
	case EScreen::Shop:
	case EScreen::Cafe:
	case EScreen::Wardrobe:
	case EScreen::Roof:
	case EScreen::Smith:
	case EScreen::Music:
	case EScreen::Furniture:
	case EScreen::Night:
	case EScreen::Bag:
		StockShop();
		break;
	case EScreen::Stops:
		for (int32 i = 0; i < BusStops.Num(); ++i)
		{
			const bool bKnown = Save->Stops.Contains(BusStops[i].Name);
			Add(bKnown ? BusStops[i].Name : FString(TEXT("A stop you have not found yet")), [this, i]
			{
				Open(EScreen::Play);
				FadeIn(1.6f);
				const FStop& B = BusStops[i];
				Cat->Place(B.At + FRotator(0, B.Yaw, 0).Vector() * 110 + FVector(0, 0, 60), B.Yaw);
				City->SetHour(FMath::Fmod(City->Hour + .25f, 24.f));
				NLSound::Play(this, "Horn", .3f, .8f);
				SaveGame();
			}, bKnown && i != StopAt, i == StopAt ? TEXT("You are here") : bKnown ? *FString::Printf(TEXT("%d m"), FMath::RoundToInt32(FVector::Dist2D(BusStops[i].At, Cat->Spot()) / 100)) : TEXT(""));
		}
		Add(TEXT("Leave"), [this] { Open(EScreen::Play); });
		break;
	case EScreen::Album:
		for (const FPage& P : Pages)
		{
			Add(P.Name, [] {}, true, Save->Album.Contains(P.Name) ? TEXT("Got it") : TEXT("Empty"));
		}
		{
			int32 Found = 0;
			const TArray<FKindness> All = Kindnesses();
			for (const FKindness& K : All) { Found += K.bFound; }
			Add(TEXT("Small kindnesses"), [] {}, true, FString::Printf(TEXT("%d of %d"), Found, All.Num()));
		}
		Add(TEXT("Close the album"), [this] { Open(EScreen::Play); });
		break;
	case EScreen::Garage:
	{
		auto Fit = [this] { Story->TuneRide(); };
		for (int32 i = 0; i < CarPaints.Num(); ++i)
		{
			Sell(CarPaints[i].Name, 40, Save->Paint != i, [this, i, Fit] { Save->Paint = i; Fit(); });
		}
		const int32 Costs[] = { 150, 300, 600, 600 };
		Sell(Save->Engine < 3 ? FString::Printf(TEXT("Bigger engine, %d of 3"), Save->Engine + 1) : FString(TEXT("The biggest engine there is")), Costs[FMath::Clamp(Save->Engine, 0, 3)], Save->Engine < 3, [this, Fit] { ++Save->Engine; Fit(); });
		Sell(Save->Armour < 3 ? FString::Printf(TEXT("Tougher body, %d of 3"), Save->Armour + 1) : FString(TEXT("As tough as it gets")), Costs[FMath::Clamp(Save->Armour, 0, 3)], Save->Armour < 3, [this, Fit] { ++Save->Armour; Fit(); });
		ACar* Mine = Story->OwnCar();
		Sell(TEXT("Hammer out the dents"), 30, Mine && !Mine->IsWreck() && Mine->Health < Mine->MaxHealth, [Mine] { Mine->Health = Mine->MaxHealth; });
		Add(TEXT("Leave"), [this] { Open(EScreen::Play); });
		break;
	}
	case EScreen::Ending:
		Add(TEXT("Keep playing"), [this] { Open(EScreen::Play); });
		Add(TEXT("Title screen"), [this] { SaveGame(); Before = EScreen::Title; Open(EScreen::Title); });
		break;
	default:
		break;
	}
	DressMenu();
}

/** Gives every row its picture, and something to say about it beside the list. */
void ANLGame::DressMenu()
{
	struct FLookOf { EIcon Icon; const TCHAR* Help; };
	static const TMap<FString, FLookOf> Looks = {
		{ TEXT("Play"), { EIcon::Play } }, { TEXT("Keep playing"), { EIcon::Play } }, { TEXT("Quit"), { EIcon::Leave } }, { TEXT("Leave"), { EIcon::Leave } }, { TEXT("Close the album"), { EIcon::Leave } }, { TEXT("Back"), { EIcon::Back } },
		{ TEXT("Settings"), { EIcon::Gear } }, { TEXT("Map"), { EIcon::Map } }, { TEXT("Quest list"), { EIcon::List } }, { TEXT("Bag"), { EIcon::Present } }, { TEXT("Take a photo"), { EIcon::Camera } }, { TEXT("Travel album"), { EIcon::Book } },
		{ TEXT("Leave this mission"), { EIcon::Leave } }, { TEXT("Give up this run"), { EIcon::Flag } }, { TEXT("Save and leave to title"), { EIcon::House } }, { TEXT("Title screen"), { EIcon::House } }, { TEXT("Restore defaults"), { EIcon::Back } },
		{ TEXT("Language"), { EIcon::Globe, TEXT("Everything on screen, from menus to gossip") } },
		{ TEXT("Look speed"), { EIcon::Eye, TEXT("How fast the camera turns") } },
		{ TEXT("Sound effects"), { EIcon::Speaker, TEXT("Meows, claws, crashes") } },
		{ TEXT("Music"), { EIcon::Note, TEXT("Turn it down if the neighbours complain") } },
		{ TEXT("Graphics"), { EIcon::Screen, TEXT("High looks best. Go lower if the game stutters") } },
		{ TEXT("Full screen"), { EIcon::Screen, TEXT("Off puts the game in a window") } },
		{ TEXT("Flip vertical look"), { EIcon::Arrow, TEXT("Push up to look down") } },
		{ TEXT("Camera shake"), { EIcon::Exclaim, TEXT("The bump when something goes bang") } },
		{ TEXT("Motion blur"), { EIcon::Car, TEXT("A little smear when you go fast") } },
		{ TEXT("Action camera"), { EIcon::Camera, TEXT("Slow motion for the best hits") } },
		{ TEXT("Gentle mode"), { EIcon::Shield, TEXT("Fights hurt less and timers run longer") } },
		{ TEXT("Reduce flashes"), { EIcon::Sun, TEXT("No bright flashes in fights, for tired or sensitive eyes") } },
		{ TEXT("Driving"), { EIcon::Car, TEXT("Easy brakes for you in tight turns. Sporty lets you slide") } },
		{ TEXT("Show controls"), { EIcon::List, TEXT("Keeps the list of keys on screen") } },
		{ TEXT("Controls"), { EIcon::Pad, TEXT("Change the keys") } },
		{ TEXT("A pint of the good stuff. Full health"), { EIcon::Heart, TEXT("Milk, straight from the fridge. Everything stops hurting") } },
		{ TEXT("One spare life"), { EIcon::Paw, TEXT("You can carry nine. Try not to need this") } },
		{ TEXT("A cardboard box"), { EIcon::Present, TEXT("Comes free with a sofa, and beats the sofa") } },
		{ TEXT("Lettuce patch"), { EIcon::Sun, TEXT("Lettuce, herbs and one very proud tomato") } },
		{ TEXT("Fairy lights"), { EIcon::Star, TEXT("Come back up after dark and you will see") } },
		{ TEXT("Wooden deck, melon included"), { EIcon::Sofa, TEXT("Lie down for an hour. Friends welcome") } },
		{ TEXT("Barbecue"), { EIcon::Fish, TEXT("Off the hook and onto the grill") } },
		{ TEXT("Record player"), { EIcon::Note, TEXT("Your own music, all the way down to the street") } },
		{ TEXT("Fish tank, for looking only"), { EIcon::Fish, TEXT("They are friends. They are not lunch") } },
		{ TEXT("Telescope"), { EIcon::Eye, TEXT("Finds whatever glitters nearby") } },
		{ TEXT("Cat tower"), { EIcon::House, TEXT("The highest seat in the house") } },
		{ TEXT("Hammer out the dents"), { EIcon::Wrench, TEXT("Good as new. Well, nearly") } } };
	static const EIcon Tools[] = { EIcon::Slingshot, EIcon::Hairball, EIcon::Yarn, EIcon::Laser };
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		FMenuItem& M = Items[i];
		if (const FLookOf* L = Looks.Find(M.Label))
		{
			M.Icon = L->Icon;
			M.Help = L->Help;
		}
		if (Screen == EScreen::Settings && !M.Value.IsEmpty())
		{
			M.Switch = M.Value == TEXT("On") ? 1 : M.Value == TEXT("Off") ? 0 : -1;
			M.Part = M.Label == TEXT("Look speed") ? (Prefs->Look - .2f) / 2.8f : M.Label == TEXT("Sound effects") ? Prefs->Effects : M.Label == TEXT("Music") ? Prefs->Music : -1;
		}
		else if (Screen == EScreen::Cats)
		{
			M.Face = CatKinds[i].Name;
		}
		else if (Screen == EScreen::Album && Pages.IsValidIndex(i))
		{
			M.Icon = Save->Album.Contains(Pages[i].Name) ? EIcon::Heart : EIcon::Pin;
		}
		else if (Screen == EScreen::Album && i == Pages.Num())
		{
			M.Icon = EIcon::Paw;
		}
		else if (Screen == EScreen::Garage && i < CarPaints.Num() + 2)
		{
			M.Swatch = i < CarPaints.Num() ? CarPaints[i].Colour : M.Swatch;
			M.Icon = i == CarPaints.Num() ? EIcon::Bolt : EIcon::Shield;
			M.Help = i < CarPaints.Num() ? TEXT("A fresh coat, dry by the time you blink") : i == CarPaints.Num() ? TEXT("Faster. Also louder") : TEXT("Takes more knocks before it starts to smoke");
		}
		else if (Screen == EScreen::Quests)
		{
			M.Icon = M.Value == TEXT("Done") ? EIcon::Tick : EIcon::Star;
			auto About = [&M](const FMission& Q)
			{
				M.Face = M.Value == TEXT("Done") ? FString() : Q.Giver;
				M.Help = !Q.Line.IsEmpty() ? Q.Line : Q.Giver.IsEmpty() ? FString(TEXT("Your story starts on the pier")) : FString::Printf(TEXT("%s wants a word"), *Q.Giver);
			};
			for (const FMission& Q : Story->Missions) { if (Q.Title == M.Label) { About(Q); } }
			for (const FQuest& Q : Story->Quests) { if (Q.M.Title == M.Label && M.Value != TEXT("Done")) { About(Q.M); } }
		}
	}
}

/** Three slow camera moves through the live town, one after the other. */
void ANLGame::TickTitle(float Dt)
{
	struct FMove { FVector From, To, LookFrom, LookTo; float Lens; };
	static const FMove Moves[] = {
		{ FVector(-95, 14330, 128), FVector(-20, 14270, 122), FVector(45, 13900, 128), FVector(95, 13900, 126), 52 }, // Munji and Leo on the pier, the town behind them
		{ FVector(-9600, 15300, 620), FVector(-6400, 15100, 760), FVector(-2500, 7500, 700), FVector(0, 7000, 700), 58 }, // Along the beach
		{ FVector(-8200, -150, 330), FVector(-6700, -120, 300), FVector(-1000, 260, 420), FVector(500, 260, 420), 60 } }; // Down the high street
	constexpr float Long = 17;
	TitleTime += Dt;
	const int32 i = FMath::FloorToInt(TitleTime / Long) % UE_ARRAY_COUNT(Moves);
	const float T = FMath::Fmod(TitleTime, Long), K = FMath::SmoothStep(0.f, 1.f, T / Long);
	Dip = FMath::Max(1 - T / .9f, 1 - (Long - T) / .9f);
	const FMove& M = Moves[i];
	const FVector P = FMath::Lerp(M.From, M.To, K);
	Eye->GetCameraComponent()->SetFieldOfView(M.Lens);
	Eye->SetActorLocationAndRotation(P, (FMath::Lerp(M.LookFrom, M.LookTo, K) - P).Rotation());
}

/** A free camera while the world holds its breath. */
void ANLGame::TickPhoto(float Dt)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (Shutter > 0)
	{
		if (--Shutter == 0)
		{
			Fade = FadeLength = .25f; // The blink comes after the picture, or the picture is black
			FillAlbum(PhotoFile);
		}
		return;
	}
	auto Hit = [PC](std::initializer_list<FKey> Keys) { for (const FKey& K : Keys) { if (PC->WasInputKeyJustPressed(K)) { return true; } } return false; };
	auto Held = [PC](const FKey& A, const FKey& B) { return (PC->IsInputKeyDown(A) ? 1.f : 0.f) - (PC->IsInputKeyDown(B) ? 1.f : 0.f); };
	if (Hit({ EKeys::Escape, KeyFor("Photo"), EKeys::Gamepad_FaceButton_Right }))
	{
		Eye->GetCameraComponent()->SetFieldOfView(62);
		City->SetStyle(PhotoStyle = 0);
		Open(EScreen::Play);
		return;
	}
	if (Hit({ EKeys::H, EKeys::Gamepad_FaceButton_Top }))
	{
		bPhotoBare = !bPhotoBare;
	}
	if (Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Left }))
	{
		PhotoStyle = (PhotoStyle + 1) % 6;
		City->SetStyle(PhotoStyle);
		NLSound::Play(this, "Pick", .4f, 1.2f);
	}
	float MX = 0, MY = 0;
	PC->GetInputMouseDelta(MX, MY);
	const float Turn = .9f * PhotoZoom / 74 * Prefs->Look;
	PhotoLook.Yaw += MX * Turn + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightX) * 90 * Dt;
	PhotoLook.Pitch = FMath::Clamp(PhotoLook.Pitch + MY * Turn + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightY) * 60 * Dt, -80.f, 80.f);
	PhotoZoom = FMath::Clamp(PhotoZoom - (Hit({ EKeys::MouseScrollUp }) ? 4 : 0) + (Hit({ EKeys::MouseScrollDown }) ? 4 : 0) - Held(EKeys::Gamepad_RightTrigger, EKeys::Gamepad_LeftTrigger) * 30 * Dt, 18.f, 100.f);
	Eye->GetCameraComponent()->SetFieldOfView(PhotoZoom);
	FVector Go = PhotoLook.Vector() * (Held(EKeys::W, EKeys::S) + PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftY)) + FRotationMatrix(PhotoLook).GetUnitAxis(EAxis::Y) * (Held(EKeys::D, EKeys::A) + PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX)) + FVector(0, 0, Held(EKeys::E, EKeys::Q));
	Go = Go.GetClampedToMaxSize(1) * Dt * (PC->IsInputKeyDown(EKeys::LeftShift) ? 900 : 340);
	const FVector Was = Eye->GetActorLocation(), Middle = Cat->Spot();
	FVector Next = Middle + (Was + Go - Middle).GetClampedToMaxSize(1400);
	FHitResult Wall;
	if (!Go.IsNearlyZero() && GetWorld()->SweepSingleByChannel(Wall, Was, Next, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(14)) && !Wall.bStartPenetrating)
	{
		Next = Wall.Location;
	}
	Eye->SetActorLocationAndRotation(Next, PhotoLook);
	if (Hit({ EKeys::LeftMouseButton, EKeys::SpaceBar, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom }))
	{
		// Self-tests keep their pictures to themselves
		PhotoFile = bPlayTest || bTownTest ? FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Shots/nr_photo.png")) : FString(FPlatformProcess::UserDir()) / TEXT("Nine Lives 3 Photos") / FDateTime::Now().ToString(TEXT("%Y-%m-%d %H-%M-%S")) + TEXT(".png");
		FScreenshotRequest::RequestScreenshot(PhotoFile, false, false);
		NLSound::Play(this, "Pick", .7f, 1.5f);
		Shutter = 3;
	}
}

void ANLGame::TickMenu()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	auto Hit = [PC](std::initializer_list<FKey> Keys)
	{
		for (const FKey& K : Keys)
		{
			if (PC->WasInputKeyJustPressed(K))
			{
				return true;
			}
		}
		return false;
	};
	if (Story->bLog)
	{
		const int32 Turn = Hit({ EKeys::MouseScrollUp, EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up }) - Hit({ EKeys::MouseScrollDown, EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down });
		Story->LogUp += Turn * 110;
		if (Hit({ EKeys::L, EKeys::Q, EKeys::Escape, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_Special_Left }))
		{
			Story->bLog = false;
		}
		return;
	}
	if (Story->InScene())
	{
		if (Hit({ EKeys::Escape, EKeys::Gamepad_Special_Right }))
		{
			Story->SkipScene();
		}
		else if (Hit({ KeyFor("Use"), EKeys::SpaceBar, EKeys::Enter, EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Top }))
		{
			Story->Click();
		}
		else if (Hit({ EKeys::Q, EKeys::RightMouseButton, EKeys::Gamepad_FaceButton_Right }))
		{
			Story->BackLine();
		}
		else if (Hit({ EKeys::L, EKeys::Gamepad_Special_Left }))
		{
			Story->bLog = true;
			Story->LogUp = 0;
		}
		return;
	}
	if (Screen == EScreen::Play)
	{
		if (!Cat->IsKnockedOut())
		{
			if (Hit({ EKeys::Escape, EKeys::Gamepad_Special_Right }))
			{
				Open(EScreen::Pause);
			}
			else if (Hit({ KeyFor("Hints"), EKeys::Gamepad_DPad_Down }))
			{
				ToggleHints();
			}
			else if (Hit({ KeyFor("Map"), EKeys::Gamepad_Special_Left }))
			{
				Open(EScreen::Map);
			}
			else if (Hit({ KeyFor("Quests"), EKeys::Gamepad_DPad_Left }))
			{
				Open(EScreen::Quests);
			}
			else if (Hit({ KeyFor("Bag"), EKeys::Gamepad_RightThumbstick }))
			{
				Open(EScreen::Bag);
			}
			else if (Hit({ KeyFor("Photo") }))
			{
				Open(EScreen::Photo);
			}
		}
		return;
	}
	if (Capture >= 0)
	{
		if (Hit({ EKeys::Escape }))
		{
			Capture = -1;
			return;
		}
		TArray<FKey> All;
		EKeys::GetAllKeys(All);
		for (const FKey& K : All)
		{
			if (!K.IsGamepadKey() && !K.IsAxis1D() && !K.IsAxis2D() && !K.IsAxis3D() && !K.IsTouch() && K != EKeys::AnyKey && PC->WasInputKeyJustPressed(K))
			{
				// Swap with whatever used this key before, so nothing ends up without one
				for (FKeyBind& B : KeyBinds())
				{
					if (B.Key == K)
					{
						B.Key = KeyBinds()[Capture].Key;
					}
				}
				KeyBinds()[Capture].Key = K;
				const int32 Was = Capture;
				StorePrefs();
				BuildMenu();
				Pick = Was;
				Capture = -1;
				NLSound::Play(this, "Pick", .6f);
				return;
			}
		}
		return;
	}
	const int32 Old = Pick;
	int32 Step = Hit({ EKeys::Down, EKeys::S, EKeys::MouseScrollDown, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) - Hit({ EKeys::Up, EKeys::W, EKeys::MouseScrollUp, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
	for (int32 i = 0; i < Items.Num() && Step; ++i)
	{
		Pick = (Pick + Step + Items.Num()) % Items.Num();
		if (Items[Pick].bOn)
		{
			break;
		}
	}
	float MX = 0, MY = 0;
	bool bOver = false;
	if (PC->GetMousePosition(MX, MY))
	{
		const FVector2D Now(MX, MY);
		for (int32 i = 0; i < Items.Num(); ++i)
		{
			if (Items[i].Area.bIsValid && Items[i].Area.IsInside(Now) && Items[i].bOn)
			{
				bOver |= i == Pick;
				if (FVector2D::Distance(Now, Mouse) > 2)
				{
					Pick = i;
					bOver = true;
				}
			}
		}
		Mouse = Now;
	}
	if (Pick != Old)
	{
		NLSound::Play(this, "Blip", .5f);
		if (Screen == EScreen::Cats)
		{
			PickedCat = Pick;
		}
	}
	if ((Screen == EScreen::Quests && Hit({ KeyFor("Quests"), EKeys::Gamepad_DPad_Left })) || (Screen == EScreen::Bag && Hit({ KeyFor("Bag"), EKeys::Gamepad_RightThumbstick })))
	{
		Open(EScreen::Play);
		return;
	}
	if (Screen != EScreen::Choice && Hit({ EKeys::Escape, EKeys::Gamepad_FaceButton_Right }))
	{
		StorePrefs();
		switch (Screen)
		{
		case EScreen::Title: break;
		case EScreen::Slots: Open(EScreen::Title); break;
		case EScreen::Keys: Open(EScreen::Settings); break;
		case EScreen::Settings: Open(Before); break;
		case EScreen::Cats:
			Cat->SetCat(Save->CatIndex);
			Open(Before == EScreen::Play ? EScreen::Play : EScreen::Title);
			break;
		default: Open(EScreen::Play); break;
		}
		return;
	}
	if (!Items.IsValidIndex(Pick))
	{
		return;
	}
	const FMenuItem M = Items[Pick];
	if (M.Act2 && (Hit({ EKeys::F, EKeys::Gamepad_FaceButton_Left }) || (M.Area2.bIsValid && M.Area2.IsInside(Mouse) && Hit({ EKeys::LeftMouseButton }))))
	{
		M.Act2();
		return;
	}
	bOver |= M.Area1.bIsValid && M.Area1.IsInside(Mouse);
	const bool bGo = Hit({ EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom }) || (bOver && Hit({ EKeys::LeftMouseButton }));
	const int32 Side = Hit({ EKeys::Right, EKeys::D, EKeys::Gamepad_DPad_Right }) - Hit({ EKeys::Left, EKeys::A, EKeys::Gamepad_DPad_Left });
	if (M.Nudge && (Side || bGo || Hit({ EKeys::RightMouseButton })))
	{
		const int32 P = Pick;
		M.Nudge(Side ? Side : bGo ? 1 : -1);
		BuildMenu();
		Pick = P;
		NLSound::Play(this, "Blip", .6f, 1.2f);
	}
	else if (bGo && M.Act && M.bOn)
	{
		NLSound::Play(this, "Pick", .5f, 1.2f);
		M.Act();
	}
}

void ANLGame::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = FPlatformTime::Seconds();
	const float Dt = FMath::Min(float(Now - Real), .1f);
	Real = Now;
	Fade -= Dt;
	PopTime -= Dt;
	SaveShown -= Dt;
	RemarkAge += Dt;
	if (Listening > 0 && ((Listening -= Dt) <= 0 || Screen != EScreen::Music))
	{
		Listening = 0;
		PlayRecord(FString());
	}
	RecapTime -= Screen == EScreen::Play && !Story->InScene() ? Dt : 0;
	if (RecapTime > .5f && Town && Cat)
	{
		const AFolk* Foe = Town->NearestFoe(Cat->Spot(), 900);
		RecapTime = Foe && Foe->Mind == EMind::Fight ? .5f : RecapTime; // Out of the way of a fight
	}
	const float Rush = FMath::GetMappedRangeValueClamped(FVector2D(500, 2200), FVector2D(.16f, .42f), (Cat->Car ? Cat->Car->GetVelocity() : Cat->GetVelocity()).Size());
	City->SetBlur(Prefs->bBlur && Screen == EScreen::Play && !Story->InScene() ? Rush : 0);
	if (Screen == EScreen::Play)
	{
		Save->Played += Dt;
		if (!Story->InScene()) // Titles and hints wait for a scene to end
		{
			BannerTime -= Dt;
			HelpTime -= Dt;
		}
	}
	MoneyShown = FMath::Abs(Save->Money - MoneyShown) < 1 ? Save->Money : FMath::FInterpTo(MoneyShown, Save->Money, Dt, 6);
	if (bTour)
	{
		StageTime += DeltaSeconds;
		TickTour();
		return;
	}
	TickMusic(Dt);
	if (Screen == EScreen::Photo)
	{
		TickPhoto(Dt);
	}
	else if (Screen == EScreen::Arcade)
	{
		TickArcade(Dt);
	}
	else if (!bScripted)
	{
		TickMenu();
	}
	const bool bPaused = UGameplayStatics::IsGamePaused(this);
	if (OnTitle())
	{
		TickTitle(Dt);
	}
	else if (TitleTime > 0)
	{
		TitleTime = Dip = 0;
		Eye->GetCameraComponent()->SetFieldOfView(62);
	}
	Cat->SetActorHiddenInGame(OnTitle());
	if (!Story->InScene()) // Scenes set their own focus
	{
		// Lists are read in front of a soft, out of focus town
		const bool bSoft = Screen != EScreen::Play && Screen != EScreen::Photo && Screen != EScreen::Cats && Screen != EScreen::Wardrobe && Screen != EScreen::Title && Screen != EScreen::Map && Screen != EScreen::Arcade;
		MenuBlur = FMath::FInterpTo(MenuBlur, bSoft ? 1.6f : 0, Dt, 9);
		City->Focus(MenuBlur > .05f ? 12 : 0, MenuBlur);
	}
	if (Screen == EScreen::Cats)
	{
		if (Cat->CatIndex != PickedCat)
		{
			Cat->SetCat(PickedCat);
		}
		const FPlace Home = City->Place("Home");
		if (Before != EScreen::Play)
		{
			Cat->SetActorLocationAndRotation(Home.Pos + FVector(0, 60, 48), FRotator(0, 70, 0));
			City->SetHour(17.2f);
		}
		const FVector C = Cat->GetActorLocation(), F = Cat->GetActorForwardVector(), R = Cat->GetActorRightVector();
		Eye->SetActorLocationAndRotation(C + F * 300 + R * 40 + FVector(0, 0, 45), (-F * 300 - R * 60 - FVector(0, 0, 55)).Rotation());
	}
	if (Screen == EScreen::Wardrobe)
	{
		// Whatever is picked goes on to try, over what is worn already
		TArray<FString> Try = Save->Worn;
		Try.SetNum(3);
		if (Items.IsValidIndex(Pick) && Items[Pick].Try.Num() == 3)
		{
			Try = Items[Pick].Try;
		}
		if (Try != Cat->Worn)
		{
			Cat->Dress(Try);
		}
		const FPlace Shop = City->Place("DecoPink");
		Cat->SetActorRotation(FRotator(0, Shop.Yaw + 25, 0));
		const FVector C = Cat->GetActorLocation(), F = FRotator(0, Shop.Yaw, 0).Vector(), R = FVector::CrossProduct(FVector::UpVector, F);
		Eye->SetActorLocationAndRotation(C + F * 310 + R * 20 + FVector(0, 0, 44), (-F * 310 - R * 2 - FVector(0, 0, 34)).Rotation());
	}
	if (Screen == EScreen::Play && !bPaused)
	{
		TickRoof();
		TickEvents(DeltaSeconds);
		TickFishing(DeltaSeconds);
		TickPraise(DeltaSeconds);
		TickChatter(DeltaSeconds);
		TickRun(DeltaSeconds);
		TickShops(DeltaSeconds);
		TickSardines(DeltaSeconds);
	}
	StageTime += bPaused ? Dt : DeltaSeconds;
	if (bTest)
	{
		TickTest();
	}
	else if (bStoryTest)
	{
		TickStoryTest();
	}
	else if (bTownTest)
	{
		TickTownTest();
	}
	else if (bQuestTest)
	{
		TickQuestTest();
	}
	else if (bPlayTest)
	{
		TickPlayTest(Dt);
	}
}

/** Passers-by have opinions about hats. */
void ANLGame::TickPraise(float Dt)
{
	if ((PraiseTime -= Dt) > 0 || Story->InScene() || Cat->Car || Town->Paws() > 0)
	{
		return;
	}
	PraiseTime = 3;
	const bool bDressed = Cat->Worn.ContainsByPredicate([](const FString& W) { return !W.IsEmpty(); });
	for (AFolk* F : Town->Folk)
	{
		if (!bDressed || !IsValid(F) || F->IsFoe() || F->IsDown() || F->IsHidden() || FVector::Dist(F->GetActorLocation(), Cat->Spot()) > 420)
		{
			continue;
		}
		TArray<const TCHAR*> Lines = { TEXT("Whoa. Where did you get that?"), TEXT("Who dressed you? Tell them well done."), TEXT("Look at you, all dressed up. Got a date?"), TEXT("I need that. I need it right now.") };
		if (Cat->Worn[0] == "HatFish") { Lines = { TEXT("Is that a fish? On your head?"), TEXT("I can't tell if that's fashion or lunch.") }; }
		else if (Cat->Worn[0] == "HatCrown") { Lines = { TEXT("Your Majesty. Your tail is in my coffee."), TEXT("Do I have to bow? My knees are bad.") }; }
		else if (Cat->Worn[0] == "HatParty") { Lines = { TEXT("Oh, is it your birthday? Happy birthday!"), TEXT("Wait, there's a party? Nobody told me.") }; }
		else if (Cat->Worn[1] == "GlassShade" && City->Night() > .5f) { Lines = { TEXT("Sunglasses at night. Can you see anything?"), TEXT("Are you famous? You look famous.") }; }
		F->Say(Lines[FMath::RandHelper(Lines.Num())]);
		PraiseTime = FMath::FRandRange(22.f, 40.f);
		return;
	}
}

// ------------------------------------------------------------- self-tests

void ANLGame::Check(bool bPass, const FString& What)
{
	Failures += !bPass;
	UE_LOG(LogTemp, Display, TEXT("NL3TEST %s: %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), *What);
}

void ANLGame::Shot(const FString& Name, bool bHud)
{
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Shots") / Name + TEXT(".png"), bHud, false);
}

void ANLGame::StopTest()
{
	if (!bTest)
	{
		Check(ANLHud::WordsDrawn > 500 && ANLHud::WordsLost == 0, FString::Printf(TEXT("text appears on screen, %d drawn and %d lost"), ANLHud::WordsDrawn, ANLHud::WordsLost));
	}
	Check(ANLHud::WordsCut == 0, FString::Printf(TEXT("no text runs off the screen, %d did"), ANLHud::WordsCut));
	UE_LOG(LogTemp, Display, TEXT("NL3TEST fps %.0f"), Frames / FMath::Max(FrameSum, .001));
	UE_LOG(LogTemp, Display, TEXT("NL3TEST DONE failures=%d"), Failures);
	bTest = bStoryTest = bTownTest = bPlayTest = bQuestTest = false;
	FPlatformMisc::RequestExit(false);
}

/** Plays every mission. It jumps between objectives, so it proves the logic and not the difficulty. */
void ANLGame::TickStoryTest()
{
	FrameSum += FApp::GetDeltaTime();
	++Frames;
	Save->bLoud |= FParse::Param(FCommandLine::Get(), TEXT("Loud"));
	Cat->Health = Cat->MaxHealth;
	if (Screen == EScreen::Ending)
	{
		if (!bDid)
		{
			bDid = true;
			bShot = false;
			StageTime = 0;
			const UNLSave* Disk = Peek(-1);
			Check(LinesHidden == 0, FString::Printf(TEXT("whole characters in view in %d scene shots, %d hidden"), LinesSeen, LinesHidden));
			Check(Save->Mission == Tale::Count, TEXT("all nine missions finished"));
			Check(Save->Ending == (Save->bLoud ? 2 : 1), FString::Printf(TEXT("reached ending %d"), Save->Ending));
			Check(Disk && Disk->Mission == Tale::Count && Disk->Money == Save->Money && Disk->bOwnsCar && Disk->Has[0], TEXT("the save on disk matches"));
		}
		else if (StageTime > 1 && !bShot)
		{
			bShot = true;
			Shot(TEXT("s_ending"));
		}
		else if (StageTime > 1.8f)
		{
			const int32 Money = Save->Money;
			LoadGame(-1);
			Check(Save->Money == Money && Screen == EScreen::Play && Cat->bHas[0], TEXT("loads the finished game and carries on"));
			StopTest();
		}
		return;
	}
	if (!Story->InMission())
	{
		if (StageTime > 1.2f)
		{
			FVector P;
			if (Story->NextStart(P))
			{
				Cat->Place(P + FVector(110, 0, 10), 180);
				FString Text;
				Check(Story->Offer(Text) && Text.Contains(TEXT("Talk")), FString::Printf(TEXT("mission %d is offered by %s, saying '%s'"), Save->Mission + 1, *Story->Missions[Save->Mission].Giver, *Text));
				Story->Use();
				StageTime = 0;
				LastStep = -1;
			}
		}
		return;
	}
	if (Story->At != LastStep || Story->Mission != LastMission)
	{
		if (LastMission >= 0 && Story->Mission != LastMission)
		{
			Check(true, FString::Printf(TEXT("finished '%s'"), *Story->Missions[LastMission].Title));
		}
		LastStep = Story->At;
		LastMission = Story->Mission;
		StageTime = 0;
		bShot = false;
		++StepsSeen;
	}
	if (Story->InScene())
	{
		// Look at every line of every scene
		if (Story->LineTime > .5f && !bLineShot)
		{
			bLineShot = true;
			Shot(FString::Printf(TEXT("c%d_%02d_%02d"), Story->Mission + 1, Story->At, Story->Line));
			++LinesSeen;
			LinesHidden += Story->ShotScore >= 100;
			if (Story->ShotScore >= 100) { UE_LOG(LogTemp, Display, TEXT("NL3 hidden shot: mission %d step %d line %d, %.0f"), Story->Mission + 1, Story->At, Story->Line, Story->ShotScore); }
		}
		else if (Story->LineTime > .75f)
		{
			bLineShot = false;
			Story->NextLine();
		}
		StageTime = FMath::Min(StageTime, .5f);
		return;
	}
	bLineShot = false;
	if (!bShot && StageTime > 1.0f)
	{
		bShot = true;
		Shot(FString::Printf(TEXT("s%d_%02d"), Story->Mission + 1, Story->At));
	}
	if (StageTime > 1.4f && Story->Step() && FMath::Fmod(StageTime, .2f) < FApp::GetDeltaTime())
	{
		Story->Step()->Cheat();
	}
	if (StageTime > 14)
	{
		Check(false, FString::Printf(TEXT("stuck in '%s' at step %d: %s"), *Story->Missions[Story->Mission].Title, Story->At, Story->Step() ? *Story->Step()->Goal : TEXT("")));
		StopTest();
	}
}

/** Plays every side quest, looking at every line. Like the story test, it jumps between places. */
void ANLGame::TickQuestTest()
{
	FrameSum += FApp::GetDeltaTime();
	++Frames;
	Cat->Health = Cat->MaxHealth;
	if (Story->InScene())
	{
		if (Story->LineTime > .5f && !bLineShot)
		{
			bLineShot = true;
			const FString Name = FString::Printf(TEXT("q%d_%02d_%02d%s"), Story->Quest + 1, Story->At, Story->Line, Story->Step() && Story->Step()->Got ? *FString::Printf(TEXT("_%d"), Story->Step()->Got()) : TEXT(""));
			Shot(Name);
			++LinesSeen;
			LinesHidden += Story->ShotScore >= 100;
			if (Story->ShotScore >= 100) { UE_LOG(LogTemp, Display, TEXT("NL3 hidden shot: %s, %.0f"), *Name, Story->ShotScore); }
		}
		else if (Story->LineTime > .75f)
		{
			bLineShot = false;
			Story->NextLine();
		}
		StageTime = 0;
		return;
	}
	bLineShot = false;
	if (Screen == EScreen::Quests)
	{
		if (StageTime > .5f && !bShot)
		{
			bShot = true;
			Shot(TEXT("q_list"));
		}
		if (StageTime > 1)
		{
			bShot = false;
			Open(EScreen::Play);
			StageTime = 0;
			bDid = true;
		}
		return;
	}
	const int32 Key = Story->InMission() ? Story->Quest * 100 + Story->At : -1;
	if (Key != LastStep)
	{
		if (Key < 0 && LastMission >= 0)
		{
			Check(Story->QuestDone(LastMission), FString::Printf(TEXT("finished '%s'"), *Story->Quests[LastMission].M.Title));
		}
		LastStep = Key;
		LastMission = Story->Quest;
		StageTime = 0;
		bShot = false;
	}
	if (!Story->InMission())
	{
		int32 Next = -1;
		for (int32 i = Story->Quests.Num() - 1; i >= 0; --i) { Next = Story->QuestOpen(i) ? i : Next; }
		if (Next < 0)
		{
			Check(Save->Quests.Num() == Story->Quests.Num(), FString::Printf(TEXT("%d of %d side quests finished"), Save->Quests.Num(), Story->Quests.Num()));
			Check(LinesHidden == 0, FString::Printf(TEXT("whole characters in view in %d scene shots, %d hidden"), LinesSeen, LinesHidden));
			StopTest();
			return;
		}
		if (Save->Quests.Num() == 2 && !bDid)
		{
			Open(EScreen::Quests);
			StageTime = 0;
			return;
		}
		const FMission& M = Story->Quests[Next].M;
		if (const AFolk* F = Story->Cast(M.Giver); F && StageTime > 1.2f && StageTime < 90)
		{
			Save->Tracked = Story->Quests[Next].Id;
			FVector P;
			Check(Story->Lead(P) && P.Equals(F->GetActorLocation(), 1), TEXT("the marker follows the chosen quest"));
			Cat->Place(F->GetActorLocation() + F->GetActorForwardVector() * 120, 180);
			Story->Pet(); // Only Munji and Leo wait for this
			FString Text;
			Check(Story->Offer(Text) && Text.Contains(TEXT("Talk")), FString::Printf(TEXT("%s offers '%s'"), *M.Giver, *M.Title));
			Story->Use();
			StageTime = 100;
		}
		else if (!F || (StageTime > 104 && Story->Quest < 0))
		{
			Check(false, FString::Printf(TEXT("nobody offers '%s'"), *M.Title));
			StopTest();
		}
		return;
	}
	if (!bShot && StageTime > 1)
	{
		bShot = true;
		Shot(FString::Printf(TEXT("q%d_%02d"), Story->Quest + 1, Story->At));
	}
	if (StageTime > 1.4f && FMath::Fmod(StageTime, .3f) < FApp::GetDeltaTime())
	{
		Story->Step()->Cheat();
	}
	if (StageTime > 14)
	{
		Check(false, FString::Printf(TEXT("stuck in '%s' at step %d"), *Story->Current()->Title, Story->At));
		StopTest();
	}
}

/** Lets the town run by itself, then drives, fights and gets chased. */
void ANLGame::TickTownTest()
{
	FCatInput In;
	auto Next = [this] { ++Stage; StageTime = 0; bShot = bDid = false; Peak = 0; };
	auto Snap = [this](float T, const TCHAR* Name) { if (!bShot && StageTime > T) { Shot(Name); bShot = true; } };
	FrameSum += FApp::GetDeltaTime();
	++Frames;
	const FVector P = Cat->Spot();
	Peak = FMath::Max(Peak, Cat->GetVelocity().Size2D());
	switch (Stage)
	{
	case 0: // Watch the street
		if (StageTime > 8 && !bDid)
		{
			bDid = true;
			for (AFolk* F : Town->Folk) { Marks.Add(F->GetName(), F->GetActorLocation()); }
			for (ACar* C : Town->Cars) { Marks.Add(C->GetName(), C->GetActorLocation()); }
		}
		Snap(12, TEXT("n1_street"));
		if (StageTime > 16)
		{
			int32 Walk = 0, People = 0, Roll = 0, Rides = 0;
			for (AFolk* F : Town->Folk)
			{
				if (IsValid(F) && F->Mind == EMind::Stroll && Marks.Contains(F->GetName()))
				{
					++People;
					Walk += FVector::Dist2D(Marks[F->GetName()], F->GetActorLocation()) > 250;
				}
			}
			for (ACar* C : Town->Cars)
			{
				if (IsValid(C) && C->bTraffic && Marks.Contains(C->GetName()))
				{
					++Rides;
					Roll += FVector::Dist2D(Marks[C->GetName()], C->GetActorLocation()) > 250;
				}
			}
			Check(People > 12 && Walk > People * .6f, FString::Printf(TEXT("%d of %d residents got somewhere in 8 s"), Walk, People));
			Check(Rides > 7 && Roll > Rides * .55f, FString::Printf(TEXT("%d of %d cars got somewhere in 8 s, some wait at lights"), Roll, Rides));
			Next();
		}
		break;
	case 1: // Steal a car and drive it with the keys
		if (!bDid)
		{
			bDid = true;
			ACar* Best = nullptr;
			for (ACar* C : Town->Cars) { if (IsValid(C) && (C->Kind == "SportsCar" || C->Kind == "Muscle") && !C->bTraffic) { Best = C; break; } }
			if (Best)
			{
				Mark = Best->GetActorLocation();
				Cat->Place(Best->DoorSpot(), 0);
				Cat->EnterCar(Best);
			}
			Check(Cat->Car != nullptr, TEXT("gets into a parked car"));
			Town->Heat = 0;
			Cat->CameraYaw = 0;
		}
		In.Gas = bRam || StageTime < 2.6f ? 1 : -1;
		In.Move.X = StageTime < .5f ? -.35f : StageTime < .85f ? .35f : 0;
		Snap(2.2f, TEXT("n2_drive"));
		if (StageTime > 3.6f)
		{
			if (!bRam)
			{
				Check(Peak > 900 && FVector::Dist2D(Mark, P) > 1200, FString::Printf(TEXT("drives %.0f m, top speed %.0f cm/s"), FVector::Dist2D(Mark, P) / 100, Peak));
				bRam = true;
				const FTransform Lamp = ACity::Get(this)->NearestLamp(P);
				const FVector Arm = Lamp.GetRotation().GetAxisX();
				for (ACar* C : Town->Cars) // Parked cars and traffic would take the blow instead
				{
					if (IsValid(C) && C != Cat->Car && FVector::Dist2D(C->GetActorLocation(), Lamp.GetLocation() + Arm * 400) < 1300) { C->Destroy(); }
				}
				Cat->Car->SetActorLocationAndRotation(Lamp.GetLocation() + Arm * 700 + FVector(0, 0, 60), (-Arm).Rotation());
				Cat->Car->Velocity = -Arm * 1100;
				break;
			}
			if (StageTime < 6.2f && ACity::Get(this)->Knocked() == 0)
			{
				break;
			}
			Check(ACity::Get(this)->Knocked() > 0, FString::Printf(TEXT("the car knocks over a lamp post, car health %.0f"), Cat->Car ? Cat->Car->Health : -1));
			Cat->LeaveCar();
			Check(!Cat->Car && Cat->GetMesh()->IsVisible(), TEXT("gets out again"));
			Next();
		}
		break;
	case 2: // A fair fight, using only the buttons
	{
		if (!bDid)
		{
			bDid = true;
			Town->ClearHeat();
			Town->bNoPolice = true;
			Cat->Place(City->Place("Market").Pos + FVector(0, 0, 60), 0);
			Cat->Defeated = 0;
			for (int32 i = 0; i < 2; ++i)
			{
				AFolk* F = Town->AddFolk("Dog", ESide::Gang, Cat->GetActorLocation() + FVector(300, i ? 200 : -200, 0), 180);
				F->bKeep = true;
				F->SetMind(EMind::Fight);
			}
		}
		if (const AFolk* F = Town->NearestFoe(P, 3000))
		{
			const FVector D = (F->GetActorLocation() - P).GetSafeNormal2D();
			Cat->CameraYaw = D.Rotation().Yaw;
			In.Move.Y = FVector::Dist2D(F->GetActorLocation(), P) > 120 ? 1 : 0;
			In.bAttack = FVector::Dist2D(F->GetActorLocation(), P) < 250 && FMath::Fmod(StageTime, .3f) < .04f;
		}
		Snap(1.6f, TEXT("n3_fight"));
		if (Cat->Defeated >= 2 || StageTime > 25)
		{
			Check(Cat->Defeated >= 2, FString::Printf(TEXT("beats two dogs in %.1f s with %.0f health left"), StageTime, Cat->Health));
			Next();
		}
		break;
	}
	case 3: // Trouble with the law
		if (!bDid)
		{
			bDid = true;
			Town->bNoPolice = false;
			Cat->Health = Cat->MaxHealth;
			Cat->Place(FVector(-6000, 0, 62), 0);
			Town->AddHeat(3);
		}
		Cat->Health = FMath::Max(Cat->Health, 60.f);
		if (Mark.X == 0 || StageTime < .1f)
		{
			Mark = FVector(1e9f);
		}
		for (AFolk* F : Town->Folk) { if (IsValid(F) && F->Side == ESide::Police) { Mark.X = FMath::Min(Mark.X, FVector::Dist(F->GetActorLocation(), P)); } }
		Snap(15, TEXT("n4_police"));
		if (StageTime > 22)
		{
			int32 Dogs = 0, Rides = 0;
			const float Near = Mark.X;
			for (AFolk* F : Town->Folk) { if (IsValid(F) && F->Side == ESide::Police) { ++Dogs; } }
			for (ACar* C : Town->Cars) { if (IsValid(C) && C->bCop) { ++Rides; } }
			Check(Dogs >= 2 && Rides >= 1, FString::Printf(TEXT("%d officers and %d cars turn up"), Dogs, Rides));
			Check(Near < 900, FString::Printf(TEXT("an officer gets within %.0f m on foot"), Near / 100));
			Next();
		}
		break;
	case 4: // Hide on a roof with the ability on
		if (!bDid)
		{
			bDid = true;
			Cat->Place(Story->RoofOf("Bank", 1640, 160), 0);
		}
		Cat->VanishTime = 1;
		Snap(1, TEXT("n5_hide"));
		if (Town->Paws() == 0 || StageTime > 28)
		{
			Check(Town->Paws() == 0, FString::Printf(TEXT("the police give up after %.0f s out of sight"), StageTime));
			Cat->VanishTime = .01f;
			Next();
		}
		break;
	case 5: // Each cat's ability, then the menus
	{
		const int32 N = FMath::FloorToInt(StageTime / .8f);
		if (N < 6)
		{
			if (Cat->CatIndex != N || !bDid)
			{
				bDid = true;
				Cat->SetCat(N);
				Cat->AbilityWait = 0;
				In.bAbility = true;
			}
			break;
		}
		Check(Cat->AbilityWait > 0, TEXT("all six abilities ran"));
		Cat->SetCat(0);
		Next();
		break;
	}
	case 6:
	case 7:
	case 8:
	case 9:
	case 10:
	case 11:
	case 12:
	case 13:
	case 14:
	{
		const EScreen S[] = { EScreen::Title, EScreen::Cats, EScreen::Pause, EScreen::Map, EScreen::Settings, EScreen::Quests, EScreen::Cafe, EScreen::Garage, EScreen::Photo };
		const TCHAR* Names[] = { TEXT("n6_title"), TEXT("n7_cats"), TEXT("n8_pause"), TEXT("n9_map"), TEXT("na_settings"), TEXT("nb_quests"), TEXT("nc_cafe"), TEXT("nd_garage"), TEXT("ne_photo") };
		if (!bDid)
		{
			bDid = true;
			Before = Stage == 7 ? EScreen::Slots : EScreen::Play;
			Screen = Stage == 7 ? EScreen::Slots : EScreen::Play;
			Open(S[Stage - 6]);
			PickedCat = Pick = Stage == 7 ? 2 : 0;
		}
		Snap(1.6f, Names[Stage - 6]);
		if (StageTime > 2)
		{
			Next();
		}
		break;
	}
	case 15:
	case 16:
	case 17:
	case 18:
	case 19:
	case 20:
	case 21:
	{
		// Every cat dressed up, to see that nothing floats or sinks in
		const TCHAR* Looks[][3] = { { TEXT("HatStraw"), TEXT("GlassRound"), TEXT("NeckScarf") }, { TEXT("HatBeret"), TEXT("GlassShade"), TEXT("NeckBow") },
			{ TEXT("HatFlowers"), TEXT("GlassRound"), TEXT("NeckBell") }, { TEXT("HatTop"), TEXT("GlassShade"), TEXT("NeckScarf") },
			{ TEXT("HatCrown"), TEXT("GlassRound"), TEXT("NeckBow") }, { TEXT("HatParty"), TEXT("GlassShade"), TEXT("NeckBell") }, { TEXT("HatFish"), TEXT(""), TEXT("NeckScarf") } };
		const int32 Look = Stage - 15;
		if (!bDid)
		{
			bDid = true;
			Cat->SetCat(Look % 6);
			Save->Worn = { Looks[Look][0], Looks[Look][1], Looks[Look][2] };
			Open(EScreen::Wardrobe);
			Pick = Wears.Num();
		}
		Snap(1.6f, *FString::Printf(TEXT("nf_clothes%d"), Look));
		if (StageTime > 2)
		{
			Save->Worn.Reset();
			Open(EScreen::Play);
			Next();
		}
		break;
	}
	default:
		Open(EScreen::Play);
		StopTest();
	}
	Cat->Input = In;
}

/** Photographs the district from set places at different times and in different weather. */
void ANLGame::TickTour()
{
	struct FView { FString Name; FVector From; FVector At; float Hour; float Rain; };
	const FVector Home = City->Place("Home").Pos, Bank = City->Place("Bank").Pos, Pier = City->Place("Pier").Pos, Milk = City->Place("MilkBar").Pos;
	const FVector Park = City->Place("Park").Pos, Market = City->Place("Market").Pos, Lobby = City->Place("BankLobby").Pos, Vault = City->Place("Vault").Pos;
	const FVector In = FVector(0, -500, 150);
	TArray<FView> Views = {
		{ TEXT("t01_aerial"), FVector(-17500, 15500, 7200), FVector(1000, 1500, 0), 16.5f, 0 },
		{ TEXT("t02_home"), Home + FVector(900, 900, 170), Home + FVector(-300, -300, 320), 10, 0 },
		{ TEXT("t03_street"), FVector(-9000, 300, 190), FVector(9000, 0, 500), 18.6f, 0 },
		{ TEXT("t04_bank"), Bank + FVector(-700, 1500, 170), Bank + FVector(300, -900, 1300), 9.5f, 0 },
		{ TEXT("t05_market"), Market + FVector(-1900, -650, 230), Market + FVector(900, 300, 60), 11, 0 },
		{ TEXT("t06_park"), Park + FVector(-1500, 900, 260), Park + FVector(-600, 0, 200), 15, 0 },
		{ TEXT("t07_strip_dusk"), FVector(-7800, 11800, 230), FVector(3000, 10900, 700), 19.6f, 0 },
		{ TEXT("t08_strip_night"), FVector(-7800, 11800, 230), FVector(3000, 10900, 700), 21, 1 },
		{ TEXT("t09_pier"), Pier + FVector(-1700, -3300, 380), Pier + FVector(300, -2000, 100), 19.1f, 0 },
		{ TEXT("t10_roofs"), FVector(-11000, -2600, 1700), FVector(3000, 1200, 900), 18.9f, 0 },
		{ TEXT("t11_night"), FVector(-9000, 300, 190), FVector(9000, 0, 500), 22, 0 },
		{ TEXT("t12_home_in"), Home + FVector(260, -420, 190), Home + FVector(-120, -1000, 90), 14, 0 },
		{ TEXT("t13_milk_in"), Milk + FVector(300, 420, 210), Milk + FVector(-100, 1200, 130), 20, 0 },
		{ TEXT("t14_lobby"), Lobby + FVector(420, 420, 260), Lobby + FVector(-250, -1000, 150), 12, 0 },
		{ TEXT("t15_vault"), Vault + FVector(300, 200, 200), Vault + FVector(-300, -200, 60), 12, 0 },
		{ TEXT("t16_cast"), Home + FVector(-20, 610, 95), Home + FVector(0, 200, 62), 10, 0 },
		{ TEXT("t17_cast_night"), Home + FVector(-20, 610, 95), Home + FVector(0, 200, 62), 21.5f, 0 },
		{ TEXT("t18_face"), Home + FVector(-40, 420, 100), Home + FVector(-110, 230, 78), 10, 0 } };
	// -Look=file.txt photographs other places. Lines: name x y z  atx aty atz  hour rain, or: cast Biscuit x y z yaw, or: car Taxi x y z yaw
	FString LookFile, LookText;
	TArray<FString> LookLines;
	const bool bLook = FParse::Value(FCommandLine::Get(), TEXT("Look="), LookFile) && FFileHelper::LoadFileToString(LookText, *LookFile);
	if (bLook)
	{
		Views.Reset();
		LookText.ParseIntoArrayLines(LookLines);
		for (const FString& Line : LookLines)
		{
			TArray<FString> W;
			Line.ParseIntoArrayWS(W);
			if (W.Num() >= 8 && W[0] != TEXT("cast") && W[0] != TEXT("car"))
			{
				auto N = [&W](int32 i) { return W.IsValidIndex(i) ? FCString::Atod(*W[i]) : 0.; };
				Views.Add({ W[0], FVector(N(1), N(2), N(3)), FVector(N(4), N(5), N(6)), float(N(7)), float(N(8)) });
			}
		}
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC->GetViewTarget() != Eye)
	{
		Eye->GetCameraComponent()->SetFieldOfView(74);
		for (const FString& Line : LookLines)
		{
			TArray<FString> W;
			Line.ParseIntoArrayWS(W);
			if (W.Num() >= 6 && W[0] == TEXT("car"))
			{
				Town->AddCar(W[1], FVector(FCString::Atod(*W[2]), FCString::Atod(*W[3]), FCString::Atod(*W[4])), FCString::Atof(*W[5]), FLinearColor::White);
			}
			if (W.Num() >= 6 && W[0] == TEXT("cast"))
			{
				if (AFolk* F = Town->AddFolk(*W[1], ESide::Friend, FVector(FCString::Atod(*W[2]), FCString::Atod(*W[3]), FCString::Atod(*W[4])), FCString::Atof(*W[5])))
				{
					F->bKeep = true;
				}
			}
		}
		const_cast<APlayerController*>(PC)->SetViewTarget(Eye);
		City->MinutesPerDay = 1e6;
		// A line-up outside Olive's, to judge the animals by. They look at the player, who stands behind the camera
		Cat->SetActorLocation(Home + FVector(-20, 720, 60));
		const TCHAR* Cast[] = { TEXT("Biscuit"), TEXT("Dog"), TEXT("Bulldog") };
		for (int32 i = 0; i < 3; ++i)
		{
			if (AFolk* F = Town->AddFolk(Cast[i], ESide::Friend, Home + FVector(-110 + i * 115, 230, 60), 62 + i * 22))
			{
				F->bKeep = true;
			}
		}
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("Kit")))
	{
		static const int32 Rows = City->ShowKit();
		City->SetHour(10);
		const float Wide = 1500;
		Eye->SetActorLocationAndRotation(FVector(-Wide - (Stage % 2) * 2 * Wide, Stage / 2 * 6000 + 2100, 9330), FRotator(-3, -90, 0));
		if (StageTime > 3.2f && !bShot)
		{
			bShot = true;
			Shot(FString::Printf(TEXT("kit_%02d"), Stage), false);
		}
		if (StageTime > 3.6f)
		{
			bShot = false;
			StageTime = 0;
			if (++Stage >= Rows * 2)
			{
				StopTest();
			}
		}
		return;
	}
	FString Wanted;
	if (FParse::Value(FCommandLine::Get(), TEXT("Only="), Wanted, false))
	{
		TArray<FString> Names;
		Wanted.ParseIntoArray(Names, TEXT(","));
		while (Stage < Views.Num() && !Names.ContainsByPredicate([&](const FString& N) { return Views[Stage].Name.Contains(N); }))
		{
			++Stage;
		}
	}
	if (Stage >= Views.Num())
	{
		if (StageTime > 1)
		{
			UE_LOG(LogTemp, Display, TEXT("NL3TEST tour done"));
			bTour = false;
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	const FView& V = Views[Stage];
	Eye->SetActorLocationAndRotation(V.From, (V.At - V.From).Rotation());
	if (FParse::Param(FCommandLine::Get(), TEXT("Near"))) // Birds, smoke and sleepers only show around the player. Views called flush scare the birds, nap and bag find somebody
	{
		if (StageTime < .1f || V.Name.Contains(TEXT("flush"))) { Cat->SetActorLocation(V.Name.Contains(TEXT("flush")) ? V.At : V.From - (V.At - V.From).GetSafeNormal2D() * 300); }
		const bool bNap = V.Name.Contains(TEXT("nap"));
		TArray<AFolk*> Seen;
		for (AFolk* F : Town->Folk) { if (IsValid(F) && (bNap ? F->bLounge : V.Name.Contains(TEXT("bag")) && F->bShopping)) { Seen.Add(F); } }
		if (Seen.Num())
		{
			const AFolk* F = Seen[FMath::Min(int32(V.At.Z), Seen.Num() - 1)];
			const FVector At = F->GetActorLocation(), From = At + FRotator(0, F->GetActorRotation().Yaw + (bNap ? 60 : 35), 0).Vector() * 260 + FVector(0, 0, 110);
			Eye->SetActorLocationAndRotation(From, (At - From).Rotation());
		}
	}
	City->Hour = V.Hour;
	City->SetRain(V.Rain, true);
	const float Settle = !bTourWarm ? 14 : 3.2f;
	if (StageTime > Settle - 1)
	{
		FrameSum += GetWorld()->GetDeltaSeconds();
		++Frames;
	}
	if (StageTime > Settle && !bShot)
	{
		UE_LOG(LogTemp, Display, TEXT("NL3TEST view %s fps %.0f"), *V.Name, Frames / FMath::Max(FrameSum, .001));
		Shot(V.Name);
		bShot = true;
	}
	if (StageTime > Settle + .4f)
	{
		bTourWarm = true;
		++Stage;
		StageTime = FrameSum = 0;
		Frames = 0;
		bShot = false;
	}
}

/** Plays the district with held inputs only. The cat is placed once, at the front door. */
void ANLGame::TickTest()
{
	FCatInput In;
	const FVector P = Cat->GetActorLocation();
	const FPlace Home = City->Place("Home");
	const float Speed = Cat->GetVelocity().Size2D();
	auto Next = [this] { ++Stage; StageTime = 0; Peak = 0; bShot = false; bSawClimb = false; };
	auto Snap = [this](float At, const TCHAR* Name) { if (!bShot && StageTime > At) { Shot(Name); bShot = true; } };
	Peak = FMath::Max(Peak, Speed);
	bSawClimb |= Cat->IsClimbing();
	switch (Stage)
	{
	case 0:
		Cat->CameraYaw = Home.Yaw + 180;
		Snap(11, TEXT("p1_start"));
		if (StageTime > 12)
		{
			Check(FMath::Abs(P.Z - 63) < 12, FString::Printf(TEXT("stands on the pavement, height %.0f"), P.Z));
			Next();
		}
		break;
	case 1: // Through the front door
		In.Move.Y = 1;
		Snap(1.4f, TEXT("p2_inside"));
		if (StageTime > 1.6f)
		{
			Check(FMath::Abs(P.Y - Home.Pos.Y) > 400, FString::Printf(TEXT("walks into the safehouse, %.0f cm from the kerb"), FMath::Abs(P.Y - Home.Pos.Y)));
			Next();
		}
		break;
	case 2: // Back out into the road
		In.Move.Y = -1;
		if (StageTime > 3.4f)
		{
			Check(FMath::Abs(P.Y - Home.Pos.Y) > 250 && P.Z < 80, TEXT("walks back out to the street"));
			Next();
		}
		break;
	case 3: // Face the wall beside the door, clear of the awning, and climb to the roof
		In.Move.X = P.X < Home.Pos.X + 470 ? 1 : 0;
		In.Move.Y = P.X >= Home.Pos.X + 470 ? 1 : 0;
		In.bJump = !Cat->IsClimbing() && !Cat->IsVaulting() && !Cat->GetCharacterMovement()->IsFalling() && Speed < 60 && In.Move.Y > 0 && FMath::Fmod(StageTime, .5f) < .05f;
		In.bJumpHeld = !Cat->IsClimbing();
		if (P.Z > 500) { Snap(0, TEXT("p3_climb")); }
		if (P.Z > 1040 && !Cat->IsClimbing() && !Cat->IsVaulting())
		{
			Check(true, FString::Printf(TEXT("climbs Olive's building in %.1f s with %.0f stamina left"), StageTime, Cat->Stamina));
			Next();
		}
		else if (StageTime > 16)
		{
			Check(false, FString::Printf(TEXT("reaches Olive's roof, stuck at %s climbing=%d stamina %.0f"), *P.ToCompactString(), Cat->IsClimbing(), Cat->Stamina));
			Next();
		}
		break;
	case 4:
		In.Move.Y = StageTime < .5f;
		Snap(1.2f, TEXT("p4_roof"));
		if (StageTime > 1.6f)
		{
			Next();
		}
		break;
	case 5: // Sprint along the terrace, over the gaps between roofs
		In.Move.X = 1;
		In.bSprint = true;
		In.bJump = FMath::Fmod(StageTime, .9f) < .03f;
		In.bJumpHeld = true;
		Snap(1.0f, TEXT("p5_leap"));
		if (StageTime > 4)
		{
			Check(Peak > 700, FString::Printf(TEXT("runs the rooftops at %.0f cm/s, now at height %.0f"), Peak, P.Z));
			Next();
		}
		break;
	default:
		if (StageTime > 1)
		{
			StopTest();
		}
	}
	if (Stage > 0)
	{
		FrameSum += GetWorld()->GetDeltaSeconds();
		++Frames;
	}
	Cat->Input = In;
}
