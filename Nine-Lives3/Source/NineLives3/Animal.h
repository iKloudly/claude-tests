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

struct FAnimalAnimProxy : public FAnimInstanceProxy
{
	FAnimalAnimProxy() = default;
	explicit FAnimalAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	struct FSample { const UAnimSequence* Clip; double Time; float Weight; };
	TArray<FSample, TInlineAllocator<6>> Samples;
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

private:
	float FadeTime = 0.12f;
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

protected:
	virtual void ChooseMove(float DeltaSeconds);
	void ChooseGroundMove(float Speed, bool bLow);

	float ActTime = 0;
};
