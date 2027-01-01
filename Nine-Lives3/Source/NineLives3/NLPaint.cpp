// The paint box of the interface: fonts, icons, soft panels, keys and the painted map.
#include "NLHud.h"

#include "Async/ParallelFor.h"
#include "CanvasItem.h"
#include "Cats.h"
#include "City.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Hash/CityHash.h"
#include "Framework/Application/SlateApplication.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "NLGame.h"
#include "PlayerCat.h"
#include "Rendering/SlateRenderer.h"
#include "Story.h"
#include "TextureResource.h"
#include "Tongue.h"
#include "Town.h"

using namespace Hue;

int32 ANLHud::WordsDrawn = 0;
int32 ANLHud::WordsLost = 0;
int32 ANLHud::WordsCut = 0;

namespace
{
	constexpr float ChartScale = 28; // Centimetres per pixel of the painted map
	const FVector2D ChartFrom(-28000, -14500);
	constexpr int32 ChartW = 2000, ChartH = 1250;
}

void ANLHud::LoadLook()
{
	auto Face = [](const TCHAR* File) { return MakeShared<FStandaloneCompositeFont>("Regular", FPaths::ProjectContentDir() / TEXT("Data/Fonts") / File, EFontHinting::Default, EFontLoadingPolicy::LazyLoad); };
	Title = Face(TEXT("BagelFatOne-Regular.ttf"));
	Plain = Face(TEXT("Pretendard-SemiBold.ttf"));
	Carrier = NewObject<UFont>(this); // The canvas skips text without a font object, even though size and face come from Font()
	Carrier->FontCacheType = EFontCacheType::Runtime;
	Shapes = Load(TEXT("UI/shapes.png"));
	Wares = Load(TEXT("UI/goods.png"));
	PaintMap();
}

/** Makes a texture with all its smaller versions, or icons would shimmer when they are drawn small. */
UTexture2D* ANLHud::Upload(TArray<FColor> Pixels, int32 PW, int32 PH)
{
	UTexture2D* T = UTexture2D::CreateTransient(PW, PH, PF_B8G8R8A8);
	T->NeverStream = true;
	T->Filter = TF_Trilinear;
	T->AddressX = T->AddressY = TA_Clamp;
	for (bool bFirst = true;; bFirst = false)
	{
		FTexturePlatformData* D = T->GetPlatformData();
		if (!bFirst)
		{
			D->Mips.Add(new FTexture2DMipMap(PW, PH, 1));
		}
		FTexture2DMipMap& M = D->Mips.Last();
		M.BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(M.BulkData.Realloc(int64(PW) * PH * 4), Pixels.GetData(), int64(PW) * PH * 4);
		M.BulkData.Unlock();
		if (PW < 8 || PH < 8)
		{
			break;
		}
		const int32 NW = PW / 2, NH = PH / 2;
		TArray<FColor> Half;
		Half.SetNumUninitialized(NW * NH);
		for (int32 y = 0; y < NH; ++y)
		{
			for (int32 x = 0; x < NW; ++x)
			{
				const FColor &A = Pixels[y * 2 * PW + x * 2], &B = Pixels[y * 2 * PW + x * 2 + 1], &C = Pixels[(y * 2 + 1) * PW + x * 2], &E = Pixels[(y * 2 + 1) * PW + x * 2 + 1];
				Half[y * NW + x] = FColor((A.R + B.R + C.R + E.R + 2) / 4, (A.G + B.G + C.G + E.G + 2) / 4, (A.B + B.B + C.B + E.B + 2) / 4, (A.A + B.A + C.A + E.A + 2) / 4);
			}
		}
		Pixels = MoveTemp(Half);
		PW = NW;
		PH = NH;
	}
	T->UpdateResource();
	return T;
}

UTexture2D* ANLHud::Load(const FString& File)
{
	FImage I;
	if (!FImageUtils::LoadImage(*(FPaths::ProjectContentDir() / TEXT("Data") / File), I))
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 cannot read %s"), *File);
		return nullptr;
	}
	I.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	const TArrayView64<FColor> P = I.AsBGRA8();
	return Upload(TArray<FColor>(P.GetData(), int32(P.Num())), I.SizeX, I.SizeY);
}

/** The town as an illustrated map, worked out from the same grid and roofs as the real one. */
void ANLHud::PaintMap()
{
	TArray<FColor> Out;
	Out.SetNumUninitialized(ChartW * ChartH);
	struct FHouse { FVector2f C, E; FLinearColor Colour; };
	TArray<FHouse> Houses;
	const FLinearColor Tiles[] = { Of(0xD9805C), Of(0xE8B15A), Of(0x6FA9A0), Of(0xC96A55), Of(0xE3C08E), Of(0x8FA7B8) };
	for (const FBox2D& R : Game->City->RoofBoxes())
	{
		const FVector2D C = R.GetCenter();
		Houses.Add({ FVector2f(C), FVector2f(R.GetExtent()), Tiles[uint32(FMath::Abs(C.X * .013 + C.Y * .007)) % UE_ARRAY_COUNT(Tiles)] });
	}
	auto Box = [](FVector2f P, FVector2f E, float R) // Distance to a rounded box
	{
		const FVector2f D(FMath::Abs(P.X) - E.X + R, FMath::Abs(P.Y) - E.Y + R);
		return FVector2f(FMath::Max(D.X, 0.f), FMath::Max(D.Y, 0.f)).Size() + FMath::Min(FMath::Max(D.X, D.Y), 0.f) - R;
	};
	const FLinearColor Road = Of(0xFFF8E7), Dash = Of(0xE9CF97), Paving = Of(0xE9D2A6), Kerb = Of(0xCDAF7C), Lawn = Of(0xA7C67C), Tree = Of(0x7FA85B), Square = Of(0xF0C892),
		Meadow = Of(0xD9D6A2), Sand = Of(0xF6DFA6), Foam = Of(0xEAF6EC), Shallow = Of(0x86C9C1), Sea = Of(0x3E8F9C), Wood = Of(0xB07B4E);
	constexpr float BX = ATown::BlockX, BY = ATown::BlockY, HR = ATown::HalfRoad, Strand = BY * 2 + HR + 400; // Where the beach begins
	ParallelFor(ChartH, [&](int32 y)
	{
		TArray<const FHouse*, TInlineAllocator<32>> Near;
		const float PY = ChartFrom.Y + (y + .5f) * ChartScale;
		for (const FHouse& B : Houses) { if (FMath::Abs(PY - B.C.Y) < B.E.Y + 300) { Near.Add(&B); } }
		for (int32 x = 0; x < ChartW; ++x)
		{
			const FVector2f P(ChartFrom.X + (x + .5f) * ChartScale, PY);
			auto Over = [](FLinearColor& C, const FLinearColor& D, float Away, float A = 1) { C = FMath::Lerp(C, D, A * FMath::Clamp(.5f - Away / ChartScale, 0.f, 1.f)); };
			const float Coast = Strand + 2500 + 130 * FMath::Sin(P.X / 1900) + 60 * FMath::Sin(P.X / 640);
			FLinearColor C = Meadow;
			// The streets, then a rounded block in every gap between them
			Over(C, Road, Box(P - FVector2f(0, 0), FVector2f(BX * 2.5f + HR, BY * 2 + HR), 700));
			const int32 I = FMath::Clamp(FMath::FloorToInt(P.X / BX + 2.5f), 0, 4), J = FMath::Clamp(FMath::FloorToInt(P.Y / BY + 2), 0, 3);
			if (FMath::Abs(P.X) < BX * 2.5f && FMath::Abs(P.Y) < BY * 2)
			{
				const FVector2f L(P.X - (I - 2) * BX, P.Y - (J - 1.5f) * BY);
				const float InX = BX / 2 - FMath::Abs(L.X), InY = BY / 2 - FMath::Abs(L.Y);
				if (FMath::Min(InX, InY) < 40 && FMath::Max(InX, InY) > 900 && FMath::Frac((InX < InY ? P.Y : P.X) / 420) < .5f) { C = Dash; }
				const float D = Box(L, FVector2f(BX / 2 - HR, BY / 2 - HR), 260);
				const bool bPark = I == 2 && J == 2, bMarket = I == 1 && J == 1;
				Over(C, Kerb, D - 45);
				Over(C, bPark ? Lawn : bMarket ? Square : Paving, D);
				if (bPark && D < -120)
				{
					Over(C, Road, FMath::Abs(L.Size() - 900) - 130);
					Over(C, Road, FMath::Min(FMath::Abs(L.X), FMath::Abs(L.Y)) - 90);
					Over(C, Sea, L.Size() - 420);
					Over(C, Foam, FMath::Abs(L.Size() - 420) - 40);
					for (int32 k = 0; k < 14; ++k)
					{
						const FVector2f T(FMath::Sin(k * 2.4f) * (1250 + k % 3 * 380), FMath::Cos(k * 2.4f) * (1150 + k % 2 * 330));
						Over(C, Tree, (L - T).Size() - 190 - k % 3 * 40);
					}
				}
				if (bMarket && FMath::Abs(FMath::Frac((L.X + L.Y) / 700) - .5f) < .06f && D < -60) { C = FMath::Lerp(C, Kerb, .35f); }
			}
			Over(C, Sand, Strand - P.Y);
			if (P.Y > Coast - 200)
			{
				const float Depth = FMath::SmoothStep(0.f, 3600.f, P.Y - Coast);
				Over(C, Foam, Coast - 130 - P.Y);
				Over(C, FMath::Lerp(Shallow, Sea, Depth), Coast - P.Y);
				const float Row = FMath::FloorToFloat(P.Y / 1100), U = FMath::Frac(P.X / 2900 + Row * .37f), V = FMath::Frac(P.Y / 1100);
				if (P.Y > Coast + 500 && U > .3f && U < .62f && FMath::Abs(V - .5f - .05f * FMath::Sin(U * 60)) < .028f) { C = FMath::Lerp(C, Foam, .55f); }
			}
			const float Pier = Box(P - FVector2f(0, Strand + 2800), FVector2f(400, 2800), 60);
			Over(C, Script, Pier - 60, .35f);
			Over(C, FMath::Frac(P.Y / 260) < .12f ? Wood * .8f : Wood, Pier);
			for (const FHouse* B : Near)
			{
				Over(C, Script, Box(P - B->C - FVector2f(90, 130), B->E, 60), .28f);
			}
			for (const FHouse* B : Near)
			{
				const float D = Box(P - B->C, B->E, 60);
				Over(C, B->Colour * .72f, D);
				Over(C, B->Colour, D + 60);
				Over(C, B->Colour * 1.18f, FMath::Max(D + 60, (P.Y - B->C.Y) * .6f + (P.X - B->C.X) * .4f)); // Sun from the top left
			}
			C.A = 1;
			Out[y * ChartW + x] = C.GetClamped().ToFColorSRGB();
		}
	});
	Chart = Upload(MoveTemp(Out), ChartW, ChartH);
}

// ------------------------------------------------------------- text

const FSlateFontInfo ANLHud::Font(float Size, bool bTitle) const
{
	return FSlateFontInfo(bTitle ? Title : Plain, FMath::Max(4.f, FMath::RoundToFloat(Size * S * .75f)));
}

FVector2D ANLHud::Measure(const FString& English, float Size, bool bTitle) const
{
	return FVector2D(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Tongue::Tr(English), Font(Size, bTitle))) / S;
}

float ANLHud::Words(const FString& English, float X, float Y, float Size, FLinearColor C, EAlign A, bool bTitle, bool bShadow, float Most)
{
	const FString T = Tongue::Tr(English);
	float Wide = Measure(T, Size, bTitle).X;
	if (Most > 0 && Wide > Most)
	{
		const float Small = FMath::Max(Size * .6f, Size * Most / Wide * .985f);
		Y += (Size - Small) * .55f;
		Size = Small;
		Wide = Measure(T, Size, bTitle).X;
	}
	X -= A == EAlign::Centre ? Wide / 2 : A == EAlign::Right ? Wide : 0;
	X += Shift.X;
	Y += Shift.Y;
	C.A *= Alpha;
	if (C.A < .004f)
	{
		return Wide;
	}
	if ((X < -2 || X + Wide > W + 2 || Y < -4 || Y + Size > H + 2 || (Most > 0 && Wide > Most + 2)) && Age > .6f && Shift.IsNearlyZero(1))
	{
		static TSet<FString> Told;
		if (!Told.Contains(T))
		{
			Told.Add(T);
			++WordsCut;
			UE_LOG(LogTemp, Display, TEXT("NL3TEST text cut off, %.0f wide at %.0f %.0f: %s"), Wide, X, Y, *T);
		}
	}
	FCanvasTextItem Item(FVector2D(X * S, Y * S), FText::FromString(T), Font(Size, bTitle), C);
	Item.Font = Carrier;
	if (bShadow)
	{
		Item.EnableShadow(FLinearColor(0, 0, 0, .55f * C.A), FVector2D(0, FMath::Max(1.f, Size * .055f * S)));
	}
	Canvas->DrawItem(Item);
	(Item.DrawnSize.X > 0 || T.IsEmpty() ? WordsDrawn : WordsLost)++;
	return Wide;
}

void ANLHud::Sticker(const FString& T, float X, float Y, float Size, FLinearColor C, EAlign A, float Edge)
{
	Words(T, X, Y + Edge * 1.6f, Size, Dim(Deep, C.A * .45f), A, true, false);
	for (int32 i = 0; i < 12; ++i)
	{
		const float Q = i * UE_TWO_PI / 12;
		Words(T, X + FMath::Cos(Q) * Edge, Y + FMath::Sin(Q) * Edge, Size, Dim(Ink, C.A), A, true, false);
	}
	Words(T, X, Y, Size, C, A, true, false);
}

/** How much it hurts to end a line after word A when B comes next. 0 is a natural pause. */
static float BreakCost(const FString& A, const FString& B)
{
	static const TSet<FString> Leans = { // These belong to the word after them
		TEXT("이"), TEXT("그"), TEXT("저"), TEXT("한"), TEXT("두"), TEXT("세"), TEXT("네"), TEXT("내"), TEXT("제"), TEXT("이런"), TEXT("그런"), TEXT("저런"), TEXT("안"), TEXT("못"), TEXT("더"), TEXT("잘"), TEXT("꽤"), TEXT("너무"), TEXT("참"), TEXT("딱"), TEXT("막"), TEXT("제일"), TEXT("가장"), TEXT("아주"), TEXT("몇"), TEXT("어떤"), TEXT("무슨"), TEXT("새"), TEXT("첫"), TEXT("우리"), TEXT("완전"), TEXT("진짜"), TEXT("다"), TEXT("왜"),
		TEXT("a"), TEXT("an"), TEXT("the"), TEXT("my"), TEXT("your"), TEXT("his"), TEXT("her"), TEXT("our"), TEXT("their"), TEXT("its"), TEXT("of"), TEXT("to"), TEXT("in"), TEXT("on"), TEXT("at"), TEXT("for"), TEXT("with"), TEXT("from"), TEXT("by"), TEXT("no"), TEXT("not"), TEXT("is"), TEXT("are"), TEXT("was"), TEXT("be"), TEXT("very"), TEXT("too"), TEXT("so"), TEXT("more"), TEXT("than"), TEXT("and"), TEXT("or"), TEXT("but"), TEXT("one"), TEXT("two"), TEXT("three"), TEXT("i"), TEXT("you"), TEXT("we"), TEXT("it"), TEXT("he"), TEXT("she"), TEXT("they"), TEXT("that's"), TEXT("it's"), TEXT("i'm") };
	static const TSet<FString> Tied = { TEXT("거"), TEXT("건"), TEXT("걸"), TEXT("게"), TEXT("줄"), TEXT("수"), TEXT("때"), TEXT("데"), TEXT("적"), TEXT("뒤"), TEXT("앞"), TEXT("옆"), TEXT("안"), TEXT("밑"), TEXT("위"), TEXT("중"), TEXT("좀"), TEXT("해"), TEXT("돼") }; // And these to the one before
	static const TCHAR* TiedStart[] = { TEXT("있"), TEXT("없"), TEXT("싶"), TEXT("않"), TEXT("거야"), TEXT("거지"), TEXT("거든"), TEXT("거예"), TEXT("거라"), TEXT("건데"), TEXT("건지"), TEXT("것"), TEXT("했는데"), TEXT("했어"), TEXT("했다"), TEXT("했지"), TEXT("했거든"), TEXT("하는데"), TEXT("못"), TEXT("근처"), TEXT("만큼"), TEXT("동안"), TEXT("번"), TEXT("버렸"), TEXT("버려"), TEXT("줄게"), TEXT("줘"), TEXT("봐"), TEXT("볼게"), TEXT("볼까"), TEXT("됐"), TEXT("돼"), TEXT("되") };
	static const TCHAR* Clauses[] = { TEXT("는데"), TEXT("은데"), TEXT("인데"), TEXT("니까"), TEXT("지만"), TEXT("면"), TEXT("고"), TEXT("서"), TEXT("며"), TEXT("거나"), TEXT("든지"), TEXT("자마자"), TEXT("다가"), TEXT("도록") };
	static const TCHAR* Particles[] = { TEXT("은"), TEXT("는"), TEXT("이"), TEXT("가"), TEXT("을"), TEXT("를"), TEXT("에"), TEXT("의"), TEXT("로"), TEXT("도"), TEXT("와"), TEXT("과"), TEXT("랑"), TEXT("만"), TEXT("께"), TEXT("한테"), TEXT("까지"), TEXT("부터") };
	static const TSet<FString> Joins = { TEXT("and"), TEXT("but"), TEXT("or"), TEXT("because"), TEXT("so"), TEXT("that"), TEXT("when"), TEXT("if"), TEXT("who"), TEXT("which"), TEXT("until"), TEXT("while"), TEXT("then"), TEXT("with"), TEXT("before"), TEXT("after"), TEXT("than"), TEXT("for"), TEXT("to"), TEXT("in"), TEXT("on"), TEXT("at"), TEXT("from"), TEXT("by"), TEXT("of") };
	const FString Closing(TEXT("\"')]\u201d\u2019")), Stops(TEXT(".!?~\u2026"));
	auto Any = [](const auto& List, auto Test) { for (const TCHAR* Q : List) { if (Test(Q)) { return true; } } return false; };
	FString Word = A;
	while (Word.Len() && Closing.Contains(Word.Right(1))) { Word.LeftChopInline(1); }
	if (Word.IsEmpty())
	{
		return 60;
	}
	const TCHAR End = Word[Word.Len() - 1];
	if (Stops.Contains(Word.Right(1))) { return 0; }
	if (End == ',' || End == ';' || End == ':') { return 14; }
	if (B[0] == '(') { return 5; }
	if (FChar::IsDigit(End) || End == '/' || End == '$' || End == '(' || B == TEXT("/")) { return 400; } // A number stays with its unit
	if (B[0] == '-' || B[0] == '+' || B[0] == '&') { return 60; }
	while (Word.Len() > 1 && (Word[0] == '(' || Word[0] == '"' || Word[0] == '\'')) { Word.RightChopInline(1); }
	if (Leans.Contains(Word)) { return 130; }
	if (End >= 0xAC00 && End <= 0xD7A3)
	{
		auto Ends = [&Word](const TCHAR* Q) { return Word.EndsWith(Q); };
		const float Pause = Word.Len() < 2 ? 70 : Any(Clauses, Ends) ? 26 : Any(Particles, Ends) ? 44 : 70;
		FString Next = B;
		while (Next.Len() && (Stops.Contains(Next.Right(1)) || Next.EndsWith(TEXT(",")))) { Next.LeftChopInline(1); }
		return Pause + (Tied.Contains(Next) || Any(TiedStart, [&B](const TCHAR* Q) { return B.StartsWith(Q); }) ? 80 : 0);
	}
	return Joins.Contains(B) ? 38 : 70;
}

/**
 * Breaks a text where a reader would pause: after a sentence, then a comma, then a phrase, and into lines of similar length.
 * A line break in the text itself always wins. Remembers its answers, because the same lines are drawn every frame.
 */
TArray<FString> ANLHud::Wrap(const FString& English, float Size, float Width) const
{
	const FString Text = Tongue::Tr(English);
	const uint64 Key = CityHash64WithSeed(reinterpret_cast<const char*>(*Text), Text.Len() * sizeof(TCHAR), uint64(Size * S * 16) << 32 | uint32(Width * 4));
	if (const TArray<FString>* Known = Broken.Find(Key))
	{
		return *Known;
	}
	TArray<FString> Out, Parts;
	Text.ParseIntoArray(Parts, TEXT("\n"));
	const float Gap = Measure(TEXT("\uAC00 \uAC00"), Size).X - Measure(TEXT("\uAC00\uAC00"), Size).X;
	for (const FString& Part : Parts)
	{
		TArray<FString> Bits;
		Part.ParseIntoArray(Bits, TEXT(" "));
		const int32 N = Bits.Num();
		const FString Whole = FString::Join(Bits, TEXT(" "));
		const float Full = Measure(Whole, Size).X;
		if (N < 2 || Full <= Width)
		{
			if (N) { Out.Add(Whole); }
			continue;
		}
		TArray<float> Up, Cost; // Where each word starts, and what it costs to break after it
		Up.Add(0);
		for (int32 i = 0; i < N; ++i)
		{
			Up.Add(Up[i] + Measure(Bits[i], Size).X + Gap);
			Cost.Add(i < N - 1 ? BreakCost(Bits[i], Bits[i + 1]) : 0);
		}
		auto Span = [&](int32 i, int32 j) { return Up[j] - Up[i] - Gap; };
		int32 Few = 1;
		for (int32 i = 0, j = 1; j <= N; ++j)
		{
			if (Span(i, j) > Width && j - 1 > i) { ++Few; i = j - 1; }
		}
		// The best way to fill the fewest lines, or one more if that reads better
		float Best = 1e9f;
		TArray<int32> Cuts;
		for (int32 K = Few; K <= FMath::Min(Few + 1, N); ++K)
		{
			const float Ideal = FMath::Min(Width * .98f, Full / K);
			TArray<float> Sum;
			TArray<int32> From;
			Sum.Init(1e9f, (K + 1) * (N + 1));
			From.Init(0, Sum.Num());
			Sum[0] = 0;
			for (int32 L = 1; L <= K; ++L)
			{
				for (int32 j = L; j <= N; ++j)
				{
					for (int32 i = L - 1; i < j; ++i)
					{
						const float Long = Span(i, j), Off = (Long - Ideal) / Ideal, Before = Sum[(L - 1) * (N + 1) + i];
						if (Before >= 1e9f || (Long > Width && j - i > 1)) { continue; }
						const float Now = Before + Off * Off * 70 + Cost[j - 1] + (j == N && j - i == 1 && i > 0 && Cost[i - 1] > 0 ? 90 : 0); // No leftover word at the end
						if (Now < Sum[L * (N + 1) + j])
						{
							Sum[L * (N + 1) + j] = Now;
							From[L * (N + 1) + j] = i;
						}
					}
				}
			}
			if (Sum.Last() + K * 30 < Best)
			{
				Best = Sum.Last() + K * 30;
				Cuts.Reset();
				for (int32 L = K, j = N; L > 0; --L) { Cuts.Insert(j, 0); j = From[L * (N + 1) + j]; }
			}
		}
		for (int32 L = 0, i = 0; L < Cuts.Num(); i = Cuts[L++])
		{
			Out.Add(FString::Join(MakeArrayView(Bits).Slice(i, Cuts[L] - i), TEXT(" ")));
		}
	}
	if (Broken.Num() > 800) // Goals with a counter make a new text now and then
	{
		Broken.Reset();
	}
	return Broken.Add(Key, Out);
}

/** Text over several lines. Returns how many. */
int32 ANLHud::Block(const FString& T, float X, float Y, float Size, float Width, FLinearColor C, EAlign A, bool bShadow, float Lead)
{
	const TArray<FString> R = Wrap(T, Size, Width);
	for (int32 i = 0; i < R.Num(); ++i)
	{
		Words(R[i], X, Y + i * Size * Lead, Size, C, A, false, bShadow);
	}
	return R.Num();
}

float ANLHud::KeyCap(const FString& English, float X, float Y, float Size, bool bDraw)
{
	const FString Name = Tongue::Tr(English);
	const bool bLeft = Name == Tongue::Tr(TEXT("Left click")), bRight = Name == Tongue::Tr(TEXT("Right click"));
	const float High = Size * 1.42f, Text = Size * .82f, Top = Y + Size * .60f - High / 2;
	if (bLeft || bRight)
	{
		if (bDraw) { Icon(bLeft ? EIcon::ClickLeft : EIcon::ClickRight, X + High * .42f, Y + Size * .60f, High * 1.08f, Cream); }
		return High * .84f;
	}
	const float Wide = FMath::Max(High, Measure(Name, Text).X + Size * .72f);
	if (bDraw)
	{
		Round(X, Top + 3, Wide, High, Size * .36f, Dim(Of(0xB99C78), .95f)); // The side of the key
		Round(X, Top, Wide, High, Size * .36f, Cream);
		Words(Name, X + Wide / 2, Y + Size * .60f - Text * .62f, Text, Script, EAlign::Centre, false, false);
	}
	return Wide;
}

float ANLHud::Keyed(const FString& English, float X, float Y, float Size, FLinearColor C, EAlign A, bool bShadow, bool bDraw)
{
	if (A != EAlign::Left)
	{
		const float Wide = Keyed(English, 0, 0, Size, C, EAlign::Left, false, false);
		X -= A == EAlign::Centre ? Wide / 2 : Wide;
	}
	// Two spaces set a key apart from the words, in both languages
	TArray<FString> Parts;
	Tongue::Tr(English).ParseIntoArray(Parts, TEXT("  "));
	const float From = X;
	for (FString& P : Parts)
	{
		P.TrimStartAndEndInline();
		if (P.IsEmpty())
		{
			continue;
		}
		X += X > From ? Size * .45f : 0;
		X += Caps.Contains(P) ? KeyCap(P, X, Y, Size, bDraw) : bDraw ? Words(P, X, Y, Size, C, EAlign::Left, false, bShadow) : Measure(P, Size).X;
	}
	return X - From;
}

float ANLHud::Hints(const TArray<FKeyHint>& L, float X, float Y, EAlign A, float Size)
{
	float Wide = 0;
	for (const FKeyHint& Q : L) { Wide += KeyCap(Q.Key, 0, 0, Size, false) + Size * .5f + Measure(Q.What, Size).X + Size * 1.5f; }
	Wide -= Size * 1.5f;
	X -= A == EAlign::Centre ? Wide / 2 : A == EAlign::Right ? Wide : 0;
	for (const FKeyHint& Q : L)
	{
		X += KeyCap(Q.Key, X, Y, Size) + Size * .5f;
		X += Words(Q.What, X, Y, Size, Dim(Cream, .85f)) + Size * 1.5f;
	}
	return Wide;
}

// ------------------------------------------------------------- shapes

void ANLHud::Panel(float X, float Y, float PW, float PH, FLinearColor C)
{
	C.A *= Alpha;
	FCanvasTileItem Item((FVector2D(X, Y) + Shift) * S, FVector2D(PW, PH) * S, C);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ANLHud::Cell(EIcon I, float X, float Y, float CW, float CH, FLinearColor C, FVector2D From, FVector2D To)
{
	C.A *= Alpha;
	if (!Shapes || C.A < .004f)
	{
		return;
	}
	constexpr float K = 1 / 8.f;
	const FVector2D At((int32(I) % 8) * K, (int32(I) / 8) * K);
	if (I == EIcon::Glow) // It fills its cell, so stay clear of the pictures next to it
	{
		for (FVector2D* V : { &From, &To }) { *V = FVector2D(FMath::Clamp(V->X, .03, .97), FMath::Clamp(V->Y, .03, .97)); }
	}
	FCanvasTileItem Item((FVector2D(X, Y) + Shift) * S, Shapes->GetResource(), FVector2D(CW, CH) * S, At + From * K, At + To * K, C);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ANLHud::Icon(EIcon I, float X, float Y, float Size, FLinearColor C)
{
	if (I != EIcon::None)
	{
		Cell(I, X - Size / 2, Y - Size / 2, Size, Size, C);
	}
}

/** Cuts a round cell into nine, so that it stretches to any size and its corners stay round. */
void ANLHud::Nine(EIcon I, float X, float Y, float NW, float NH, float R, FLinearColor C)
{
	if (NW <= 0 || NH <= 0)
	{
		return;
	}
	R = FMath::Min3(R, NW / 2, NH / 2);
	const float Out = I == EIcon::Glow ? 0 : R * 4 / 60; // The shapes stop a little short of their cells
	float XS[] = { X - Out, X + R, X + NW - R, X + NW + Out }, YS[] = { Y - Out, Y + R, Y + NH - R, Y + NH + Out };
	const float U[] = { 0, .5f, .5f, 1 };
	for (float& V : XS) { V = FMath::RoundToFloat((V + Shift.X) * S) / S - Shift.X; } // On whole pixels, or a thin line shows between the pieces
	for (float& V : YS) { V = FMath::RoundToFloat((V + Shift.Y) * S) / S - Shift.Y; }
	for (int32 i = 0; i < 3; ++i)
	{
		for (int32 j = 0; j < 3; ++j)
		{
			if (XS[i + 1] - XS[i] > .01f && YS[j + 1] - YS[j] > .01f)
			{
				Cell(I, XS[i], YS[j], XS[i + 1] - XS[i], YS[j + 1] - YS[j], C, FVector2D(U[i], U[j]), FVector2D(U[i + 1], U[j + 1]));
			}
		}
	}
}

void ANLHud::Shade(float X, float Y, float SW, float SH, float Soft, float A)
{
	Nine(EIcon::Glow, X - Soft / 2, Y - Soft / 2, SW + Soft, SH + Soft, Soft, Dim(Deep, A));
}

void ANLHud::Glass(float X, float Y, float GW, float GH, float R, float A)
{
	Shade(X, Y + 8, GW, GH, 44, A * .45f);
	Round(X, Y, GW, GH, R, Dim(Ink, A));
	Outline(X, Y, GW, GH, R, Dim(Cream, .10f * A));
}

void ANLHud::Sheet(float X, float Y, float SW, float SH, float R, FLinearColor C)
{
	Shade(X, Y + 12, SW, SH, 64, .60f);
	Round(X, Y, SW, SH, R, C);
	Outline(X + 6, Y + 6, SW - 12, SH - 12, R - 5, Dim(Of(0xC9A77A), .35f));
}

void ANLHud::Bar(float X, float Y, float BW, float BH, float Part, FLinearColor C, FLinearColor Back)
{
	Round(X, Y, BW, BH, BH / 2, Back);
	Part = FMath::Clamp(Part, 0.f, 1.f);
	if (Part > .005f)
	{
		Round(X, Y, FMath::Max(BH, BW * Part), BH, BH / 2, C);
	}
}

void ANLHud::Disc(float X, float Y, float R, FLinearColor C)
{
	const float Q = R * 64 / 60;
	Cell(EIcon::Disc, X - Q, Y - Q, Q * 2, Q * 2, C);
}

/** Part of a ring, clockwise from the top, with soft edges. */
void ANLHud::Arc(float X, float Y, float R, float Thick, float From, float To, FLinearColor C)
{
	C.A *= Alpha;
	if (To - From < .5f || C.A < .004f)
	{
		return;
	}
	const int32 N = FMath::Max(2, FMath::CeilToInt((To - From) / 6));
	const float Soft = 1.1f / S, Rings[] = { R - Thick / 2 - Soft, R - Thick / 2, R + Thick / 2, R + Thick / 2 + Soft };
	const FLinearColor None = Dim(C, 0), Fade[] = { None, C, C, None };
	auto P = [&](int32 i, int32 k)
	{
		const float A = FMath::DegreesToRadians(From + (To - From) * i / N);
		return (FVector2D(X + FMath::Sin(A) * Rings[k], Y - FMath::Cos(A) * Rings[k]) + Shift) * S;
	};
	TArray<FCanvasUVTri> Tris;
	for (int32 i = 0; i < N; ++i)
	{
		for (int32 k = 0; k < 3; ++k)
		{
			FCanvasUVTri T;
			T.V0_Pos = P(i, k); T.V1_Pos = P(i + 1, k); T.V2_Pos = P(i + 1, k + 1);
			T.V0_Color = T.V1_Color = Fade[k]; T.V2_Color = Fade[k + 1];
			Tris.Add(T);
			T.V1_Pos = P(i + 1, k + 1); T.V2_Pos = P(i, k + 1);
			T.V1_Color = T.V2_Color = Fade[k + 1];
			Tris.Add(T);
		}
	}
	FCanvasTriangleItem Item(Tris, GWhiteTexture);
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ANLHud::Porthole(UTexture2D* T, float X, float Y, float R, FVector2D Uv, FVector2D Reach, FLinearColor C)
{
	if (!T || !T->GetResource())
	{
		return;
	}
	C.A *= Alpha;
	constexpr int32 N = 48;
	auto Way = [](int32 i) { return FVector2D(FMath::Sin(i * UE_TWO_PI / N), -FMath::Cos(i * UE_TWO_PI / N)); };
	TArray<FCanvasUVTri> Tris;
	for (int32 i = 0; i < N; ++i)
	{
		FCanvasUVTri Q;
		Q.V0_Pos = (FVector2D(X, Y) + Shift) * S; Q.V1_Pos = (FVector2D(X, Y) + Shift + Way(i) * R) * S; Q.V2_Pos = (FVector2D(X, Y) + Shift + Way(i + 1) * R) * S;
		Q.V0_UV = Uv; Q.V1_UV = Uv + Way(i) * Reach; Q.V2_UV = Uv + Way(i + 1) * Reach;
		Q.V0_Color = Q.V1_Color = Q.V2_Color = C;
		Tris.Add(Q);
	}
	FCanvasTriangleItem Item(Tris, T->GetResource());
	Item.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Item);
}

void ANLHud::Picture(UTexture2D* T, float X, float Y, float PW, float PH, FLinearColor C)
{
	if (T && T->GetResource())
	{
		C.A *= Alpha;
		FCanvasTileItem Item((FVector2D(X, Y) + Shift) * S, T->GetResource(), FVector2D(PW, PH) * S, C);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
}

FLinearColor ANLHud::ColourOf(const FString& Name)
{
	if (Name == "Munji" || Name == "Mochi" || Name == "Mabel") { return Pink; }
	if (Name == "Leo" || Name == "Bit" || Name == "Tuna") { return Teal; }
	if (Name == "Matcha" || Name == "Barley") { return Of(0x7DAA4F); }
	if (Name == "Latte" || Name == "Potato" || Name == "Sundae") { return Of(0xB98757); }
	if (Name == "Barks" || Name == "Knuckles") { return Of(0x8A3B4B); }
	if (Name == "Olive" || Name == "Shadow") { return Of(0x8F74BF); }
	if (Name == "Tofu" || Name == "Beanie" || Name == "Miso") { return Of(0x5C8FC4); }
	return Name == "Hotteok" || Name == "Wrench" || Name == "Rocco" ? Of(0xE08A3C) : Coral;
}

void ANLHud::Avatar(const FString& Name, float X, float Y, float R)
{
	TObjectPtr<UTexture2D>* Face = Faces.Find(Name);
	if (!Face)
	{
		const FString File = TEXT("Faces") / Name + TEXT(".png");
		Face = &Faces.Add(Name, FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Data") / File) ? Load(File) : nullptr);
	}
	const FLinearColor C = ColourOf(Name);
	Cell(EIcon::Glow, X - R * 1.5f, Y - R * 1.35f, R * 3, R * 3, Dim(Deep, .55f));
	Disc(X, Y, R, C);
	if (*Face)
	{
		Porthole(*Face, X, Y, R * .94f, FVector2D(.5f, .5f), FVector2D(.5f, .5f), White);
	}
	else
	{
		Icon(EIcon::Paw, X, Y, R * 1.2f, Dim(Cream, .9f));
	}
	Cell(EIcon::Ring, X - R * 1.12f, Y - R * 1.12f, R * 2.24f, R * 2.24f, C);
	Arc(X, Y, R * 1.05f, 2.5f, 0, 360, Dim(Cream, .9f));
}

float ANLHud::Show(FShow& F, bool bNow, float Stay)
{
	F.Hold = bNow ? Stay : F.Hold - Dt;
	F.A = FMath::FInterpTo(F.A, F.Hold > 0 ? 1.f : 0.f, Dt, F.Hold > 0 ? 14.f : 5.f);
	return F.A;
}

// ------------------------------------------------------------- the map

/** The town on a card, with the bus stops that have been found. The one picked in the list stands out. */
void ANLHud::DrawStopMap(float X, float Y, float MW)
{
	const FVector2D Whole(ChartW * ChartScale, ChartH * ChartScale);
	// Only the streets and a strip of sea: the stops are nowhere else
	const FVector2D Half(ATown::BlockX * 2.5f + ATown::HalfRoad + 900, ATown::BlockY * 2 + ATown::HalfRoad + 900), From = -Half, Part(Half.X * 2, Half.Y * 2 + 4200);
	const float In = FMath::SmoothStep(0.f, 1.f, Age * 3.5f - .3f), Scale = FMath::Min((MW - 48) / Part.X, 700 / Part.Y), MX = X + (MW - Part.X * Scale) / 2;
	Alpha = In;
	Shift.X = 40 * (1 - In);
	Sheet(MX - 24, Y, Part.X * Scale + 48, Part.Y * Scale + 48, 34);
	if (Chart && Chart->GetResource())
	{
		const FVector2D Uv = (From - ChartFrom) / Whole;
		FCanvasTileItem Item((FVector2D(MX, Y + 24) + Shift) * S, Chart->GetResource(), Part * Scale * S, Uv, Uv + Part / Whole, FLinearColor(1, 1, 1, Alpha));
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	const float Beat = 1 + .10f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5);
	for (const bool bTop : { false, true })
	{
		for (int32 i = 0; i < Game->BusStops.Num(); ++i)
		{
			const bool bPicked = i == Game->Pick, bHere = i == Game->StopAt;
			if (bPicked != bTop || !Game->Save->Stops.Contains(Game->BusStops[i].Name)) { continue; }
			const FVector2D Q = FVector2D(MX, Y + 24) + (FVector2D(Game->BusStops[i].At) - From) * Scale;
			const float Size = bPicked ? 24 * Beat : 17;
			Disc(Q.X, Q.Y + 2, Size + 3, Dim(Deep, .45f));
			Disc(Q.X, Q.Y, Size + 2.5f, Cream);
			Disc(Q.X, Q.Y, Size, bPicked ? Coral : bHere ? Gold : Teal);
			Icon(bHere ? EIcon::Paw : EIcon::Car, Q.X, Q.Y, Size * 1.45f, Cream);
			if (bPicked)
			{
				const float Wide = Measure(Game->BusStops[i].Name, 25, true).X + 36;
				Shade(Q.X - Wide / 2, Q.Y - 75, Wide, 40, 20, .40f);
				Round(Q.X - Wide / 2, Q.Y - 80, Wide, 40, 20, Paper);
				Words(Game->BusStops[i].Name, Q.X, Q.Y - 75, 25, Script, EAlign::Centre, true, false);
			}
		}
	}
	Alpha = 1;
	Shift.X = 0;
}

void ANLHud::DrawMap(float X, float Y, float MW, float MH, FVector2D Centre, float Scale, bool bBig)
{
	// World X runs right and world Y runs down, so north is the top of the page
	const FVector2D Middle(X + MW / 2, Y + MH / 2);
	const FBox2D Frame(FVector2D(X, Y), FVector2D(X + MW, Y + MH));
	const float R = MW / 2;
	auto At = [&](FVector2D P) { return Middle + (P - Centre) * Scale; };
	const FVector2D Whole(ChartW * ChartScale, ChartH * ChartScale);
	const FLinearColor Light = FMath::Lerp(White, Of(0x9DA3CC), Game->City->Night() * (bBig ? .35f : .8f));
	if (bBig)
	{
		const FVector2D A = At(ChartFrom), B = At(ChartFrom + Whole);
		Panel(X, Y, MW, MH, Of(0xD9D6A2) * Light);
		// The beach and the sea run on past the edges of the picture
		for (const auto& [From, Colour] : { TPair<float, uint32>(400, 0xF6DFA6), TPair<float, uint32>(2900, 0x3E8F9C) })
		{
			const float Top = At(FVector2D(0, ATown::BlockY * 2 + ATown::HalfRoad + From)).Y;
			Panel(X, Top, MW, FMath::Max(0.f, Y + MH - Top), Of(Colour) * Light);
		}
		Picture(Chart, A.X, A.Y, B.X - A.X, B.Y - A.Y, Light);
	}
	else
	{
		Cell(EIcon::Glow, Middle.X - R * 1.5f, Middle.Y - R * 1.4f, R * 3, R * 3, Dim(Deep, .6f));
		Disc(Middle.X, Middle.Y, R, Of(0x3E8F9C) * Light);
		Porthole(Chart, Middle.X, Middle.Y, R - 1, (Centre - ChartFrom) / Whole, FVector2D(R / Scale) / Whole, Dim(Light, .94f));
	}
	// The small map is round, so whatever is too far away waits at the rim
	auto Pin = [&](FVector P, FLinearColor C, float Size, EIcon I, bool bEdge)
	{
		FVector2D Q = At(FVector2D(P));
		const bool bOut = bBig ? !Frame.ExpandBy(-Size).IsInside(Q) : FVector2D::Distance(Q, Middle) > R - Size;
		if (bOut && !bEdge)
		{
			return;
		}
		if (bOut)
		{
			Q = bBig ? FVector2D(FMath::Clamp(Q.X, X + Size, X + MW - Size), FMath::Clamp(Q.Y, Y + Size, Y + MH - Size)) : Middle + (Q - Middle).GetSafeNormal() * (R - 4);
		}
		Disc(Q.X, Q.Y + 2, Size + 3, Dim(Deep, .45f));
		Disc(Q.X, Q.Y, Size + 2.5f, Cream);
		Disc(Q.X, Q.Y, Size, C);
		Icon(I, Q.X, Q.Y, Size * 1.45f, Cream);
	};
	const ATown* Town = Game->Town;
	if (Town->Paws() > 0 && Town->IsHidden())
	{
		const FVector2D Q = At(FVector2D(Town->SeenAt));
		const float Wide = FMath::Min(3200 * Scale, MW * .35f);
		if (bBig || FVector2D::Distance(Q, Middle) < R - Wide)
		{
			Disc(Q.X, Q.Y, Wide, Of(0x3B62C9, .30f));
		}
	}
	for (const FSpot& Q : Game->Spots)
	{
		if (!Q.Letter.IsEmpty() && Q.Shown())
		{
			Pin(Q.At, Q.Colour, bBig ? 17 : 9, Q.Icon, false);
		}
	}
	if (bBig)
	{
		for (const auto& B : Game->BusStops) { if (Game->Save->Stops.Contains(B.Name)) { Pin(B.At, Of(0x2FB5A4), 11, EIcon::Car, false); } }
	}
	for (const ACar* C : Town->Cars)
	{
		if (IsValid(C) && C->bCop)
		{
			Pin(C->GetActorLocation(), Of(0x3B62C9), bBig ? 14 : 8, EIcon::Car, true);
		}
	}
	if (const ACar* Mine = Game->Story->OwnCar(); Mine && Mine != Game->Cat->Car && !Mine->IsWreck())
	{
		Pin(Mine->GetActorLocation(), Teal, bBig ? 16 : 9, EIcon::Car, true); // Nobody should have to look for their own car
	}
	for (const AFolk* F : Town->Folk)
	{
		if (IsValid(F) && !F->IsDown() && (F->Side == ESide::Police || F->Mind == EMind::Fight || (F->Side == ESide::Guard && F->bKeep)))
		{
			Pin(F->GetActorLocation(), F->Side == ESide::Police ? Of(0x3B62C9) : Coral, 5, EIcon::None, false);
		}
	}
	FVector Goal;
	const float Beat = 1 + .10f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5);
	if (Game->InRun())
	{
		Pin(Game->RunGates[Game->RunAt], Gold, (bBig ? 18 : 11) * Beat, EIcon::Flag, true);
	}
	else if (Game->Story->Target(Goal))
	{
		Pin(Goal, Gold, (bBig ? 18 : 11) * Beat, EIcon::Star, true);
	}
	else if (!Game->Story->InMission())
	{
		for (const FQuest& Q : Game->Story->Quests)
		{
			const AFolk* F = Game->Story->QuestOpen(&Q - Game->Story->Quests.GetData()) ? Game->Story->Cast(Q.M.Giver) : nullptr;
			if (F && !F->IsHidden())
			{
				Pin(F->GetActorLocation(), Pink, bBig ? 17 : 9, EIcon::Question, Q.Id == Game->Save->Tracked);
			}
		}
		if (Game->Story->NextStart(Goal))
		{
			Pin(Goal, Teal, (bBig ? 18 : 11) * Beat, EIcon::Exclaim, true);
		}
	}
	if (!Town->Help.IsZero())
	{
		Pin(Town->Help, Of(0xE08A3C), (bBig ? 18 : 11) * Beat, EIcon::Wrench, true);
	}
	// The player, as an arrow
	const FVector2D Me = At(FVector2D(Game->Cat->Spot()));
	const float Yaw = FMath::DegreesToRadians(Game->Cat->Car ? Game->Cat->Car->GetActorRotation().Yaw : Game->Cat->GetActorRotation().Yaw);
	const FVector2D F(FMath::Cos(Yaw), FMath::Sin(Yaw)), Side(-F.Y, F.X);
	for (const bool bEdge : { true, false })
	{
		const float Size = (bEdge ? 20 : 14) * (bBig ? 1.4f : 1);
		TArray<FCanvasUVTri> Tris;
		for (const float K : { -1.f, 1.f })
		{
			FCanvasUVTri T;
			T.V0_Pos = (Me + F * Size * .95f + Shift) * S; T.V1_Pos = (Me - F * Size * .72f + Side * K * Size * .72f + Shift) * S; T.V2_Pos = (Me - F * Size * .34f + Shift) * S;
			T.V0_Color = T.V1_Color = T.V2_Color = Dim(bEdge ? Cream : Coral, Alpha);
			Tris.Add(T);
		}
		FCanvasTriangleItem Item(Tris, GWhiteTexture);
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
	}
	if (!bBig)
	{
		Arc(Middle.X, Middle.Y, R, 5, 0, 360, Cream);
		Arc(Middle.X, Middle.Y, R + 4, 3, 0, 360, Dim(Ink, .7f));
	}
}
