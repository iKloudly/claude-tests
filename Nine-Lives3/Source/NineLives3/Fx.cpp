#include "Fx.h"

#include "Animal.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/FontMeasure.h"
#include "Fonts/SlateFontInfo.h"
#include "Framework/Application/SlateApplication.h"
#include "Look.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "NLGame.h"
#include "Rendering/SlateRenderer.h"
#include "Tongue.h"

UFx* UFx::Get(const UObject* World)
{
	const UWorld* W = World ? World->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UFx>() : nullptr;
}

TWeakObjectPtr<UFx> UFx::Live;

void Fx::Draw(UCanvas* Canvas, float S)
{
	if (UFx* F = UFx::Live.Get(); F && Canvas && Canvas->Canvas)
	{
		F->Draw(Canvas, S);
	}
}

bool UFx::MayFlash(bool bMust)
{
	const ANLGame* Game = ANLGame::Get(this);
	const double Now = FApp::GetCurrentTime();
	if (!Game || !Game->Prefs || Game->Prefs->bCalm || (Now - LastFlash < .5 && !bMust))
	{
		return false;
	}
	LastFlash = Now;
	return true;
}

void UFx::Word(const TCHAR* English, FVector At, float Size, FLinearColor Colour, float Life, bool bBrush)
{
	const int32 Seed = FMath::Rand();
	Words.RemoveAll([&](const FWord& W) { return !W.bBrush && FVector::Dist(W.At, At) < 120; }); // One at a time in one place, or nobody can read any
	if (Words.Num() > 5)
	{
		Words.RemoveAt(0);
	}
	Words.Add({ Tongue::Tr(English), At, Size, Life, 0, FMath::FRandRange(4.f, 9.f) * (Seed & 1 ? 1 : -1), Colour, bBrush, Seed });
}

void UFx::Slash(AAnimal* Who, FName Paw, float Seconds, FLinearColor Colour, float Width, bool bUp)
{
	Slashes.Add({ Who, Paw == "fpaw_l" ? -1.f : 1.f, FMath::Max(0.f, Seconds - .17f), FMath::Max(.08f, Seconds - .05f), 0, 0, Width, Colour, bUp, Who->GetActorTransform() });
}

void UFx::Star(FVector At, float Size, FLinearColor Colour)
{
	Stars.Add({ At, Size, 0, Colour, FMath::Rand() });
}

void UFx::Glint(AAnimal* Who, FName Bone, float Seconds, bool bBig)
{
	Glints.Add({ Who, Bone, Seconds, 0, bBig });
}

void UFx::Focus(FVector At, float Seconds, float Strength)
{
	FocusAt = At;
	FocusLeft = FocusLife = Seconds;
	FocusPower = Strength;
}

void UFx::Impact()
{
	ImpactLeft = MayFlash(true) ? .085f : 0;
}

void UFx::Ghosts(AAnimal* Who, int32 Count, float Every, FLinearColor A, FLinearColor B)
{
	Haunted = Who;
	GhostsLeft = Count;
	GhostEvery = Every;
	GhostWait = 0;
	GhostA = A;
	GhostB = B;
}

void UFx::Leave(FLinearColor Colour)
{
	USkeletalMeshComponent* From = Haunted->GetMesh();
	if (!Holder)
	{
		Holder = GetWorld()->SpawnActor<AActor>();
	}
	FGhost* G = Pool.FindByPredicate([](const FGhost& X) { return X.Left <= 0; });
	if (!G)
	{
		if (Pool.Num() >= 5)
		{
			return;
		}
		UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Animals/Materials/M_Ghost.M_Ghost"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Base)
		{
			return;
		}
		G = &Pool.AddDefaulted_GetRef();
		G->Ink = UMaterialInstanceDynamic::Create(Base, this);
		G->Mesh = NewObject<UPoseableMeshComponent>(Holder);
		G->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		G->Mesh->SetCastShadow(false);
		G->Mesh->RegisterComponent();
		Kept.Add(G->Ink);
		Kept.Add(G->Mesh);
	}
	USkeletalMesh* Body = From->GetSkeletalMeshAsset();
	UPoseableMeshComponent* M = G->Mesh;
	M->SetSkinnedAssetAndUpdate(Body);
	const TArray<FName> Slots = M->GetMaterialSlotNames();
	M->SetForcedLOD(FMath::Min(3, Body->GetLODNum())); // The version with the least fur
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		M->SetMaterial(i, G->Ink);
		if (Slots[i] == "Shell")
		{
			for (int32 Lod = 0; Lod < Body->GetLODNum(); ++Lod) { M->ShowMaterialSection(i, i, false, Lod); }
		}
	}
	M->SetWorldTransform(From->GetComponentTransform());
	M->CopyPoseFromSkeletalComponent(From);
	M->SetVisibility(true);
	G->Ink->SetVectorParameterValue("Color", Colour);
	G->Ink->SetScalarParameterValue("Fade", .9f);
	G->Left = .38f;
}

void UFx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Live = this;
	const float Real = FMath::Min(FApp::GetDeltaTime(), .1);
	FocusLeft -= Real;
	ImpactLeft -= Real;
	for (FWord& W : Words) { W.Age += Real; }
	Words.RemoveAll([](const FWord& W) { return W.Age > W.Life; });
	for (FStar& X : Stars) { X.Age += Real; }
	Stars.RemoveAll([](const FStar& X) { return X.Age > .2f; });
	for (FGlint& X : Glints) { X.Age += DeltaSeconds; } // Tied to the blow, so this one does follow slow motion
	Glints.RemoveAll([](const FGlint& X) { return X.Age > X.Life || !X.Who.IsValid(); });
	for (FSlash& X : Slashes)
	{
		const AAnimal* A = X.Who.Get();
		if (X.Clock < X.End && A) { X.At = A->GetActorTransform(); }
		X.Clock += DeltaSeconds;
		X.Age += X.Clock < X.End ? 0 : Real;
	}
	Slashes.RemoveAll([](const FSlash& X) { return X.Age > .22f || !X.Who.IsValid(); });
	if (GhostsLeft > 0 && (GhostWait -= Real) <= 0 && Haunted.IsValid())
	{
		Leave(GhostsLeft & 1 ? GhostA : GhostB);
		--GhostsLeft;
		GhostWait = GhostEvery;
	}
	for (FGhost& G : Pool)
	{
		if (G.Left > 0)
		{
			G.Left -= Real;
			G.Ink->SetScalarParameterValue("Fade", FMath::Max(0.f, G.Left / .38f) * .9f);
			if (G.Left <= 0) { G.Mesh->SetVisibility(false); }
		}
	}
}

// ------------------------------------------------------------- drawing

/** A triangle whose edges fade out, because the canvas has no smoothing of its own. */
void UFx::Needle(FVector2D Tip, FVector2D End, float Width, FLinearColor C)
{
	const FVector2D Side = (End - Tip).GetSafeNormal().GetRotated(90) * Width;
	FLinearColor Clear = C;
	Clear.A = 0;
	for (const float Q : { -1.f, 1.f })
	{
		FCanvasUVTri T;
		T.V0_Pos = Tip;
		T.V1_Pos = End;
		T.V2_Pos = End + Side * Q;
		T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
		T.V0_Color = T.V2_Color = Clear;
		T.V1_Color = C;
		Tris.Add(T);
	}
}

/** A stroke that starts as a point, swells and ends as a point. */
void UFx::Ribbon(const TArray<FVector2D>& Path, float Width, FLinearColor C, float Fade)
{
	const int32 N = Path.Num();
	auto Quad = [this](FVector2D A, FVector2D B, FVector2D D, FVector2D E, FLinearColor CA, FLinearColor CB, FLinearColor CD, FLinearColor CE)
	{
		FCanvasUVTri T;
		T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
		T.V0_Pos = A; T.V1_Pos = B; T.V2_Pos = D;
		T.V0_Color = CA; T.V1_Color = CB; T.V2_Color = CD;
		Tris.Add(T);
		T.V0_Pos = B; T.V1_Pos = E; T.V2_Pos = D;
		T.V0_Color = CB; T.V1_Color = CE; T.V2_Color = CD;
		Tris.Add(T);
	};
	auto Side = [&Path, N](int32 i) { return (Path[FMath::Min(i + 1, N - 1)] - Path[FMath::Max(i - 1, 0)]).GetSafeNormal().GetRotated(90); };
	for (int32 i = 0; i + 1 < N; ++i)
	{
		// Thin at the tail and thick towards the paw, which it leaves last
		auto Wide = [&](int32 k) { const float U = float(k) / (N - 1); return Width * FMath::Pow(U, .8f) * FMath::Min(1.f, (1 - U) * 5) + .6f; };
		auto Ink = [&](int32 k) { FLinearColor Q = C; Q.A *= Fade * FMath::Clamp(float(k) / (N - 1) * 1.6f - (1 - Fade) * .8f, 0.f, 1.f); return Q; };
		const FVector2D SA = Side(i), SB = Side(i + 1), A = Path[i], B = Path[i + 1];
		const float WA = Wide(i), WB = Wide(i + 1), Soft = 1.6f;
		const FLinearColor CA = Ink(i), CB = Ink(i + 1), XA(C.R, C.G, C.B, 0);
		Quad(A - SA * WA, B - SB * WB, A + SA * WA, B + SB * WB, CA, CB, CA, CB);
		Quad(A + SA * WA, B + SB * WB, A + SA * (WA + Soft), B + SB * (WB + Soft), CA, CB, XA, XA);
		Quad(A - SA * WA, B - SB * WB, A - SA * (WA + Soft), B - SB * (WB + Soft), CA, CB, XA, XA);
	}
}

void UFx::Flush(UCanvas* Canvas)
{
	if (Tris.Num())
	{
		FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, GWhiteTexture);
		Item.TriangleList = Tris;
		Item.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Item);
		Tris.Reset();
	}
}

/** Every letter leans, jumps and swells a little differently, as if painted by a cat in a hurry. */
void UFx::Letters(const FWord& W, float S)
{
	const FVector P = Paper->Project(W.At);
	if (P.Z <= 0)
	{
		return;
	}
	if (!Face)
	{
		Face = MakeShared<FStandaloneCompositeFont>("Regular", FPaths::ProjectContentDir() / TEXT("Data/Fonts/BagelFatOne-Regular.ttf"), EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		Carrier = NewObject<UFont>(this);
		Carrier->FontCacheType = EFontCacheType::Runtime;
	}
	FRandomStream R(W.Seed);
	const float Size = W.Size * S;
	const FSlateFontInfo Font(Face, FMath::Max(4.f, FMath::RoundToFloat(Size * .75f)));
	const TSharedRef<FSlateFontMeasure> Ruler = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	struct FLetter { FString C; float X, Wide, Swell, Drop, Turn; };
	TArray<FLetter, TInlineAllocator<24>> Line;
	float Wide = 0;
	for (int32 i = 0; i < W.Text.Len(); ++i)
	{
		const FString C = W.Text.Mid(i, 1);
		const float Swell = 1 + .16f * float(i) / FMath::Max(1, W.Text.Len() - 1) + R.FRandRange(-.05f, .05f), Step = Ruler->Measure(C, Font).X * Swell * .97f;
		Line.Add({ C, Wide, Step, Swell, float(R.FRandRange(-.05f, .05f)), float(R.FRandRange(-5.f, 5.f)) });
		Wide += Step;
	}
	const float High = Ruler->Measure(TEXT("A"), Font).Y;
	// Slams in too big, bounces once, and is gone before anybody reads it twice
	const float In = FMath::Clamp(W.Age / .10f, 0.f, 1.f), Back = FMath::Clamp((W.Age - .10f) / .12f, 0.f, 1.f);
	const float Grow = In < 1 ? FMath::Lerp(1.7f, .93f, In * In) : FMath::Lerp(.93f, 1.f, FMath::Sin(Back * HALF_PI));
	const float Alpha = FMath::Min(In * 1.4f, 1.f) * FMath::Clamp((W.Life - W.Age) / .16f, 0.f, 1.f);
	const float Edge = 22 * S;
	const FVector2D Mid(FMath::Clamp(float(P.X), Wide * .55f + Edge, Paper->SizeX - Wide * .55f - Edge), FMath::Clamp(float(P.Y) - W.Age * 22 * S, High * .8f + Edge, Paper->SizeY - High * .8f - Edge));
	auto Frame = [&](float Turn, float Scale, FVector2D At)
	{
		FMatrix Lean = FMatrix::Identity;
		Lean.M[1][0] = -.16f; // Italic
		return Lean * FScaleRotationTranslationMatrix(FVector(Scale), FRotator(0, Turn, 0), FVector(At, 0));
	};
	FCanvas* C = Paper->Canvas;
	const FMatrix Whole = Frame(W.Tilt, Grow, Mid);
	if (W.bBrush)
	{
		// One stroke of a dry brush: many bristles that start and stop where they like
		Flush(Paper);
		C->PushRelativeTransform(Whole);
		const float Sweep = FMath::Clamp(W.Age / .12f, 0.f, 1.f);
		for (int32 i = 0; i < 26; ++i)
		{
			const float V = (i / 25.f - .5f), Y = V * High * 1.02f + R.FRandRange(-2.f, 2.f) * S;
			const float From = -Wide * (.60f + R.FRandRange(-.05f, .07f) - V * V * .35f), To = Wide * (.62f + R.FRandRange(-.10f, .12f) - V * V * .35f);
			FLinearColor Ink = Hue::Dim(Hue::Ink, Alpha * R.FRandRange(.72f, .95f));
			TArray<FVector2D> Hair;
			for (int32 k = 0; k <= 6; ++k) { const float U = k / 6.f; Hair.Add(FVector2D(FMath::Lerp(To, From, U * Sweep + (1 - Sweep)), Y + FMath::Sin(U * PI) * -High * .07f)); }
			Ribbon(Hair, High * .034f, Ink, 1);
		}
		Flush(Paper);
		C->PopTransform();
	}
	C->PushRelativeTransform(Whole);
	// The outline is many copies on top of each other, so it has to fade faster than the letters
	const FLinearColor Dark = Hue::Dim(Hue::Ink, Alpha * Alpha * Alpha), Light = Hue::Dim(Hue::White, Alpha);
	const float Thick = FMath::Max(2.f, Size * .075f);
	auto Row = [&](FVector2D Off, FLinearColor Ink, float Ring)
	{
		for (const FLetter& L : Line)
		{
			C->PushRelativeTransform(Frame(L.Turn, L.Swell, FVector2D(L.X + L.Wide / 2 - Wide / 2, L.Drop * High) + Off));
			FCanvasTextItem Item(FVector2D(-L.Wide / L.Swell / 2, -High / 2), FText::FromString(L.C), Font, Ink);
			Item.Font = Carrier;
			Item.BlendMode = SE_BLEND_Translucent;
			const int32 N = Ring > 0 ? 14 : 1;
			for (int32 i = 0; i < N; ++i)
			{
				const float A = 2 * PI * i / N;
				Item.Draw(C, FVector2D(-L.Wide / L.Swell / 2 + FMath::Cos(A) * Ring, -High / 2 + FMath::Sin(A) * Ring));
			}
			C->PopTransform();
		}
	};
	if (Size > 40 * S) { Row(FVector2D::ZeroVector, W.bBrush ? Hue::Dim(W.Colour, Alpha * .9f) : Light, Thick * 1.9f); }
	Row(FVector2D(Thick * .5f, Thick * .7f), Dark, Thick);
	Row(FVector2D::ZeroVector, W.bBrush ? Light : Hue::Dim(W.Colour, Alpha), 0);
	C->PopTransform();
}

void UFx::Draw(UCanvas* Canvas, float S)
{
	Paper = Canvas;
	const ANLGame* Game = ANLGame::Get(this);
	const bool bCalm = Game && Game->Prefs && Game->Prefs->bCalm;
	const FVector2D Size(Canvas->SizeX, Canvas->SizeY);
	auto See = [Canvas](FVector At, FVector2D& Out) { const FVector P = Canvas->Project(At); Out = FVector2D(P); return P.Z > 0; };
	if (FocusLeft > 0)
	{
		FVector2D Mid;
		if (!See(FocusAt, Mid)) { Mid = Size / 2; }
		Mid = FVector2D(FMath::Clamp(Mid.X, Size.X * .3, Size.X * .7), FMath::Clamp(Mid.Y, Size.Y * .3, Size.Y * .7));
		// Drawn on twos at twelve pictures a second, like the real thing. A calm picture holds still
		FRandomStream R(bCalm ? 7 : int32(FApp::GetCurrentTime() * 12) * 7919);
		const float Fade = FMath::Min(1.f, FocusLeft / FMath::Min(.22f, FocusLife * .5f)) * FocusPower * (bCalm ? .5f : 1);
		const int32 N = bCalm ? 60 : 110;
		for (int32 i = 0; i < N; ++i)
		{
			const float A = 2 * PI * (i + R.FRandRange(-.4f, .4f)) / N;
			const FVector2D D(FMath::Cos(A), FMath::Sin(A) * .72f);
			const float In = Size.Y * R.FRandRange(.50f, .74f);
			Needle(Mid + D * In, Mid + D * Size.X * 1.1f, Size.X * R.FRandRange(.004f, .016f), Hue::Dim(Stark() > 0 || i % 2 == 0 ? Hue::Ink : Hue::White, Fade * R.FRandRange(.45f, .9f)));
		}
	}
	for (const FSlash& X : Slashes)
	{
		// Three claws, side by side, on an arc that bulges away from the animal. Two at once make a cross
		const float Done = FMath::Clamp((X.Clock - X.Begin) / (X.End - X.Begin), 0.f, 1.f), Fade = 1 - X.Age / .22f;
		if (Done < .05f) { continue; }
		for (int32 Claw = -1; Claw <= 1; ++Claw)
		{
			TArray<FVector2D> Line;
			for (int32 i = 0; i <= 16; ++i)
			{
				const float U = i / 16.f * Done, V = X.bUp ? 1 - U : U, Bulge = FMath::Sin(U * PI);
				const FVector P(60 + 40 * Bulge, X.Side * (70 - 140 * U + Claw * 5), 58 - 92 * V + 30 * Bulge + Claw * 11);
				FVector2D Q;
				if (See(X.At.TransformPosition(FVector(P.X, P.Y * X.Width, P.Z * X.Width)), Q)) { Line.Add(Q); }
			}
			if (Line.Num() < 2) { continue; }
			const float Wide = (Claw ? 5 : 8.5f) * X.Width * S;
			Ribbon(Line, Wide + 3 * S, Hue::Dim(Hue::Ink, .75f), Fade);
			Ribbon(Line, Wide + .8f * S, X.Colour, Fade);
			Ribbon(Line, Wide * .45f, Hue::White, Fade);
		}
	}
	for (const FStar& X : Stars)
	{
		FVector2D P;
		if (!See(X.At, P)) { continue; }
		FRandomStream R(X.Seed);
		const float T = X.Age / .2f, Grow = FMath::Sin(FMath::Min(1.f, T * 2.2f) * HALF_PI), Fade = FMath::Clamp((1 - T) * 2, 0.f, 1.f);
		const int32 N = 13;
		TArray<FVector2D> Rim;
		for (int32 i = 0; i < N * 2; ++i)
		{
			const float A = 2 * PI * i / (N * 2) + R.FRandRange(-.08f, .08f), Far = (i & 1 ? .36f : R.FRandRange(.75f, 1.25f)) * X.Size * S * Grow;
			Rim.Add(FVector2D(FMath::Cos(A), FMath::Sin(A)) * Far);
		}
		for (const TPair<float, FLinearColor>& Layer : { TPair<float, FLinearColor>(1.16f, Hue::Ink), TPair<float, FLinearColor>(1, X.Colour), TPair<float, FLinearColor>(.62f, Hue::White) })
		{
			for (int32 i = 0; i < Rim.Num(); ++i)
			{
				FCanvasUVTri Q;
				Q.V0_UV = Q.V1_UV = Q.V2_UV = FVector2D::ZeroVector;
				Q.V0_Pos = P;
				Q.V1_Pos = P + Rim[i] * Layer.Key;
				Q.V2_Pos = P + Rim[(i + 1) % Rim.Num()] * Layer.Key;
				Q.V0_Color = Q.V1_Color = Q.V2_Color = Hue::Dim(Layer.Value, Fade * (bCalm ? .6f : .95f));
				Tris.Add(Q);
			}
		}
	}
	for (const FGlint& X : Glints)
	{
		FVector2D P;
		if (!See(X.Who->GetMesh()->GetBoneLocation(X.Bone) + FVector(0, 0, 6), P)) { continue; }
		const float T = X.Age / X.Life, Shine = FMath::Sin(FMath::Clamp(T * 1.25f, 0.f, 1.f) * PI), Long = (X.bBig ? 74 : 46) * S * Shine;
		const FLinearColor Tone = X.bBig ? Hue::Of(0xFF4A36) : Hue::Gold;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D D = FVector2D(1, 0).GetRotated(90 * i + 14 + T * 40) * (i & 1 ? .6f : 1);
			for (const TPair<float, FLinearColor>& Layer : { TPair<float, FLinearColor>(1, Tone), TPair<float, FLinearColor>(.6f, Hue::White) })
			{
				Needle(P + D * Long * Layer.Key, P, 9 * S * Shine * Layer.Key, Hue::Dim(Layer.Value, .95f));
			}
		}
		if (X.bBig)
		{
			// A ring closes in. When it touches, it is time to be somewhere else
			TArray<FVector2D> Ring;
			const float Far = FMath::Lerp(150.f, 34.f, T) * S;
			for (int32 i = 0; i <= 40; ++i) { Ring.Add(P + FVector2D(Far, 0).GetRotated(i * 9)); }
			for (int32 i = 0; i < 40; ++i) { Ribbon({ Ring[i], (Ring[i] + Ring[i + 1]) / 2, Ring[i + 1] }, 3 * S, Hue::Dim(Tone, .85f), 1); }
		}
	}
	Flush(Canvas);
	for (const FWord& W : Words) { Letters(W, S); }
	Flush(Canvas);
	Paper = nullptr;
}
