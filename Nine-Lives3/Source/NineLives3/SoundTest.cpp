// Part of the -NLPlay self-test: voices, music and the car radio. Run it alone with -Only=sound:
// With -DeterministicAudio instead of -nosound it also records what the game plays, unheard, to Saved/BouncedWavFiles.
#include "AudioMixerBlueprintLibrary.h"
#include "City.h"
#include "Engine/World.h"
#include "NLGame.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Story.h"
#include "Town.h"

void ANLGame::WriteSoundTest()
{
	auto Add = [this](const FString& What, float Limit, TFunction<void()> First, TFunction<bool()> Done, TFunction<void(float)> Each = nullptr) { Play.Add({ TEXT("sound: ") + What, Limit, First, Done, Each }); };
	auto Record = [this](float Seconds) { if (GetWorld()->GetAudioDeviceRaw()) { UAudioMixerBlueprintLibrary::StartRecordingOutput(this, Seconds); } };
	auto Keep = [this](const TCHAR* Name) { if (GetWorld()->GetAudioDeviceRaw()) { UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, Name, TEXT("")); } };
	auto Ready = [this] { Story->SkipScene(); Cat->LeaveCar(); Town->ClearHeat(); EndEvent(); EventWait = 999; City->SetHour(13); City->SetRain(0, true); Open(EScreen::Play); };

	struct FCall { const TCHAR *Who, *Mood; };
	static const FCall Calls[] = { { TEXT("Munji"), TEXT("Greet") }, { TEXT("Munji"), TEXT("Happy") }, { TEXT("Leo"), TEXT("Greet") }, { TEXT("Leo"), TEXT("Annoyed") }, { TEXT("You"), TEXT("Ask") }, { TEXT("You"), TEXT("Hurt") },
		{ TEXT("Olive"), TEXT("Greet") }, { TEXT("Mabel"), TEXT("Ask") }, { TEXT("Rocco"), TEXT("Annoyed") }, { TEXT("Bit"), TEXT("Happy") }, { TEXT("Button"), TEXT("Scared") }, { TEXT("Rookie"), TEXT("Ask") },
		{ TEXT("Dog"), TEXT("Greet") }, { TEXT("PoliceDog"), TEXT("Angry") }, { TEXT("Barks"), TEXT("Angry") }, { TEXT("Mouse"), TEXT("Happy") }, { TEXT("Raccoon"), TEXT("Hurt") }, { TEXT("TownCat"), TEXT("Sleepy") } };
	Add(TEXT("eighteen voices, one after another"), 40, [this, Ready, Record]
	{
		Ready();
		Mark = FVector(0, NLSound::Music, 0);
		NLSound::Music = 0;
		Record(30);
	}, [this, Keep]
	{
		if (StageTime < UE_ARRAY_COUNT(Calls) * 1.5f + 1) { return false; }
		Keep(TEXT("voices"));
		NLSound::Music = Mark.Y;
		return Mark.X == UE_ARRAY_COUNT(Calls);
	}, [this](float)
	{
		if (const int32 i = int32(StageTime / 1.5f); i >= Mark.X && i < UE_ARRAY_COUNT(Calls))
		{
			Mark.X = i + 1;
			UE_LOG(LogTemp, Display, TEXT("NL3 voice %s %s at %.2f"), Calls[i].Who, Calls[i].Mood, StageTime);
			NLSound::Say(this, Calls[i].Who, Calls[i].Mood);
		}
	});

	struct FLeg { const TCHAR* Piece; TFunction<void()> Go; };
	static TArray<FLeg> Legs;
	auto At = [this](const TCHAR* Place, float Out) { const FPlace P = City->Place(Place); Cat->Place(P.Pos + FRotator(0, P.Yaw, 0).Vector() * Out + FVector(0, 0, 60), 0); };
	Legs = { { TEXT("OldDay"), [At] { At(TEXT("Home"), 300); } }, { TEXT("ParkDay"), [At] { At(TEXT("Park"), 900); } }, { TEXT("Rain"), [this] { City->SetRain(1, true); } },
		{ TEXT("SeaNight"), [this, At] { City->SetRain(0, true); City->SetHour(23); At(TEXT("Pier"), 0); } }, { TEXT("Fight"), [this] { Town->bNoPolice = false; Town->AddHeat(2.4f); } }, { TEXT("SeaNight"), [this] { Town->ClearHeat(); Town->bNoPolice = true; } } };
	Add(TEXT("the music follows place, weather, hour and danger"), 130, [this, Ready, Record]
	{
		Ready();
		Record(100);
		Mark = FVector(-1, 0, 0);
	}, [this, Keep]
	{
		if (Mark.X < Legs.Num()) { return false; }
		Keep(TEXT("walk"));
		return true;
	}, [this](float Dt)
	{
		// On to the next one five seconds after the right piece has begun
		const int32 i = int32(Mark.X);
		Mark.Y = i < 0 || (Legs.IsValidIndex(i) && Tape.Piece == Legs[i].Piece) ? Mark.Y + Dt : 0;
		if (Mark.Y > 5 || i < 0)
		{
			Mark = FVector(i + 1, 0, 0);
			UE_LOG(LogTemp, Display, TEXT("NL3 leg %d at %.1f s"), i + 1, StageTime);
			if (Legs.IsValidIndex(i + 1)) { Legs[i + 1].Go(); }
		}
	});
	Add(TEXT("drums join in when one paw is up"), 20, [this, Ready, Record] { Ready(); Record(20); }, [this, Keep]
	{
		if (StageTime < 14) { return false; }
		Keep(TEXT("drums"));
		const FBlend* B = Tape.Blends.Find(TEXT("Beat") + Tape.Piece);
		const bool bLoud = B && B->Volume > .05f;
		Town->ClearHeat();
		return bLoud;
	}, [this](float) { if (StageTime > 8) { Town->Heat = .6f; } });
	Add(TEXT("R changes the radio in the car"), 16, [this, Ready, Record]
	{
		Ready();
		Record(16);
		const FPlace P = City->Place("Home");
		const FVector Road = P.Pos + FRotator(0, P.Yaw, 0).Vector() * 700;
		ACar* C = Town->AddCar("Muscle", Road, P.Yaw + 90, FLinearColor(1, .16f, .10f));
		Cat->Place(Road + FVector(0, 0, 60), 0);
		Cat->EnterCar(C, false);
		Mark.X = 0;
	}, [this, Keep]
	{
		if (StageTime < 11) { return false; }
		Keep(TEXT("radio"));
		const bool bHeard = Cat->Car && Mark.X == 1 && Tape.Piece == "Cafe";
		Cat->LeaveCar();
		return bHeard;
	}, [this](float)
	{
		if (Mark.X == 0 && Tape.Piece == "Drive" && StageTime > 5) { Mark.X = 1; Tap(EKeys::R); }
	});
}
