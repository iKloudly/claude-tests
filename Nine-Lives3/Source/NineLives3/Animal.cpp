#include "Animal.h"

#include "Rendering/SkeletalMeshRenderData.h"

#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Town.h"
#include "TwoBoneIK.h"

namespace
{
	const TSet<FName> OneShots = { "Jump", "Land", "SwipeR", "SwipeL", "Slam", "Pounce", "Dodge", "Hurt", "Knockout", "Meow" };

	/** Size of the head and body, and length of the muzzle in centimetres. The same numbers as in tools/make_animals.py. */
	struct FBuild { float Head = 1, Body = 1, Muzzle = 0; };
	const TMap<FString, FBuild> Builds = {
		{ "Duchess", { 1.10f, 1.22f } }, { "Shadow", { 1, .93f } }, { "Tank", { 1.12f, 1.30f } }, { "Miso", { .93f, .84f } }, { "Pharaoh", { .92f, .80f } }, { "Rocco", { 1, 1.05f } },
		{ "Dog", { .98f, 1.12f, 10 } }, { "Bulldog", { 1.22f, 1.42f, 3.5f } }, { "PoliceDog", { 1, 1.12f, 11 } }, { "Raccoon", { 1, 1.18f, 4.5f } }, { "Mouse", { .98f, .98f, 5 } },
		{ "Munji", { 1.02f, 1.10f } }, { "Leo", { 1, 1.14f } }, { "Matcha", { 1, .96f } }, { "Latte", { 1.06f, 1.30f } },
		{ "Tofu", { 1.04f, 1.02f } }, { "Hotteok", { 1.06f, 1.22f } }, { "Mochi", { 1.10f, 1.12f } }, { "Tuna", { .98f, .96f } }, { "Sundae", { 1.08f, 1.26f } }, { "Barley", { 1.04f, 1.18f, 8.5f } }, { "Potato", { 1.02f, 1.10f, 4.5f } } };

	/** The roadster, measured from the ground under its middle. tools/car_body.py draws it. */
	constexpr float Cushion = 54.5f, Backrest = -60.5f, Rim = 18.5f;
	const FVector Hub(22, 0, 80.5f), Column(-.898f, 0, .439f), RimUp(.439f, 0, .898f), FoldedRoof(-121, 0, 97);

	UAnimSequence* FindClip(FName Move)
	{
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Animals/Moves/A_%s.A_%s"), *Move.ToString(), *Move.ToString()));
	}
}

void FAnimalAnimProxy::PreUpdate(UAnimInstance* Instance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(Instance, DeltaSeconds);
	Samples.Reset();
	Rig = CastChecked<UAnimalAnim>(Instance)->Rig;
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
	if (Rig.bSeat || Rig.Tuck > .01f || Rig.Smear > .01f)
	{
		Pose(Output);
	}
	return true;
}

/** Works from the hips outwards, because a bone has to be in place before anything that hangs on it. */
void FAnimalAnimProxy::Pose(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	auto Find = [&Bones](FName Name)
	{
		const int32 i = Bones.GetPoseBoneIndexForBoneName(Name);
		return i == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(i));
	};
	if (Rig.Smear > .01f)
	{
		if (const FCompactPoseBoneIndex B = Find(Rig.SmearSide < 0 ? FName("flow_l") : FName("flow_r")); B.IsValid())
		{
			Output.Pose[B].SetScale3D(FVector(1 + .75f * Rig.Smear, 1 + .3f * Rig.Smear, 1 + .3f * Rig.Smear));
		}
	}
	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);
	auto Turn = [&CS, &Find](FName Name, const FQuat& Q)
	{
		if (const FCompactPoseBoneIndex B = Find(Name); B.IsValid())
		{
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation(Q * T.GetRotation());
			CS.SetComponentSpaceTransform(B, T);
		}
	};
	if (Rig.bSeat)
	{
		if (const FCompactPoseBoneIndex B = Find("pelvis"); B.IsValid())
		{
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation(FRotator(Rig.Tilt, 0, 0).Quaternion() * T.GetRotation());
			T.SetTranslation(Rig.Hips);
			CS.SetComponentSpaceTransform(B, T);
		}
		Turn("spine", FRotator(0, 0, Rig.Lean * .45f).Quaternion());
		Turn("chest", FRotator(0, 0, Rig.Lean * .55f).Quaternion());
		Turn("neck", FRotator(-Rig.Tilt * .6f, Rig.Look * .4f, 0).Quaternion());
		Turn("head", FRotator(-Rig.Tilt * .4f, Rig.Look * .6f, -Rig.Lean * .8f).Quaternion()); // The eyes stay level
		for (const FName Ear : { FName("ear_l"), FName("ear_r") })
		{
			Turn(Ear, FRotator(Rig.Wind * (30 + 7 * FMath::Sin(Rig.Clock * 23 + (Ear == "ear_l" ? 0 : 2))), 0, 0).Quaternion());
		}
		static const FName Legs[4][3] = { { "farm_l", "flow_l", "fpaw_l" }, { "farm_r", "flow_r", "fpaw_r" }, { "thigh_l", "shin_l", "hpaw_l" }, { "thigh_r", "shin_r", "hpaw_r" } };
		for (int32 i = 0; i < 4; ++i)
		{
			const FCompactPoseBoneIndex A = Find(Legs[i][0]), B = Find(Legs[i][1]), C = Find(Legs[i][2]);
			if (!A.IsValid() || !B.IsValid() || !C.IsValid())
			{
				continue;
			}
			FTransform Up = CS.GetComponentSpaceTransform(A), Mid = CS.GetComponentSpaceTransform(B), End = CS.GetComponentSpaceTransform(C);
			// Elbows point back and out, knees forward
			const float Out = i % 2 ? 1 : -1;
			const FVector Bend = Up.GetTranslation() + (i < 2 ? FVector(-40, Out * 22, -30) : FVector(50, Out * 14, 30));
			AnimationCore::SolveTwoBoneIK(Up, Mid, End, Bend, Rig.Paws[i], false, 1, 1);
			CS.SetComponentSpaceTransform(A, Up);
			CS.SetComponentSpaceTransform(B, Mid);
			CS.SetComponentSpaceTransform(C, End);
		}
	}
	if (Rig.bSeat || Rig.Tuck > .01f)
	{
		// Beside the seat and up, streaming back with the wind. Or straight up, off the wall behind
		const float Wave = .12f * FMath::Sin(Rig.Clock * (3 + 9 * Rig.Wind)), In = Rig.bWheel ? 1 : -1;
		const FVector Seated[] = { FVector(-.15f, In, .15f), FVector(-.25f - .3f * Rig.Wind, In * .55f, .8f), FVector(-.3f - Rig.Wind, Wave, 1), FVector(-.2f - 1.8f * Rig.Wind, Wave * 2.5f, .8f) };
		const FVector Upright[] = { FVector(-.35f, 0, 1), FVector(.05f, 0, 1), FVector(.12f, 0, 1), FVector(-.15f, 0, 1) };
		static const FName Tail[] = { "tail1", "tail2", "tail3", "tail4" };
		for (int32 i = 0; i < 4; ++i)
		{
			const FCompactPoseBoneIndex B = Find(Tail[i]), Next = Find(Tail[FMath::Min(i + 1, 3)]);
			if (!B.IsValid() || !Next.IsValid())
			{
				break;
			}
			// Every tail bone runs along the same axis of its own as the offset to the next one
			const FVector Now = CS.GetComponentSpaceTransform(B).TransformVectorNoScale(Output.Pose[Next].GetTranslation()).GetSafeNormal(), Want = (Rig.bSeat ? Seated : Upright)[i].GetSafeNormal();
			Turn(Tail[i], FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Now, Want), Rig.bSeat ? 1 : Rig.Tuck));
		}
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CS, Output.Pose);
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
	GetMesh()->EmptyOverrideMaterials();
	Faded.Reset();
	Fade = 1;
	GetMesh()->SetSkeletalMesh(Body);
	GetMesh()->SetAnimInstanceClass(UAnimalAnim::StaticClass());
	const FBuild B = Builds.FindRef(Species);
	HeadAt = Rest("head").InverseTransformPosition(FVector(50 + 5.4f * B.Head + B.Muzzle * .5f, 0, 79));
	if (FParse::Param(FCommandLine::Get(), TEXT("SoftFur"))) // A trial of light shining through ears and fur
	{
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			const FString Name = Slots[i].MaterialInterface ? Slots[i].MaterialInterface->GetName() : FString();
			if (Name == "M_Shell" || Name == "M_FurSkin")
			{
				GetMesh()->SetMaterial(i, LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Animals/Materials/%sSoft.%sSoft"), *Name, *Name)));
			}
		}
	}
}

FTransform AAnimal::Rest(FName Bone) const
{
	FTransform T = FTransform::Identity;
	if (const USkeletalMesh* Body = GetMesh()->GetSkeletalMeshAsset())
	{
		const FReferenceSkeleton& Bones = Body->GetRefSkeleton();
		for (int32 B = Bones.FindBoneIndex(Bone); B >= 0; B = Bones.GetParentIndex(B))
		{
			T = T * Bones.GetRefBonePose()[B];
		}
	}
	return T;
}

void AAnimal::Balls(FBall (&Out)[3]) const
{
	const FBuild B = Builds.FindRef(Species);
	const float S = GetActorScale3D().Z;
	const USkeletalMeshComponent* M = GetMesh();
	Out[0] = { M->GetBoneTransform(FName("head")).TransformPosition(HeadAt), (17 * B.Head + B.Muzzle * .35f) * S };
	Out[1] = { M->GetBoneTransform(FName("chest")).GetTranslation() + GetActorForwardVector() * 12 * S, 16.5f * B.Body * S };
	Out[2] = { M->GetBoneTransform(FName("pelvis")).GetTranslation(), 15.5f * B.Body * S };
}

void AAnimal::SetFade(float Alpha)
{
	Alpha = FMath::Clamp(Alpha, 0.f, 1.f);
	USkeletalMeshComponent* M = GetMesh();
	if (Alpha == Fade || !M->GetSkeletalMeshAsset())
	{
		return;
	}
	const TArray<FName> Slots = M->GetMaterialSlotNames();
	if (Fade == 1)
	{
		// The usual materials cannot dither, so stand-ins that can take over for as long as it lasts
		const bool bMade = Faded.Num() > 0;
		Solid.Reset();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			Solid.Add(M->GetMaterial(i));
			if (!bMade)
			{
				const FString Path = FString::Printf(TEXT("/Game/Animals/Materials/M_Fade%s.M_Fade%s"), *Slots[i].ToString(), *Slots[i].ToString());
				UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
				Faded.Add(Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr);
			}
			if (Faded[i])
			{
				FLinearColor Tint = FLinearColor::White;
				Solid[i]->GetVectorParameterValue(FName("Tint"), Tint);
				Faded[i]->SetVectorParameterValue("Tint", Tint);
				M->SetMaterial(i, Faded[i]);
			}
		}
	}
	Fade = Alpha;
	for (int32 i = 0; i < Faded.Num(); ++i)
	{
		if (Faded[i])
		{
			Faded[i]->SetScalarParameterValue("Fade", Fade);
		}
		if (Fade == 1)
		{
			M->SetMaterial(i, Solid[i]);
		}
	}
}

void AAnimal::TakeSeat(ACar* In, float Side, bool bWheel, bool bBehind)
{
	LeaveSeat();
	Ride = In;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// On the part that leans, not on the box around it. Otherwise the seat tilts away from under the cat
	USceneComponent* Body = Cast<USceneComponent>(In->GetDefaultSubobjectByName("Body"));
	AttachToComponent(Body ? Body : In->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
	SetActorRelativeRotation(FRotator(0, bBehind ? -90 : 0, 0)); // Curled up away from the seats
	SetActorRelativeLocation(bBehind ? FoldedRoof + FVector(0, 0, 47) : FVector(In->Seat.X, In->Seat.Y * Side, In->Seat.Z + 45));
	Steer = Lean = LeanSpeed = Nod = WasPace = 0;
	if (UAnimalAnim* A = Anim())
	{
		A->Rig = FAnimalRig();
		A->Rig.bSeat = !bBehind;
		A->Rig.bWheel = bWheel;
	}
	ActTime = 0;
	BaseMove = bBehind ? "Sleep" : "Drive";
	TickSeat(0);
}

void AAnimal::LeaveSeat()
{
	if (!Ride)
	{
		return;
	}
	Ride = nullptr;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorRotation(FRotator(0, GetActorRotation().Yaw, 0));
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	if (UAnimalAnim* A = Anim())
	{
		A->Rig = FAnimalRig();
	}
	BaseMove = "Idle";
}

/** Hips on the cushion, back against the leather, front paws on the wheel. Everything is measured, so it fits every cat. */
void AAnimal::TickSeat(float Dt)
{
	UAnimalAnim* A = Anim();
	if (!A || !A->Rig.bSeat || !Ride)
	{
		return;
	}
	FAnimalRig& Rig = A->Rig;
	const float Pace = Ride->Forward(), Share = FMath::Clamp(FMath::Abs(Pace) / 1700, 0.f, 1.f), Pedal = Ride->Pedals.X;
	Steer = FMath::FInterpTo(Steer, Pedal, Dt, FMath::Abs(Pedal) < FMath::Abs(Steer) ? 11 : 8); // As the car turns its wheel
	// The body swings into a corner a little late and a little too far, like anything on a spring
	const float Want = Steer * Share * (Rig.bWheel ? 13 : 19);
	LeanSpeed += ((Want - Lean) * 90 - LeanSpeed * 11) * Dt;
	Lean += LeanSpeed * Dt;
	const float Jerk = Dt > 0 ? FMath::Clamp((Pace - WasPace) / Dt / 260, -7.f, 5.f) : 0;
	WasPace = Pace;
	Nod = FMath::FInterpTo(Nod, Jerk, Dt, 6);
	const FBuild B = Builds.FindRef(Species);
	const float R = 13.5f * B.Body;
	const FVector Here(Ride->Seat.X, 0, Ride->Seat.Z - 2); // The mesh's own zero, from the ground under the car
	Rig.Clock += Dt;
	Rig.Wind = FMath::FInterpTo(Rig.Wind, Share, Dt, 3);
	Rig.Lean = Lean;
	Rig.Look = Steer * (Rig.bWheel ? 16 : 22);
	Rig.Tilt = (Rig.bWheel ? 7 : 2) + Nod;
	Rig.Hips = FVector(Backrest + R + 4, 0, Cushion - 2.5f + R) - Here; // The leather gives a little
	for (int32 i = 0; i < 2; ++i)
	{
		const float Out = i ? 1 : -1;
		if (Rig.bWheel)
		{
			// Ten to two, turning with the rim
			const float Angle = FMath::DegreesToRadians((i ? 22.f : 158.f) - FMath::Clamp(Steer * 70, -58.f, 58.f));
			Rig.Paws[i] = Hub - Here + (FVector::RightVector * FMath::Cos(Angle) + RimUp * FMath::Sin(Angle)) * Rim + Column * 5 - RimUp;
		}
		else
		{
			Rig.Paws[i] = FVector(Rig.Hips.X + 40, Out * 10, Cushion + 5 - Here.Z);
		}
		Rig.Paws[i + 2] = FVector(Rig.Hips.X + 27, Out * (12 + 2 * B.Body), Cushion + 4 - Here.Z);
	}
}

void AAnimal::Act(FName Move, float Rate, float Hold)
{
	if (Ride)
	{
		return; // The pose in a car is worked out from the driving clip, and would not fit another
	}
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
	HopTime -= DeltaSeconds;
	TickSeat(DeltaSeconds);
	if (Stretch != 0)
	{
		Stretch = FMath::Abs(Stretch) < .01f ? 0 : FMath::FInterpTo(Stretch, 0, DeltaSeconds, 9);
		GetMesh()->SetRelativeScale3D(FVector(1 + Stretch, 1 - Stretch * .5f, 1 - Stretch * (Stretch > 0 ? .5f : -.6f)));
	}
	if (Smear > 0 && Anim())
	{
		Anim()->Rig.Smear = Smear;
		Anim()->Rig.SmearSide = SmearSide;
		Smear = Smear < .05f ? 0 : FMath::FInterpTo(Smear, 0, DeltaSeconds, 16);
	}
	if (Anim() && ActTime <= 0)
	{
		ChooseMove(DeltaSeconds);
	}
}

void AAnimal::ChooseMove(float DeltaSeconds)
{
	if (Ride)
	{
		Anim()->Play(BaseMove, .15f);
		return;
	}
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
