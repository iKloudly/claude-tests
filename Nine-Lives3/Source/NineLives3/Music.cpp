// What plays when: the music of the town, the record player, the car radio, and the sounds of a place.
#include "NLGame.h"

#include "Cats.h"
#include "City.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"
#include "NLSound.h"
#include "PlayerCat.h"
#include "Sound/SoundWave.h"
#include "Story.h"
#include "Town.h"
#include "UObject/UObjectGlobals.h"

/** A piece from tools/make_music.py, and how long one of its bars lasts. */
struct FTune
{
	double Bar;
	float Volume = 1;
};

static const TMap<FString, FTune> Tunes = {
	{ "Menu", { 2.8571, 1.15f } }, { "OldDay", { 1.9355 } }, { "OldNight", { 3.2433 } }, { "EastDay", { 1.8181 } }, { "EastNight", { 2.7273 } }, { "ParkDay", { 1.2 } }, { "ParkNight", { 3.4286 } },
	{ "SeaDay", { 2.1429 } }, { "SeaNight", { 3.0 } }, { "Rain", { 3.5294 } }, { "Dawn", { 3.1579 } }, { "Cafe", { 2.0689 } }, { "Arcade", { 1.875 } }, { "Drive", { 2.2222, 1.1f } }, { "DriveNight", { 2.1053, 1.1f } },
	{ "Fight", { 1.3636, 1.3f } }, { "Fight2", { 1.7391, 1.3f } }, { "Final", { 1.4286, 1.4f } }, { "Sneak", { 2.2222 } }, { "Heist", { 2.0, 1.1f } }, { "Busk", { 1.9048 } }, { "Solo", { 3.6364 } }, { "Swing", { 1.7391 } } };

const TArray<FRecord> Records = {
	{ TEXT("Solo"), TEXT("Nine Lives, for one piano"), TEXT("Recorded at four in the morning. The neighbours are on it too."), 60 },
	{ TEXT("Swing"), TEXT("The Alley Cats Dance Band"), TEXT("From when everybody still had all nine."), 80 },
	{ TEXT("Cafe"), TEXT("Two Sugars, No Rush"), TEXT("Makes any room smell of coffee."), 45 },
	{ TEXT("SeaNight"), TEXT("Low Tide"), TEXT("Side B is just waves. People ask for side B."), 50 },
	{ TEXT("EastNight"), TEXT("Last Tram, Wet Collar"), TEXT("For staring out of windows."), 55 },
	{ TEXT("Arcade"), TEXT("Insert Coin"), TEXT("Four instruments. All of them beep."), 40 },
	{ TEXT("Busk"), TEXT("Fiddle, Live on the Corner"), TEXT("You can hear somebody drop a button in the hat."), 25 } };

struct FStation
{
	const TCHAR *Name, *Day, *Night;
};
static const FStation Stations[] = { { TEXT("Getaway FM"), TEXT("Drive"), TEXT("DriveNight") }, { TEXT("Radio Milk Bar"), TEXT("Cafe"), TEXT("OldNight") }, { TEXT("Eight-Bit Beach"), TEXT("Arcade"), TEXT("Arcade") },
	{ TEXT("Good Old Days FM"), TEXT("Swing"), TEXT("Solo") }, { TEXT("Radio off"), TEXT(""), TEXT("") } };

void ANLGame::PlayRecord(const FString& Id)
{
	Tape.Preview = Id;
}

void ANLGame::NextStation()
{
	Tape.Station = (Tape.Station + 1) % UE_ARRAY_COUNT(Stations);
	Pop(Stations[Tape.Station].Name);
	NLSound::Play(this, "Click", .6f, 1.6f);
}

/** Behind the door of a house, with a ceiling above. */
bool ANLGame::Within(const TCHAR* Name) const
{
	const FPlace P = City->Place(Name);
	const FVector In = FRotator(0, P.Yaw, 0).UnrotateVector(Cat->Spot() - P.Pos);
	return Tape.bCovered && In.X < -40 && In.X > -1700 && FMath::Abs(In.Y) < 1000;
}

/** The piece for this part of town, this weather and this hour. */
FString ANLGame::PieceHere()
{
	const FVector At = Cat->Spot();
	const FPlace Shore = City->Place("Arcade"), Park = City->Place("Park");
	const FVector West = City->Place("Market").Pos, Across = City->Place("Bank").Pos - West;
	// Where you are counts for a little more than where you might be going, so nothing changes back and forth on a border
	auto Stay = [this](const TCHAR* Q, float Margin) { return Tape.Quarter == Q ? Margin : 0.f; };
	const float Seaward = FVector::DotProduct(At - Shore.Pos, FRotator(0, Shore.Yaw, 0).Vector());
	const float East = FVector::DotProduct(At - West, Across) / Across.SizeSquared();
	if (Seaward > -700 - Stay(TEXT("Sea"), 900)) { Tape.Quarter = TEXT("Sea"); }
	else if (FVector::Dist2D(At, Park.Pos) < 3200 + Stay(TEXT("Park"), 900)) { Tape.Quarter = TEXT("Park"); }
	else if (East > .5f - Stay(TEXT("East"), .07f)) { Tape.Quarter = TEXT("East"); }
	else { Tape.Quarter = TEXT("Old"); }
	if (Within(TEXT("MilkBar"))) { return TEXT("Cafe"); }
	if (Within(TEXT("Arcade"))) { return TEXT("Arcade"); }
	if (City->Raining() > (Tape.Piece == "Rain" ? .2f : .45f)) { return TEXT("Rain"); }
	if (City->GetHour() > 5 && City->GetHour() < 7.5f) { return TEXT("Dawn"); }
	return Tape.Quarter + (City->Night() > .5f ? TEXT("Night") : TEXT("Day"));
}

/** Decides what should play now. bSoon is for whatever cannot wait for the end of a bar. */
FString ANLGame::PieceWanted(double Now, bool& bSoon)
{
	bSoon = true;
	if (Screen == EScreen::Title || Screen == EScreen::Slots || Screen == EScreen::Ending || (Screen == EScreen::Cats && Before != EScreen::Play))
	{
		return TEXT("Menu");
	}
	if (Screen == EScreen::Play) { Tape.Preview.Reset(); }
	else if (!Tape.Preview.IsEmpty()) { return Tape.Preview; }
	bool bFight = false, bBoss = false, bSneak = false;
	for (const AFolk* F : Town->Folk)
	{
		if (IsValid(F) && !F->IsDown() && F->IsFoe())
		{
			bFight |= F->Mind == EMind::Fight;
			bBoss |= F->Mind == EMind::Fight && F->bBoss;
			bSneak |= F->Side == ESide::Guard && FVector::Dist(F->GetActorLocation(), Cat->Spot()) < 4000;
		}
	}
	const FString Threat = bBoss ? TEXT("Final") : Town->Paws() > 1 ? TEXT("Fight") : bFight && Town->Paws() == 0 ? TEXT("Fight2") : bFight ? TEXT("Fight") : bSneak ? (Story->Mission == Tale::Heist ? TEXT("Heist") : TEXT("Sneak")) : TEXT("");
	// A fight does not end because somebody blinked, and does not change its tune halfway
	if (!Threat.IsEmpty() && (Tape.Danger.IsEmpty() || Tape.Danger == Threat || Threat == "Final" || Tape.Danger == "Sneak" || Tape.Danger == "Heist" || Now > Tape.DangerEnds)) { Tape.Danger = Threat; }
	if (!Threat.IsEmpty()) { Tape.DangerEnds = Now + 4; }
	if (Now < Tape.DangerEnds && !Tape.Danger.IsEmpty()) { return Tape.Danger; }
	Tape.Danger.Reset();
	const bool bNight = City->Night() > .5f;
	if (InRun() && bRunCar) { return bNight ? TEXT("DriveNight") : TEXT("Drive"); }
	if (Cat->Car && *Stations[Tape.Station].Day) { return bNight ? Stations[Tape.Station].Night : Stations[Tape.Station].Day; }
	if (bRecord) { return Save->Playing.IsEmpty() ? FString(TEXT("Menu")) : Save->Playing; }
	bSoon = Tape.Piece.IsEmpty();
	return PieceHere();
}

/** Brings a loop to this volume. It starts when it is first heard and stops when it no longer is. */
void ANLGame::Blend(const FString& Name, float Volume, float Seconds, float DeltaSeconds, double From)
{
	FBlend& B = Tape.Blends.FindOrAdd(Name);
	TObjectPtr<UAudioComponent>* A = Tracks.Find(Name);
	if (!A)
	{
		if (Volume <= 0)
		{
			return;
		}
		A = &Tracks.Add(Name, NLSound::Loop(this, Name, nullptr));
		if (From > 0) { (*A)->Play(From); }
		B.Now = 0;
		B.Began = FPlatformTime::Seconds() - From;
	}
	B.Now = FMath::FInterpConstantTo(B.Now, Volume > 0 ? 1.f : 0.f, DeltaSeconds, 1 / FMath::Max(Seconds, .05f));
	B.Volume = Volume > 0 ? FMath::FInterpTo(B.Volume > 0 ? B.Volume : Volume, Volume, DeltaSeconds, 3) : B.Volume;
	if (B.Now <= 0 && Volume <= 0)
	{
		(*A)->Stop();
		(*A)->DestroyComponent();
		Tracks.Remove(Name);
		B.Volume = 0;
		return;
	}
	(*A)->SetVolumeMultiplier(FMath::Max(.0011f, B.Volume * FMath::Sin(B.Now * HALF_PI))); // Two of these always add up to one loudness
}

void ANLGame::TickMusic(float DeltaSeconds)
{
	const double Now = FPlatformTime::Seconds();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const bool bOut = Screen == EScreen::Play && !Story->InScene();
	if (bOut && Cat->Car && PC && (PC->WasInputKeyJustPressed(KeyFor("Radio")) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)))
	{
		NextStation();
	}
	if (Now > Tape.NextLookUp)
	{
		Tape.NextLookUp = Now + .4;
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(Ceiling), false, Cat);
		if (Cat->Car) { Q.AddIgnoredActor(Cat->Car); }
		Tape.bCovered = GetWorld()->LineTraceSingleByChannel(Hit, Cat->Spot(), Cat->Spot() + FVector(0, 0, 1100), ECC_WorldStatic, Q);
	}

	// The piece
	auto Asset = [](const FString& Id) { return Id == "Busk" ? Id : TEXT("Music") + Id; };
	bool bSoon = false;
	const FString Want = Story->InScene() && !Tape.Piece.IsEmpty() && Screen == EScreen::Play ? Tape.Piece : PieceWanted(Now, bSoon); // Scenes keep what was playing
	if (Want != Tape.Wanted)
	{
		Tape.Wanted = Want;
		Tape.WantedAt = Now;
	}
	if (Want != Tape.Piece && Tunes.Contains(Want))
	{
		// Read from disk ahead of time, then come in on the first beat of a bar
		const FString Path = TEXT("/Game/Audio/S_") + Asset(Want), Drums = TEXT("/Game/Audio/S_Beat") + Want;
		const bool bReady = FindObject<USoundWave>(nullptr, *(Path + TEXT(".S_") + Asset(Want))) != nullptr;
		if (!bReady && (Tape.Asked != Want || Now > Tape.AskedAt + 10))
		{
			Tape.Asked = Want;
			Tape.AskedAt = Now;
			if (FPackageName::DoesPackageExist(Path)) { LoadPackageAsync(Path); }
			if (FPackageName::DoesPackageExist(Drums)) { LoadPackageAsync(Drums); }
		}
		const double Bar = Tape.Piece.IsEmpty() ? 1 : Tunes[Tape.Piece].Bar, Into = FMath::Fmod(Now - Tape.PieceAt, Bar);
		const bool bBar = Into < Tape.LastInto;
		Tape.LastInto = Into;
		if (bReady && (bSoon || (Now > Tape.WantedAt + 4 && bBar)))
		{
			const bool bHurry = Want == "Final" || Want.StartsWith(TEXT("Fight"));
			Tape.FadeOut = bHurry ? 1 : bSoon ? 1.6f : 3.2f;
			// Every piece goes on where it left off, at the last phrase of four bars, so that nobody hears only beginnings
			if (!Tape.Piece.IsEmpty()) { Tape.Left.Add(Tape.Piece, FMath::FloorToDouble((Now - Tape.PieceAt) / (Bar * 4)) * Bar * 4); }
			const double Long = FindObject<USoundWave>(nullptr, *(Path + TEXT(".S_") + Asset(Want)))->Duration;
			Tape.PieceFrom = bHurry ? 0 : FMath::Fmod(Tape.Left.FindRef(Want), Long);
			Tape.PieceFrom = Long - Tape.PieceFrom < 1 ? 0 : Tape.PieceFrom;
			Tape.Piece = Want;
			const FBlend* Still = Tracks.Contains(Asset(Want)) ? Tape.Blends.Find(Asset(Want)) : nullptr;
			Tape.PieceAt = Still ? Still->Began : Now - Tape.PieceFrom; // It may not have faded out yet
			Tape.LastInto = 0;
			UE_LOG(LogTemp, Display, TEXT("NL3MUSIC %s from %.1f fade %.1f"), *Tape.Piece, Tape.PieceFrom, Tape.FadeOut);
		}
	}
	const float DuckTo = Story->InScene() ? .4f : Screen == EScreen::Pause || Screen == EScreen::Settings ? .5f : 1;
	Tape.Duck = FMath::FInterpTo(Tape.Duck, DuckTo * (Story->NearMusic() ? .25f : 1), DeltaSeconds, 3);
	const float Loud = NLSound::Music * Tape.Duck;
	const bool bDrums = Town->Paws() == 1 && bOut;
	TArray<FString> Names;
	Tracks.GetKeys(Names);
	for (const FString& N : Names)
	{
		if ((N.StartsWith(TEXT("Music")) || N == "Busk") && N != Asset(Tape.Piece)) { Blend(N, 0, Tape.FadeOut, DeltaSeconds); }
		else if (N.StartsWith(TEXT("Beat")) && N != TEXT("Beat") + Tape.Piece) { Blend(N, 0, Tape.FadeOut, DeltaSeconds); }
	}
	if (const FTune* T = Tunes.Find(Tape.Piece))
	{
		const bool bStart = !Tracks.Contains(Asset(Tape.Piece));
		Blend(Asset(Tape.Piece), FMath::Max(.0001f, Loud * T->Volume), Tape.FadeOut, DeltaSeconds, bStart ? Tape.PieceFrom : 0);
		// Its drums run along unheard, bar for bar, and only come up when somebody is after you
		const FString Drums = TEXT("Beat") + Tape.Piece;
		if (Tracks.Contains(Drums) || (bStart && FindObject<USoundWave>(nullptr, *FString::Printf(TEXT("/Game/Audio/S_%s.S_%s"), *Drums, *Drums))))
		{
			Blend(Drums, bDrums ? FMath::Max(.0001f, Loud * 1.5f) : .0001f, .1f, DeltaSeconds);
		}
	}

	// The place
	const float Night = City->Night(), E = NLSound::Effects, Rain = City->Raining();
	const FPlace Shore = City->Place("Arcade"), Pier = City->Place("Pier");
	const float Seaward = FVector::DotProduct(Cat->Spot() - Shore.Pos, FRotator(0, Shore.Yaw, 0).Vector()), ToPier = FVector::DotProduct(Pier.Pos - Shore.Pos, FRotator(0, Shore.Yaw, 0).Vector());
	const float Sea = FMath::GetMappedRangeValueClamped(FVector2D(-1800, ToPier * .45f), FVector2D(0, 1), Seaward) * (Tape.bCovered ? .4f : 1);
	const float Air = Tape.bCovered ? .35f : 1;
	float Water = 0;
	for (const FThing& T : Things)
	{
		if (T.Kind == "Fountain") { Water = FMath::Max(Water, FMath::GetMappedRangeValueClamped(FVector2D(500, 2600), FVector2D(1, 0), float(FVector::Dist(T.At, Cat->Spot())))); }
	}
	const bool bTitle = OnTitle();
	Blend(TEXT("Day"), E * .30f * (1 - Night) * Air, 3, DeltaSeconds);
	Blend(TEXT("Night"), E * .20f * Night * Air, 3, DeltaSeconds);
	Blend(TEXT("Crickets"), E * .5f * Night * Air * (1 - Rain) * (1 - .7f * Sea), 4, DeltaSeconds);
	Blend(TEXT("Rain"), Rain > .02f ? E * .5f * Rain * (Tape.bCovered ? .25f : 1) : 0, 2, DeltaSeconds);
	Blend(TEXT("RainRoof"), Rain > .02f && Tape.bCovered ? E * .7f * Rain : 0, 1, DeltaSeconds);
	Blend(TEXT("Sea"), Sea > .01f ? E * 1.2f * Sea : 0, 2, DeltaSeconds);
	Blend(TEXT("Fountain"), Water > .01f && !bTitle ? E * .5f * Water * Water : 0, 1, DeltaSeconds);
	Blend(TEXT("Cafe"), !bTitle && Within(TEXT("MilkBar")) ? E * .9f : 0, 1.5f, DeltaSeconds);
	if (Now > Tape.NextGull)
	{
		Tape.NextGull = Now + FMath::FRandRange(6.f, 17.f);
		if (Sea > .15f && Night < .6f && Rain < .5f && bOut)
		{
			NLSound::At(this, "Gull#", Cat->Spot() + FRotator(0, FMath::FRandRange(0.f, 360.f), 0).Vector() * FMath::FRandRange(900.f, 2200.f) + FVector(0, 0, 900), .5f + .4f * Sea);
		}
	}
}
