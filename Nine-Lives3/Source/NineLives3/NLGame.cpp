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
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformMisc.h"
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
		static const bool bPlayTest = FParse::Param(FCommandLine::Get(), TEXT("NLPlay"));
		return Slot < 0 ? FString(TEXT("SelfTest")) : FString::Printf(TEXT("%s%d"), bPlayTest ? TEXT("SelfTestSlot") : TEXT("Slot"), Slot + 1);
	}
	const TCHAR* PrefsName = TEXT("Settings");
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
	bPlayTest = FParse::Param(Line, TEXT("NLPlay")); // Uses real keys, so it is not scripted
	bScripted = bTest || bTour || bStoryTest || bTownTest;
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
	if (bStoryTest || bTownTest)
	{
		NewGame(-1, 0);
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
		WritePlayTest();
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
	}
}

void ANLGame::Begin()
{
	const FPlace Home = City->Place("Home");
	Town->ClearHeat();
	Story->Reset();
	Cat->Revive();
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
	}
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
	NLSound::Effects = Prefs->Effects;
	NLSound::Music = Prefs->Music;
	for (FKeyBind& B : KeyBinds())
	{
		const FName* K = Prefs->Keys.Find(B.Action);
		B.Key = K && FKey(*K).IsValid() ? FKey(*K) : B.Default;
	}
	if (bVideo && GEngine && !GIsEditor)
	{
		UGameUserSettings* U = GEngine->GetGameUserSettings();
		U->SetOverallScalabilityLevel(Prefs->Quality);
		if (!FParse::Param(FCommandLine::Get(), TEXT("windowed")))
		{
			U->SetFullscreenMode(Prefs->bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
			U->SetScreenResolution(Prefs->bFullscreen ? U->GetDesktopResolution() : FIntPoint(1600, 900));
		}
		U->ApplySettings(false);
	}
}

// ------------------------------------------------------------- play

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
	Spots.Add({ Story->Inside("MilkBar", 560, -330), 210, TEXT("Mabel's shop"), TEXT("M"), Gold, [this] { Open(EScreen::Shop); }, [this] { return !InRun() && Save->Mission > 1; } });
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
	}, [this, Free] { return Free() && Save->Mission > 1; } });
	Spots.Add({ Garage + FVector(520, 60, 60), 260, TEXT("Street race"), TEXT("R"), FLinearColor(1, .25f, .18f), [this]
	{
		ACar* Mine = nullptr;
		auto Find = [&] { Mine = nullptr; for (ACar* C : Town->Cars) { if (IsValid(C) && C->bOwned && !C->IsWreck()) { Mine = C; } } };
		Find();
		if (!Mine)
		{
			Story->ParkOwnCar(FVector(600, -190, 80), 0); // Wrench has a spare
			Find();
		}
		if (Mine)
		{
			Mine->Health = FMath::Max(Mine->Health, 130.f);
		}
		if (Mine && !Cat->Car && !Mine->IsWreck())
		{
			Story->ClearStreet(FVector(600, -190, 80), 900);
			Mine->Velocity = FVector::ZeroVector;
			Mine->SetActorLocationAndRotation(FVector(600, -190, 80), FRotator(0, 0, 0));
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
}

bool ANLGame::OfferUse(FString& Prompt)
{
	if (Screen != EScreen::Play)
	{
		return false;
	}
	if (Story->Offer(Prompt))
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
	return false;
}

void ANLGame::Use()
{
	FString Unused;
	if (Story->Offer(Unused))
	{
		Story->Use();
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
}

void ANLGame::StartRun(const FString& Name, const TArray<FVector>& Gates, float Seconds, bool bCar, float Reach, TFunction<void(bool, float)> Then)
{
	RunName = Name;
	RunGates = Gates;
	RunAt = 0;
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
		return;
	}
	RunLeft -= DeltaSeconds;
	const FVector G = RunGates[RunAt];
	GateMark->SetActorLocation(G - FVector(0, 0, 50));
	GateMark->SetActorScale3D(FVector(RunReach / 110, RunReach / 110, bRunCar ? 5 : 8));
	if (FVector::Dist2D(G, Cat->Spot()) < RunReach && FMath::Abs(G.Z - Cat->Spot().Z) < 320)
	{
		NLSound::Play(this, "Coin", .6f, 1 + RunAt * .05f);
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
	Pick = 0;
	Capture = -1;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bPlay = S == EScreen::Play;
	const bool bFromTitle = Before == EScreen::Title || Before == EScreen::Slots;
	const bool bLive = bPlay || S == EScreen::Title || ((S == EScreen::Slots || S == EScreen::Cats || S == EScreen::Settings || S == EScreen::Keys) && bFromTitle);
	UGameplayStatics::SetGamePaused(this, !bLive && S != EScreen::Cats);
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
		City->SetHour(18.9f);
	}
	if (S == EScreen::Cats)
	{
		PickedCat = Pick = Cat->CatIndex;
		PC->SetViewTarget(Eye);
	}
	BuildMenu();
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
				Add(FString::Printf(TEXT("%d.  %s.  %s"), i + 1, CatKinds[FMath::Clamp(S->CatIndex, 0, 5)].Name, S->Mission >= 6 ? TEXT("Story finished") : *FString::Printf(TEXT("Mission %d of 6"), S->Mission + 1)),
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
						Before = EScreen::Slots;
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
	case EScreen::Pause:
		Add(TEXT("Keep playing"), [this] { Open(EScreen::Play); });
		Add(TEXT("Map"), [this] { Open(EScreen::Map); });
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
		static const TCHAR* Levels[] = { TEXT("Low"), TEXT("Medium"), TEXT("High"), TEXT("Epic") };
		Add(TEXT("Language"), nullptr, true, Prefs->Tongue == int32(ETongue::Korean) ? TEXT("한국어") : TEXT("English"), [this](int32 D)
		{
			Prefs->Tongue = (Prefs->Tongue + D + int32(ETongue::Count)) % int32(ETongue::Count);
			ApplyPrefs(false);
		});
		Add(TEXT("Look speed"), nullptr, true, Percent(Prefs->Look), Slide(Prefs->Look, .1f, .2f, 3));
		Add(TEXT("Sound effects"), nullptr, true, Percent(Prefs->Effects), Slide(Prefs->Effects, .1f, 0, 1));
		Add(TEXT("Music"), nullptr, true, Percent(Prefs->Music), Slide(Prefs->Music, .1f, 0, 1));
		Add(TEXT("Graphics"), nullptr, true, Levels[FMath::Clamp(Prefs->Quality, 0, 3)], [this](int32 D) { Prefs->Quality = FMath::Clamp(Prefs->Quality + D, 0, 3); ApplyPrefs(true); });
		Add(TEXT("Full screen"), nullptr, true, Prefs->bFullscreen ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bFullscreen = !Prefs->bFullscreen; ApplyPrefs(true); });
		Add(TEXT("Flip vertical look"), nullptr, true, Prefs->bInvertY ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bInvertY = !Prefs->bInvertY; ApplyPrefs(false); });
		Add(TEXT("Camera shake"), nullptr, true, Prefs->bShake ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bShake = !Prefs->bShake; ApplyPrefs(false); });
		Add(TEXT("Show controls"), nullptr, true, Prefs->bHints ? TEXT("On") : TEXT("Off"), [this](int32) { Prefs->bHints = !Prefs->bHints; HelpTime = 0; ApplyPrefs(false); });
		Add(TEXT("Controls"), [this] { Open(EScreen::Keys); });
		Add(TEXT("Back"), [this] { StorePrefs(); Open(Before); });
		break;
	}
	case EScreen::Keys:
		for (int32 i = 0; i < KeyBinds().Num(); ++i)
		{
			Add(KeyBinds()[i].Label, [this, i] { Capture = i; }, true, KeyName(KeyBinds()[i].Action));
		}
		Add(TEXT("Restore defaults"), [this] { for (FKeyBind& B : KeyBinds()) { B.Key = B.Default; } StorePrefs(); BuildMenu(); });
		Add(TEXT("Back"), [this] { StorePrefs(); Open(EScreen::Settings); });
		break;
	case EScreen::Map:
		Add(TEXT("Back"), [this] { Open(EScreen::Play); });
		break;
	case EScreen::Shop:
	{
		auto Sell = [this, Add](const FString& Label, int32 Cost, bool bOn, TFunction<void()> Give)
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
		for (int32 i = 0; i < 4; ++i)
		{
			const int32 Prices[] = { 25, 60, 120, 0 }, New[] = { 0, 220, 380, 300 };
			if (Cat->bHas[i])
			{
				if (GadgetKinds[i].Pack)
				{
					Sell(FString::Printf(TEXT("%s refill, %d more"), GadgetKinds[i].Name, GadgetKinds[i].Pack), Prices[i], true, [this, i] { Cat->Ammo[i] += GadgetKinds[i].Pack; });
				}
			}
			else
			{
				Sell(GadgetKinds[i].Name, New[i], true, [this, i] { Cat->bHas[i] = true; Cat->Gadget = i; Cat->Ammo[i] += GadgetKinds[i].Pack; });
			}
		}
		Sell(TEXT("A pint of the good stuff. Full health"), 15, Cat->Health < Cat->MaxHealth, [this] { Cat->Health = Cat->MaxHealth; });
		Sell(TEXT("One spare life"), 200, Save->Lives < 9, [this] { ++Save->Lives; });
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
	if (Story->InScene())
	{
		if (Hit({ EKeys::Escape, EKeys::Gamepad_Special_Right }))
		{
			Story->SkipScene();
		}
		else if (Hit({ KeyFor("Use"), EKeys::SpaceBar, EKeys::Enter, EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Top }))
		{
			Story->NextLine();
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
	int32 Step = Hit({ EKeys::Down, EKeys::S, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down }) - Hit({ EKeys::Up, EKeys::W, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up });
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

/** One track at a time, cross-faded, with the weather and the sea on top. */
void ANLGame::TickMusic(float DeltaSeconds)
{
	FString Want = TEXT("MusicRoam");
	if (Screen == EScreen::Title || Screen == EScreen::Slots || Screen == EScreen::Ending || (Screen == EScreen::Cats && Before != EScreen::Play))
	{
		Want = TEXT("MusicMenu");
	}
	else
	{
		bool bFight = Town->Paws() > 0 || (InRun() && bRunCar), bSneak = false;
		for (const AFolk* F : Town->Folk)
		{
			if (IsValid(F) && !F->IsDown() && F->IsFoe())
			{
				bFight |= F->Mind == EMind::Fight;
				bSneak |= F->Side == ESide::Guard && FVector::Dist(F->GetActorLocation(), Cat->Spot()) < 4000;
			}
		}
		Want = bFight ? TEXT("MusicChase") : bSneak ? (Story->Mission == 5 ? TEXT("MusicHeist") : TEXT("MusicSneak")) : TEXT("MusicRoam");
	}
	auto Blend = [&](const FString& Name, float Volume, float Speed)
	{
		TObjectPtr<UAudioComponent>& A = Tracks.FindOrAdd(Name);
		if (!A)
		{
			if (Volume <= 0)
			{
				return;
			}
			A = NLSound::Loop(this, Name, nullptr);
			A->ComponentTags.Add("0");
		}
		float V = FCString::Atof(*A->ComponentTags[0].ToString());
		V = FMath::FInterpConstantTo(V, Volume, DeltaSeconds, Speed);
		A->ComponentTags[0] = FName(*FString::Printf(TEXT("%.4f"), V));
		A->SetVolumeMultiplier(FMath::Max(V, .0011f));
	};
	const float Duck = Story->InScene() ? .35f : Screen == EScreen::Pause || Screen == EScreen::Settings ? .5f : 1;
	for (const TCHAR* N : { TEXT("MusicMenu"), TEXT("MusicRoam"), TEXT("MusicSneak"), TEXT("MusicChase"), TEXT("MusicHeist") })
	{
		Blend(N, Want == N ? NLSound::Music * Duck * (Want == "MusicRoam" ? .55f : .75f) : 0, .7f);
	}
	const float Night = City->Night(), E = NLSound::Effects;
	Blend(TEXT("Day"), E * .30f * (1 - Night), .3f);
	Blend(TEXT("Night"), E * .26f * Night, .3f);
	Blend(TEXT("Rain"), E * .34f * City->Raining(), .3f);
	Blend(TEXT("Sea"), E * .5f * FMath::GetMappedRangeValueClamped(FVector2D(8500, 12500), FVector2D(0, 1), Cat->Spot().Y), .5f);
}

void ANLGame::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = FPlatformTime::Seconds();
	const float Dt = FMath::Min(float(Now - Real), .1f);
	Real = Now;
	Fade -= Dt;
	PopTime -= Dt;
	City->SetBlur(Screen == EScreen::Play && !Story->InScene());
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
	if (!bScripted)
	{
		TickMenu();
	}
	const bool bPaused = UGameplayStatics::IsGamePaused(this);
	if (Screen == EScreen::Title || (Screen != EScreen::Play && Screen != EScreen::Cats && Before == EScreen::Title))
	{
		// Drift along the seafront behind the title
		const float T = GetWorld()->GetRealTimeSeconds() * .035f;
		const FVector P(-9000 + FMath::Sin(T) * 6500, 13900 + FMath::Cos(T * .8f) * 700, 900 + 260 * FMath::Sin(T * 1.3f));
		Eye->SetActorLocationAndRotation(P, (FVector(P.X * .35f + 2500, 4500, 1050) - P).Rotation());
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
		Eye->SetActorLocationAndRotation(C + F * 250 + R * 40 + FVector(0, 0, 45), (-F * 250 - R * 90 - FVector(0, 0, 62)).Rotation());
	}
	if (Screen == EScreen::Play && !bPaused)
	{
		TickRun(DeltaSeconds);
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
	else if (bPlayTest)
	{
		TickPlayTest(Dt);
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
	UE_LOG(LogTemp, Display, TEXT("NL3TEST fps %.0f"), Frames / FMath::Max(FrameSum, .001));
	UE_LOG(LogTemp, Display, TEXT("NL3TEST DONE failures=%d"), Failures);
	bTest = bStoryTest = bTownTest = bPlayTest = false;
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
			Check(Save->Mission == 6, TEXT("all six missions finished"));
			Check(Save->Ending == (Save->bLoud ? 2 : 1), FString::Printf(TEXT("reached ending %d"), Save->Ending));
			Check(Disk && Disk->Mission == 6 && Disk->Money == Save->Money && Disk->bOwnsCar && Disk->Has[0], TEXT("the save on disk matches"));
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
				Check(Story->Offer(Text) && Text.Contains(TEXT("Talk")), FString::Printf(TEXT("mission %d is offered by %s"), Save->Mission + 1, *Story->Missions[Save->Mission].Giver));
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
			Check(People > 12 && Walk > People * .8f, FString::Printf(TEXT("%d of %d residents got somewhere in 8 s"), Walk, People));
			Check(Rides > 7 && Roll > Rides * .55f, FString::Printf(TEXT("%d of %d cars got somewhere in 8 s, some wait at lights"), Roll, Rides));
			Next();
		}
		break;
	case 1: // Steal a car and drive it with the keys
		if (!bDid)
		{
			bDid = true;
			ACar* Best = nullptr;
			for (ACar* C : Town->Cars) { if (IsValid(C) && C->Kind == "Muscle" && !C->bTraffic) { Best = C; break; } }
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
		In.Gas = StageTime < 2.6f ? 1 : -1;
		In.Move.X = StageTime < .5f ? -.35f : StageTime < .85f ? .35f : 0;
		Snap(2.2f, TEXT("n2_drive"));
		if (StageTime > 3.6f)
		{
			Check(Peak > 900 && FVector::Dist2D(Mark, P) > 1200, FString::Printf(TEXT("drives %.0f m, top speed %.0f cm/s"), FVector::Dist2D(Mark, P) / 100, Peak));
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
	{
		const EScreen S[] = { EScreen::Title, EScreen::Cats, EScreen::Pause, EScreen::Map, EScreen::Settings };
		const TCHAR* Names[] = { TEXT("n6_title"), TEXT("n7_cats"), TEXT("n8_pause"), TEXT("n9_map"), TEXT("na_settings") };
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
	default:
		Open(EScreen::Play);
		StopTest();
	}
	Cat->Input = In;
}

/** Photographs the district from set places at different times and in different weather. */
void ANLGame::TickTour()
{
	struct FView { const TCHAR* Name; FVector From; FVector At; float Hour; float Rain; };
	const FVector Home = City->Place("Home").Pos, Bank = City->Place("Bank").Pos, Pier = City->Place("Pier").Pos, Milk = City->Place("MilkBar").Pos;
	const FVector Park = City->Place("Park").Pos, Market = City->Place("Market").Pos, Lobby = City->Place("BankLobby").Pos, Vault = City->Place("Vault").Pos;
	const FVector In = FVector(0, -500, 150);
	const FView Views[] = {
		{ TEXT("t01_aerial"), FVector(-17500, 15500, 7200), FVector(1000, 1500, 0), 16.5f, 0 },
		{ TEXT("t02_home"), Home + FVector(900, 900, 170), Home + FVector(-300, -300, 320), 10, 0 },
		{ TEXT("t03_street"), FVector(-9000, 300, 190), FVector(9000, 0, 500), 18.6f, 0 },
		{ TEXT("t04_bank"), Bank + FVector(-700, 1500, 170), Bank + FVector(300, -900, 1300), 9.5f, 0 },
		{ TEXT("t05_market"), Market + FVector(-1900, -650, 230), Market + FVector(900, 300, 60), 11, 0 },
		{ TEXT("t06_park"), Park + FVector(-1500, 900, 260), Park + FVector(-600, 0, 200), 15, 0 },
		{ TEXT("t07_strip_dusk"), FVector(-7800, 10900, 230), FVector(3000, 10100, 700), 19.6f, 0 },
		{ TEXT("t08_strip_night"), FVector(-7800, 10900, 230), FVector(3000, 10100, 700), 21, 1 },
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
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC->GetViewTarget() != Eye)
	{
		Eye->GetCameraComponent()->SetFieldOfView(74);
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
	FString Wanted;
	if (FParse::Value(FCommandLine::Get(), TEXT("Only="), Wanted, false))
	{
		TArray<FString> Names;
		Wanted.ParseIntoArray(Names, TEXT(","));
		while (Stage < int32(UE_ARRAY_COUNT(Views)) && !Names.ContainsByPredicate([&](const FString& N) { return FString(Views[Stage].Name).Contains(N); }))
		{
			++Stage;
		}
	}
	if (Stage >= UE_ARRAY_COUNT(Views))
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
		UE_LOG(LogTemp, Display, TEXT("NL3TEST view %s fps %.0f"), V.Name, Frames / FMath::Max(FrameSum, .001));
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
