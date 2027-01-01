// Two tours that take pictures: -NLMenus photographs every screen in both languages, -NLFaces the portraits for the interface.
#include "Animation/AnimInstance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Cats.h"
#include "City.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Tongue.h"
#include "Town.h"

void ANLGame::WriteMenuTour()
{
	auto Look = [this](const TCHAR* Lang, const FString& Name, TFunction<void()> First, float Wait = 1.3f)
	{
		const FString File = FString::Printf(TEXT("m_%s_%s"), Lang, *Name);
		Play.Add({ File, 20, [this, First] { bShot = false; First(); }, [this, Wait] { return StageTime > Wait + .4f && bShot; }, [this, File, Wait](float) { if (!bShot && StageTime > Wait) { bShot = true; Shot(File); } } });
	};
	for (const bool bKorean : { false, true })
	{
		const TCHAR* Lang = bKorean ? TEXT("ko") : TEXT("en");
		auto Screen1 = [this, Look, Lang](const TCHAR* Name, EScreen S, int32 Row = 0) { Look(Lang, Name, [this, S, Row] { Open(S); Pick = Row; if (S == EScreen::Cats) { PickedCat = Row; } }); };
		Look(Lang, TEXT("title"), [this, bKorean]
		{
			bPadLast = false;
			Prefs->Tongue = int32(bKorean ? ETongue::Korean : ETongue::English);
			ApplyPrefs(false);
			Open(EScreen::Title);
		}, 5);
		if (!bKorean)
		{
			Look(Lang, TEXT("title2"), [] {}, 17);
			Look(Lang, TEXT("title3"), [] {}, 15);
		}
		Look(Lang, TEXT("slots"), [this]
		{
			NewGame(1, 3);
			Story->Quit();
			Save->Mission = 5; Save->Money = 312; Save->Lives = 7; Save->Played = 5230; Save->Sardines = 0x2D3; Save->bOwnsCar = true; Save->bLoud = false;
			for (const TCHAR* Q : { TEXT("one_drink"), TEXT("needles") }) { Save->Quests.AddUnique(Q); }
			Save->Caught.Add(TEXT("Sardine"), 3); Save->Caught.Add(TEXT("Squid"), 1);
			Save->Closet.Add(TEXT("HatStraw"));
			for (int32 i = 0; i < 3; ++i) { Cat->bHas[i] = true; Cat->Ammo[i] = 12; }
			SaveGame();
			Open(EScreen::Title);
			Open(EScreen::Slots);
			Pick = 1;
		});
		Screen1(TEXT("cats"), EScreen::Cats, 0);
		Look(Lang, TEXT("play"), [this] { LoadGame(1); Town->bNoPolice = true; City->SetHour(17); }, 4.5f);
		Look(Lang, TEXT("busy"), [this] { Cat->Health = Cat->MaxHealth * .45f; Cat->Treat = ETreat::Coffee; Cat->TreatTime = 130; Cat->Gadget = 0; Save->Money += 45; Pop(TEXT("+$45 and one mitten")); Story->Radio("Leo", TEXT("They've lost you. Don't move. Don't wave. Munji, stop waving.")); PopTime = 4; Town->Heat = 2.6f; }, 1.6f);
		Look(Lang, TEXT("pad"), [this] { bPadLast = true; Town->ClearHeat(); Cat->Health = Cat->MaxHealth; Prefs->bHints = true; Cat->Place(Story->Inside("MilkBar", 420, -330), 180); }, 1.4f);
		Look(Lang, TEXT("race"), [this] { bPadLast = Prefs->bHints = false; Cat->Place(City->Place("Home").Pos + FVector(0, 500, 60), 0); StartRun(TEXT("Milk round"), { Cat->Spot() + FVector(3000, 0, 0), Cat->Spot() + FVector(6000, 0, 0) }, 40, false, 260, nullptr); }, 1.2f);
		Look(Lang, TEXT("pause"), [this] { RunGates.Reset(); BannerTime = 0; Open(EScreen::Pause); });
		Screen1(TEXT("settings"), EScreen::Settings, 4);
		Screen1(TEXT("keys"), EScreen::Keys, 4);
		Look(Lang, TEXT("quests"), [this] { Open(EScreen::Play); Open(EScreen::Quests); Pick = FMath::Min(1, Items.Num() - 1); });
		Screen1(TEXT("map"), EScreen::Map);
		Screen1(TEXT("shop"), EScreen::Shop, 0);
		Screen1(TEXT("cafe"), EScreen::Cafe, 2);
		Screen1(TEXT("garage"), EScreen::Garage, 1);
		Look(Lang, TEXT("wardrobe"), [this] { Open(EScreen::Play); Cat->Place(Story->Inside("DecoPink", -335, 230), City->Place("DecoPink").Yaw); Open(EScreen::Wardrobe); Pick = 3; }, 1.8f);
		Look(Lang, TEXT("outfit"), [this] { Pick = 14; }, 1.f);
		Screen1(TEXT("roof"), EScreen::Roof, 3);
		Look(Lang, TEXT("smith"), [this] { Save->Upgrades = { TEXT("Claws") }; Open(EScreen::Smith); Pick = 1; });
		Screen1(TEXT("music"), EScreen::Music, 2);
		Screen1(TEXT("furniture"), EScreen::Furniture, 10);
		Screen1(TEXT("night"), EScreen::Night, 0);
		Look(Lang, TEXT("poor"), [this] { Pick = 4; Save->Money = 9; Tap(EKeys::Enter); }, .8f);
		Look(Lang, TEXT("bag"), [this]
		{
			Save->Money = 312;
			Save->Items.Reset();
			for (const TCHAR* F : { TEXT("Tuna rice ball"), TEXT("Mystery can"), TEXT("Strawberry milk"), TEXT("Sheet music") }) { Give(F, 2); }
			Save->Bag.Add(TEXT("Squid"), 2);
			Open(EScreen::Play);
			Open(EScreen::Bag);
		});
		Look(Lang, TEXT("bag2"), [this] { Pick = Items.Num() - 3; });
		Look(Lang, TEXT("stops"), [this]
		{
			Save->Stops.Reset();
			for (int32 i = 0; i < BusStops.Num() - 2; ++i) { Save->Stops.Add(BusStops[i].Name); }
			StopAt = 1;
			Open(EScreen::Play);
			Open(EScreen::Stops);
		});
		// The stalls themselves, from where a customer comes
		for (int32 i = 0; i < 4; ++i)
		{
			Look(Lang, FString::Printf(TEXT("stall%d"), i), [this, i]
			{
				Open(EScreen::Play);
				City->SetHour(i == 3 ? 21.5f : 15);
				if (!Stands.IsValidIndex(i)) { return; }
				const FRotator Way = Stands[i]->GetActorRotation();
				Cat->Place(Stands[i]->GetActorLocation() + Way.RotateVector(FVector(i == 3 ? 420 : 200, -60, 60)), Way.Yaw + 180);
			}, 2.6f);
		}
		Look(Lang, TEXT("stop"), [this]
		{
			City->SetHour(15);
			if (BusStops.IsEmpty()) { return; }
			const FStop& B = BusStops[0];
			Cat->Place(B.At + FRotator(0, B.Yaw, 0).RotateVector(FVector(190, 40, 60)), B.Yaw + 180);
		}, 1.8f);
		Look(Lang, TEXT("parcel"), [this] { Cat->Place(Story->Inside("OfficeB", -420, -280), City->Place("OfficeB").Yaw + 180); StartParcels(); }, 2.f);
		Look(Lang, TEXT("car"), [this]
		{
			RunGates.Reset();
			BannerTime = 0;
			for (ACar* C : Town->Cars) { if (IsValid(C) && !C->bCop && !C->bTraffic && !Cat->Car) { C->Health = 24; Cat->EnterCar(C, false); } }
		}, 1.6f);
		Screen1(TEXT("album"), EScreen::Album, 4);
		Look(Lang, TEXT("kind"), [this] { Save->Kindness.Add(TEXT("Tin"), 9); Save->Kindness.Add(TEXT("Button"), 9); BuildMenu(); Pick = Items.Num() - 2; }, 1.f);
		Look(Lang, TEXT("choice"), [this] { Choose(TEXT("Start again?"), TEXT("This replaces the save in slot 2 once you pick a cat."), TEXT("Keep my save"), TEXT("Start again"), [](int32) {}); });
		Look(Lang, TEXT("ending"), [this] { Open(EScreen::Play); Save->Ending = 1; Save->Damage = 4210; Save->Defeated = 63; Open(EScreen::Ending); }, 3.5f);
		Look(Lang, TEXT("talk"), [this]
		{
			Open(EScreen::Play);
			City->SetHour(17.5f);
			if (const AFolk* F = Story->Cast("Olive")) { Cat->Place(F->GetActorLocation() + F->GetActorForwardVector() * 220, 0); }
			Story->Scene({ { TEXT("Olive"), TEXT("Rent's up again.") }, { TEXT("You"), TEXT("Meow.") }, { TEXT("Olive"), TEXT("Listen. The alley has a deed. My grandmother hid it in the one thing no dog would ever look at twice: the Crown Sardine. Solid gold. Terribly ugly.") } });
			BannerTime = 0;
		});
		Look(Lang, TEXT("reply"), [this] { Story->NextLine(); }, .9f);
		Look(Lang, TEXT("long"), [this] { Story->NextLine(); }, 4.f);
		Look(Lang, TEXT("back"), [this] { Story->BackLine(); }, .9f);
		Look(Lang, TEXT("log"), [this] { Story->NextLine(); Tap(EKeys::L); }, .9f);
		Look(Lang, TEXT("banner"), [this] { Story->SkipScene(); Cat->Place(City->Place("Home").Pos + FVector(0, 500, 60), 0); Banner(TEXT("Paid back"), TEXT("Kindness, with interest   +$50")); }, 1.2f);
		Look(Lang, TEXT("down"), [this] { BannerTime = 0; Cat->Hurt(9999, FVector::ZeroVector, nullptr); }, .9f);
		Look(Lang, TEXT("lock"), [this] { Cat->Revive(); Story->bCracking = true; Story->Notch = 60; Story->Needle = 20; Story->Pins = 2; }, .5f);
		Look(Lang, TEXT("arcade"), [this] { Story->bCracking = false; StartArcade(); }, 3.5f);
		Look(Lang, TEXT("photo"), [this] { Open(EScreen::Play); Open(EScreen::Photo); });
		Look(Lang, TEXT("done"), [this] { Open(EScreen::Play); }, .3f);
	}
}

/** Everybody who speaks, one at a time on the beach road, cut to a square and saved where the interface looks for them. */
void ANLGame::WriteFaces()
{
	static TArray<FString> Who = { TEXT("Munji"), TEXT("Leo"), TEXT("Matcha"), TEXT("Latte"), TEXT("Olive"), TEXT("Mabel"), TEXT("Wrench"), TEXT("Bit"), TEXT("Rocco"), TEXT("Barks"), TEXT("Knuckles"),
		TEXT("Tofu"), TEXT("Hotteok"), TEXT("Potato"), TEXT("Beanie"), TEXT("Mochi"), TEXT("Barley"), TEXT("Tuna"), TEXT("Sundae"), TEXT("Biscuit"), TEXT("Duchess"), TEXT("Shadow"), TEXT("Tank"), TEXT("Miso"), TEXT("Pharaoh") };
	if (FString Only; FParse::Value(FCommandLine::Get(), TEXT("Who="), Only, false))
	{
		Only.ParseIntoArray(Who, TEXT(","));
	}
	static FString Now;
	static int32 Saved = 0;
	const FVector Spot(-2600, 12000, City->Place("Home").Pos.Z + 60);
	Play.Add({ TEXT("a finished save, with everybody in town"), 6, [this]
	{
		NewGame(1, 0);
		Story->Quit();
		Story->SkipScene();
		Save->Mission = Tale::Count;
		SaveGame();
		LoadGame(1);
		City->SetHour(17.4f);
		Town->WantFolk = Town->WantCars = 0;
		GetWorld()->GetGameViewport()->OnScreenshotCaptured().AddLambda([](int32 PW, int32 PH, const TArray<FColor>& Pixels)
		{
			const int32 Side = PH;
			TArray<FColor> Cut, Small;
			Cut.Reserve(Side * Side);
			for (int32 y = 0; y < Side; ++y) { for (int32 x = 0; x < Side; ++x) { FColor C = Pixels[y * PW + (PW - Side) / 2 + x]; C.A = 255; Cut.Add(C); } }
			Small.SetNumUninitialized(256 * 256);
			FImageUtils::ImageResize(Side, Side, Cut, 256, 256, Small, false);
			Saved += FImageUtils::SaveImageByExtension(*(FPaths::ProjectContentDir() / TEXT("Data/Faces") / Now + TEXT(".png")), FImageView(Small.GetData(), 256, 256));
		});
	}, [this] { return StageTime > 4; }, nullptr });
	for (const FString& Name : Who)
	{
		Play.Add({ TEXT("portrait of ") + Name, 8, [this, Name, Spot]
		{
			Now = Name;
			bShot = false;
			Mark.X = Saved;
			AAnimal* A = Story->Cast(Name);
			for (int32 i = 0; i < 6; ++i) { if (Name == CatKinds[i].Name) { Cat->SetCat(i); A = Cat; } }
			for (AFolk* F : Town->Folk) { if (!A && IsValid(F) && F->Title == Name) { A = F; } } // Shopkeepers
			if (!A) { A = Town->AddFolk(Name == TEXT("Barks") || Name == TEXT("Knuckles") ? TEXT("Bulldog") : TEXT("TownCat"), ESide::Friend, Spot, 90); }
			Marks.Empty();
			Cat->Place(Spot + FVector(A == Cat ? 0 : 3000, 0, 0), 90);
			Cat->bFrozen = true;
			if (AFolk* F = ::Cast<AFolk>(A))
			{
				F->bFollow = false;
				F->Post = Spot;
				F->BaseMove = "Idle";
				F->SetActorHiddenInGame(false);
				F->SetActorLocationAndRotation(Spot, FRotator(0, 90, 0), false, nullptr, ETeleportType::TeleportPhysics);
			}
			Sitter = A;
			GetWorld()->GetFirstPlayerController()->SetViewTarget(Eye);
		}, [this] { return bShot && Saved > Mark.X; }, [this](float)
		{
			AAnimal* A = Sitter.Get();
			if (!A) { return; }
			Screen = EScreen::Photo; // Nothing else moves the camera
			A->SetActorRotation(FRotator(0, 90, 0));
			A->SetActorHiddenInGame(false); // Some only come out at night
			const USkeletalMeshComponent* M = A->GetMesh();
			const float Big = FMath::Clamp(M->Bounds.BoxExtent.Z / 45, .5f, 2.2f);
			const FVector Head = M->DoesSocketExist("head") ? M->GetSocketLocation("head") : M->Bounds.Origin + FVector(0, 0, M->Bounds.BoxExtent.Z * .5f);
			const FVector Aim = Head + FVector(0, 14, 7.5f) * Big, From = Aim + FRotator(6, 90 - 24, 0).Vector() * 110 * Big;
			Eye->GetCameraComponent()->SetFieldOfView(38);
			Eye->SetActorLocationAndRotation(From, (Aim - From).Rotation());
			City->Focus(FVector::Dist(From, Head) - 12 * Big, 2.8f);
			if (!bShot && StageTime > 1.6f) { bShot = true; Shot(TEXT("face"), false); }
		} });
		Play.Add({ TEXT("next"), 1, [this, Spot] { if (AAnimal* A = Sitter.Get(); A && A != Cat) { A->SetActorLocation(Spot + FVector(-4000 - 200 * Stage, 0, 0), false, nullptr, ETeleportType::TeleportPhysics); } }, [this] { return StageTime > .1f; }, nullptr });
	}
}
