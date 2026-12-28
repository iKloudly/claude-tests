#include "Animal.h"

#include "Rendering/SkeletalMeshRenderData.h"

#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	const TSet<FName> OneShots = { "Jump", "Land", "SwipeR", "SwipeL", "Slam", "Pounce", "Dodge", "Hurt", "Knockout", "Meow" };

	UAnimSequence* FindClip(FName Move)
	{
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Animals/Moves/A_%s.A_%s"), *Move.ToString(), *Move.ToString()));
	}
}

void FAnimalAnimProxy::PreUpdate(UAnimInstance* Instance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
	Samples.Reset();
	for (const FAnimalTrack& T : CastChecked<UAnimalAnim>(Instance)->Tracks)
	{
		if (T.Clip && T.Weight > 0.001f)
		{
			Samples.Add({ T.Clip, T.Time, T.Weight });
		}
	}
}

bool FAnimalAnimProxy::Evaluate(FPoseContext& Output)
{
	if (!Samples.Num())
	{
		Output.ResetToRefPose();
		return true;
	}
	float Total = 0;
	for (int32 i = 0; i < Samples.Num(); ++i)
	{
		const FSample& S = Samples[i];
		FPoseContext Next(Output);
		FAnimationPoseData NextData(Next);
		S.Clip->GetAnimationPose(NextData, FAnimExtractContext(S.Time));
		Total += S.Weight;
		if (i == 0)
		{
			Output = Next;
			continue;
		}
		FPoseContext Mixed(Output);
		FAnimationPoseData MixedData(Mixed);
		const FAnimationPoseData OldData(Output);
		FAnimationRuntime::BlendTwoPosesTogether(OldData, NextData, 1 - S.Weight / Total, MixedData);
		Output = Mixed;
	}
	return true;
}

float UAnimalAnim::Length(FName Move)
{
	const UAnimSequence* Clip = FindClip(Move);
	return Clip ? Clip->GetPlayLength() : 0;
}

void UAnimalAnim::Play(FName Move, float Fade, float Rate, bool bRestart)
{
	if (IsPlaying(Move) && !bRestart)
	{
		Tracks.Last().Rate = Rate;
		return;
	}
	UAnimSequence* Clip = FindClip(Move);
	if (!Clip)
	{
		return;
	}
	FAnimalTrack T;
	T.Clip = Clip;
	T.Name = Move;
	T.Rate = Rate;
	T.bLoop = !OneShots.Contains(Move);
	T.Weight = Tracks.Num() ? 0 : 1;
	// Keep the paws in step when changing between gaits
	static const TSet<FName> Gaits = { "Walk", "Trot", "Run", "Sneak" };
	if (Tracks.Num() && Gaits.Contains(Move) && Gaits.Contains(Tracks.Last().Name) && Tracks.Last().Clip)
	{
		T.Time = Tracks.Last().Time / Tracks.Last().Clip->GetPlayLength() * Clip->GetPlayLength();
	}
	Tracks.Add(T);
	if (Tracks.Num() > 5)
	{
		Tracks.RemoveAt(0);
	}
	FadeTime = FMath::Max(Fade, 0.01f);
}

bool UAnimalAnim::IsFinished() const
{
	return !Tracks.Num() || (!Tracks.Last().bLoop && Tracks.Last().Clip && Tracks.Last().Time >= Tracks.Last().Clip->GetPlayLength() - 0.02f);
}

void UAnimalAnim::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	for (int32 i = 0; i < Tracks.Num(); ++i)
	{
		FAnimalTrack& T = Tracks[i];
		const float Len = T.Clip ? T.Clip->GetPlayLength() : 1;
		T.Time += DeltaSeconds * T.Rate;
		T.Time = T.bLoop ? FMath::Fmod(T.Time + Len, Len) : FMath::Clamp(T.Time, 0.f, Len);
		const bool bNewest = i == Tracks.Num() - 1;
		T.Weight = FMath::Clamp(T.Weight + (bNewest ? 1 : -1) * DeltaSeconds / FadeTime, 0.f, 1.f);
	}
	for (int32 i = Tracks.Num() - 2; i >= 0; --i)
	{
		if (Tracks[i].Weight <= 0)
		{
			Tracks.RemoveAt(i);
		}
	}
}

AAnimal::AAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(27, 46);
	bUseControllerRotationYaw = false;
	GetMesh()->SetRelativeLocation(FVector(0, 0, -47));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	GetMesh()->SetBoundsScale(1.4f);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->GravityScale = 1.75f;
	Move->MaxAcceleration = 3400;
	Move->BrakingDecelerationWalking = 2600;
	Move->GroundFriction = 9;
	Move->MaxStepHeight = 38;
	Move->SetWalkableFloorAngle(50);
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0, 720, 0);
	Move->NavAgentProps.bCanCrouch = false;
}

void AAnimal::SetSpecies(const FString& Name)
{
	Species = Name;
	USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, *FString::Printf(TEXT("/Game/Animals/SK_%s.SK_%s"), *Name, *Name));
	if (!Body)
	{
		UE_LOG(LogTemp, Error, TEXT("NL3 no such animal: %s"), *Name);
		return;
	}
	// Fur is made of many layers, so animals further away switch to versions with fewer of them
	const float Sizes[] = {1, .42f, .15f};
	for (int32 i = 1; i < Body->GetLODNum() && i < 3; ++i)
	{
		Body->GetLODInfo(i)->ScreenSize = Sizes[i];
	}
	// The skin under the fur already casts a shadow. A dozen more, one per layer, would halve the frame rate at night
	const TArray<FSkeletalMaterial>& Slots = Body->GetMaterials();
	for (FSkeletalMeshLODRenderData& Lod : Body->GetResourceForRendering()->LODRenderData)
	{
		for (FSkelMeshRenderSection& Part : Lod.RenderSections)
		{
			if (Slots.IsValidIndex(Part.MaterialIndex) && Slots[Part.MaterialIndex].MaterialSlotName == "Shell")
			{
				Part.bCastShadow = false;
			}
		}
	}
	GetMesh()->SetSkeletalMesh(Body);
	GetMesh()->SetAnimInstanceClass(UAnimalAnim::StaticClass());
}

void AAnimal::Act(FName Move, float Rate, float Hold)
{
	if (UAnimalAnim* A = Anim())
	{
		A->Play(Move, 0.07f, Rate, true);
		ActTime = Hold > 0 ? Hold : UAnimalAnim::Length(Move) / Rate - 0.05f;
	}
}

void AAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ActTime = FMath::Max(0.f, ActTime - DeltaSeconds);
	if (Anim() && ActTime <= 0)
	{
		ChooseMove(DeltaSeconds);
	}
}

void AAnimal::ChooseMove(float DeltaSeconds)
{
	if (GetCharacterMovement()->IsFalling())
	{
		Anim()->Play("Fall", 0.2f);
		return;
	}
	ChooseGroundMove(GetVelocity().Size2D(), false);
}

void AAnimal::ChooseGroundMove(float Speed, bool bLow)
{
	// Ground each clip covers per second at normal speed, so paws do not slide
	if (Speed < 12)
	{
		Anim()->Play(bLow ? FName("Crouch") : BaseMove, 0.18f);
	}
	else if (bLow)
	{
		Anim()->Play("Sneak", 0.14f, Speed / 40);
	}
	else if (Speed < 130)
	{
		Anim()->Play("Walk", 0.14f, FMath::Max(Speed / 52, 0.5f));
	}
	else if (Speed < 430)
	{
		Anim()->Play("Trot", 0.14f, Speed / 183);
	}
	else
	{
		Anim()->Play("Run", 0.14f, Speed / 530);
	}
}
