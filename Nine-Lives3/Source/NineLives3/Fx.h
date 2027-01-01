#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "Fx.generated.h"

class AAnimal;
class UCanvas;
class UPoseableMeshComponent;

/**
 * The drawn side of a fight, like the ink on top of an animated film: claw trails, brush lettering, focus lines, stars where
 * a blow lands, and the ghosts a dodge leaves behind. Everything here ages in real time, so slow motion does not stretch it.
 */
UCLASS()
class UFx : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UFx* Get(const UObject* World);
	static TWeakObjectPtr<UFx> Live; // The one in the running game
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UFx, STATGROUP_Tickables); }
	void Draw(UCanvas* Canvas, float S);

	/** Brush lettering at a point in the world. Big words get a stroke of paint behind them. */
	void Word(const TCHAR* English, FVector At, float Size, FLinearColor Colour, float Life = .8f, bool bBrush = false);
	/** Three claw marks swept through the air by a paw: across and down, or up with bUp. They land just before Seconds is over. */
	void Slash(AAnimal* Who, FName Paw, float Seconds, FLinearColor Colour, float Width = 1, bool bUp = false);
	/** Where a blow lands. */
	void Star(FVector At, float Size, FLinearColor Colour);
	/** Something on this animal catches the light: a blow is coming. bBig is one to get away from. */
	void Glint(AAnimal* Who, FName Bone, float Seconds, bool bBig);
	/** Lines from the edge of the picture that point at the action. */
	void Focus(FVector At, float Seconds, float Strength);
	/** One stark picture in black and white, for the last blow of a fight. */
	void Impact();
	/** 1 while the picture is stark. */
	float Stark() const { return ImpactLeft > 0 ? 1 : 0; }
	/** Coloured copies of the animal, left behind one after another. */
	void Ghosts(AAnimal* Who, int32 Count, float Every, FLinearColor A, FLinearColor B);
	/** Bright flashes ask here first. At most three in any second, and none for players who turned them off. bMust is for the one stark picture. */
	bool MayFlash(bool bMust = false);

private:
	struct FWord { FString Text; FVector At; float Size, Life, Age, Tilt; FLinearColor Colour; bool bBrush; int32 Seed; };
	struct FSlash { TWeakObjectPtr<AAnimal> Who; float Side, Begin, End, Clock, Age, Width; FLinearColor Colour; bool bUp; FTransform At; };
	struct FStar { FVector At; float Size, Age; FLinearColor Colour; int32 Seed; };
	struct FGlint { TWeakObjectPtr<AAnimal> Who; FName Bone; float Life, Age; bool bBig; };
	struct FGhost { TObjectPtr<UPoseableMeshComponent> Mesh; TObjectPtr<class UMaterialInstanceDynamic> Ink; float Left = 0; };
	void Leave(FLinearColor Colour);
	void Ribbon(const TArray<FVector2D>& Path, float Width, FLinearColor Colour, float Fade);
	void Needle(FVector2D Tip, FVector2D End, float Width, FLinearColor Colour);
	void Letters(const FWord& W, float S);

	TArray<FWord> Words;
	TArray<FSlash> Slashes;
	TArray<FStar> Stars;
	TArray<FGlint> Glints;
	TArray<FGhost> Pool;
	UPROPERTY() TObjectPtr<AActor> Holder;
	UPROPERTY() TArray<TObjectPtr<UObject>> Kept; // The ghosts' parts, for the garbage collector
	UPROPERTY() TObjectPtr<class UFont> Carrier;
	TSharedPtr<const struct FCompositeFont> Face;
	TArray<FCanvasUVTri> Tris;
	void Flush(UCanvas* Canvas);
	UCanvas* Paper = nullptr;

	TWeakObjectPtr<AAnimal> Haunted;
	FLinearColor GhostA, GhostB;
	int32 GhostsLeft = 0;
	float GhostEvery = .05f, GhostWait = 0;
	FVector FocusAt = FVector::ZeroVector;
	float FocusLeft = 0, FocusLife = 1, FocusPower = 0, ImpactLeft = 0;
	double LastFlash = -10;
};

namespace Fx
{
	/** Called by the heads-up display before anything else, so that the effects stay behind it. S is pixels for each unit of a picture 1080 high. */
	void Draw(UCanvas* Canvas, float S);
}
