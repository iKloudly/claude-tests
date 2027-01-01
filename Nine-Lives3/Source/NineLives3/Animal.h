#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "GameFramework/Character.h"
#include "Animal.generated.h"

class UAnimSequence;

/** One clip taking part in the current blend. */
USTRUCT()
struct FAnimalTrack
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UAnimSequence> Clip;
	FName Name;
	float Time = 0;
	float Rate = 1;
	float Weight = 0;
	bool bLoop = true;
};

/** What the body does on top of its moves. Points are in the space of the mesh. */
struct FAnimalRig
{
	float Tuck = 0; // 1 holds the tail upright, because there is something behind
	float Smear = 0, SmearSide = 1; // Stretches the paw that is striking
	// In a car
	bool bSeat = false, bWheel = false;
	FVector Hips = FVector::ZeroVector, Paws[4]; // Front left, front right, back left, back right
	float Tilt = 0, Lean = 0, Look = 0, Wind = 0, Clock = 0; // Degrees, and how fast the air goes by
};

struct FAnimalAnimProxy : public FAnimInstanceProxy
{
	FAnimalAnimProxy() = default;
	explicit FAnimalAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	struct FSample { const UAnimSequence* Clip; double Time; float Weight; };
	TArray<FSample, TInlineAllocator<6>> Samples;
	FAnimalRig Rig;

private:
	void Pose(FPoseContext& Output) const;
};

/** Plays the shared moves with cross-fades. There is no Animation Blueprint. */
UCLASS(Transient)
class UAnimalAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Fades to a move. Asking for the move already playing only changes its speed. */
	void Play(FName Move, float Fade = 0.12f, float Rate = 1, bool bRestart = false);
	bool IsPlaying(FName Move) const { return Tracks.Num() && Tracks.Last().Name == Move; }
	bool IsFinished() const;
	static float Length(FName Move);

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FAnimalAnimProxy(this); }

	UPROPERTY() TArray<FAnimalTrack> Tracks;
	FAnimalRig Rig;

private:
	float FadeTime = 0.12f;
};

/** Head, chest and hips, which all keep out of whatever is solid. */
struct FBall
{
	FVector At;
	float R;
};

/** Anything with paws. */
UCLASS()
class AAnimal : public ACharacter
{
	GENERATED_BODY()

public:
	AAnimal();

	void SetSpecies(const FString& Name);
	/** Plays a one-off move over the normal movement animation. */
	void Act(FName Move, float Rate = 1, float Hold = -1);
	bool IsActing() const { return ActTime > 0; }
	UAnimalAnim* Anim() const { return Cast<UAnimalAnim>(GetMesh()->GetAnimInstance()); }

	virtual void Tick(float DeltaSeconds) override;

	FString Species;
	FName BaseMove = "Idle";

	/** Where the head, chest and hips are in the pose on screen. */
	void Balls(FBall (&Out)[3]) const;
	/** Where a bone is when the animal just stands there. */
	FTransform Rest(FName Bone) const;
	/** Dithers the whole animal away when it is between the camera and the player. 1 is solid. */
	void SetFade(float Alpha);
	float GetFade() const { return Fade; }
	/** Sits down in an open car, at the wheel or beside it. bBehind lies on the folded roof. */
	void TakeSeat(class ACar* In, float Side, bool bWheel, bool bBehind = false);
	void LeaveSeat();
	UPROPERTY() TObjectPtr<class ACar> Ride; // The car this animal is sitting in
	float HopTime = 0; // Jumping over somebody, who must not push back
	/** Above 0 the body is drawn out along its way, below 0 it is squashed. Both spring back. */
	void Squash(float Amount) { Stretch = Amount; }
	/** The striking paw is stretched for a frame or two. */
	void SmearPaw(float Side) { Smear = 1; SmearSide = Side; }

protected:
	void TickSeat(float DeltaSeconds);
	float Stretch = 0, Smear = 0, SmearSide = 1;
	float Steer = 0, Lean = 0, LeanSpeed = 0, Nod = 0, WasPace = 0, Fade = 1;
	FVector HeadAt = FVector::ZeroVector; // The middle of the head, seen from its bone
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Faded;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInterface>> Solid;
	virtual void ChooseMove(float DeltaSeconds);
	void ChooseGroundMove(float Speed, bool bLow);

	float ActTime = 0;
};
