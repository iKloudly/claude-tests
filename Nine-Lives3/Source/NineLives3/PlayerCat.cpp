#include "PlayerCat.h"

#include "Camera/CameraComponent.h"
#include "Cats.h"
#include "City.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Fx.h"
#include "Kismet/GameplayStatics.h"
#include "Look.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "NLGame.h"
#include "NLSound.h"
#include "Story.h"
#include "Town.h"

namespace Tune
{
	constexpr float Trot = 400, Sprint = 860, Sneak = 150;
	constexpr float JumpSpeed = 760, PounceSpeed = 1050, PounceLift = 380;
	constexpr float ClimbSpeed = 300, ClimbCost = 11, HangGain = 9, GroundGain = 30, SprintCost = 9;
	constexpr float CoyoteTime = 0.12f, JumpBufferTime = 0.14f, VaultDuration = 0.26f;
}

APlayerCat::APlayerCat()
{
	Arm = CreateDefaultSubobject<USpringArmComponent>("Arm");
	Arm->SetupAttachment(RootComponent);
	Arm->SetUsingAbsoluteRotation(true);
	Arm->TargetArmLength = 380;
	Arm->ProbeSize = 14;
	Arm->bEnableCameraLag = true;
	Arm->CameraLagSpeed = 14;
	Arm->SetRelativeLocation(FVector(0, 0, 48));
	Camera = CreateDefaultSubobject<UCameraComponent>("Camera");
	Camera->SetupAttachment(Arm);
	Camera->SetFieldOfView(78);
	GetCharacterMovement()->AirControl = 0.55f;
	GetCharacterMovement()->JumpZVelocity = Tune::JumpSpeed;
	BoxMesh = CreateDefaultSubobject<UStaticMeshComponent>("BoxMesh");
	BoxMesh->SetupAttachment(RootComponent);
	BoxMesh->SetRelativeLocation(FVector(0, 0, -44));
	BoxMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BoxMesh->SetVisibility(false);
	for (const TCHAR* Name : { TEXT("WearHead"), TEXT("WearEyes"), TEXT("WearNeck") })
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(GetMesh());
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Clothes.Add(C);
	}
	Dot = CreateDefaultSubobject<UStaticMeshComponent>("Dot");
	Dot->SetupAttachment(RootComponent);
	Dot->SetUsingAbsoluteLocation(true);
	Dot->SetUsingAbsoluteScale(true);
	Dot->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dot->SetVisibility(false);
	DotLight = CreateDefaultSubobject<UPointLightComponent>("DotLight");
	DotLight->SetupAttachment(Dot);
	DotLight->SetLightColor(FLinearColor(1, .02f, .02f));
	DotLight->SetAttenuationRadius(180);
	DotLight->SetCastShadows(false);
	DotLight->SetVisibility(false);
}

void APlayerCat::BeginPlay()
{
	Super::BeginPlay();
	SetCat(CatIndex);
	BoxMesh->SetStaticMesh(ACity::Kit("CardBox"));
	Dot->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	Dot->SetWorldScale3D(FVector(.07f));
	Dot->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))->SetVectorParameterValue("Color", FLinearColor(6, .02f, .02f));
	CameraYaw = GetActorRotation().Yaw;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void APlayerCat::ReadKeys()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	auto Down = [PC](const TCHAR* A) { return PC->IsInputKeyDown(KeyFor(A)); };
	auto Hit = [PC](const TCHAR* A) { return PC->WasInputKeyJustPressed(KeyFor(A)); };
	auto Pad = [PC](const FKey& K) { return PC->IsInputKeyDown(K); };
	auto Tap = [PC](const FKey& K) { return PC->WasInputKeyJustPressed(K); };
	auto Stick = [PC](const FKey& K) { const float V = PC->GetInputAnalogKeyState(K); return FMath::Abs(V) < 0.18f ? 0.f : V; };
	Input = FCatInput();
	if (bFrozen || IsFinishing())
	{
		return;
	}
	Input.Move.X = Down(TEXT("Right")) - Down(TEXT("Left")) + Stick(EKeys::Gamepad_LeftX);
	Input.Move.Y = Down(TEXT("Forward")) - Down(TEXT("Back")) + Stick(EKeys::Gamepad_LeftY);
	Input.Move = Input.Move.GetClampedToMaxSize(1);
	Input.Gas = FMath::Clamp(Down(TEXT("Forward")) - Down(TEXT("Back")) + PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis) - PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis), -1.f, 1.f);
	double MX = 0, MY = 0;
	PC->GetInputMouseDelta(MX, MY);
	const float Dt = FApp::GetDeltaTime();
	const float Zoom = bAiming ? .6f : 1;
	Input.Look = FVector2D(MX * 2.2 + Stick(EKeys::Gamepad_RightX) * 170 * Dt, (MY * 2.2 + Stick(EKeys::Gamepad_RightY) * 120 * Dt) * (bInvertY ? -1 : 1)) * LookSpeed * Zoom;
	Input.bJump = Hit(TEXT("Jump")) || Tap(EKeys::Gamepad_FaceButton_Bottom);
	Input.bJumpHeld = Down(TEXT("Jump")) || Pad(EKeys::Gamepad_FaceButton_Bottom);
	Input.bSprint = Down(TEXT("Sprint")) || Pad(EKeys::Gamepad_LeftThumbstick);
	Input.bSneak = Down(TEXT("Sneak")) || Pad(EKeys::Gamepad_LeftShoulder);
	Input.bAim = Down(TEXT("Aim")) || Pad(EKeys::Gamepad_LeftTrigger);
	Input.bFire = Down(TEXT("Claw")) || Pad(EKeys::Gamepad_RightTrigger);
	Input.bAttack = Hit(TEXT("Claw")) || Tap(EKeys::Gamepad_FaceButton_Left);
	Input.bDodge = Hit(TEXT("Dodge")) || Tap(EKeys::Gamepad_FaceButton_Right);
	Input.bMeow = Hit(TEXT("Meow")) || Tap(EKeys::Gamepad_DPad_Up);
	Input.bUse = Hit(TEXT("Use")) || Tap(EKeys::Gamepad_FaceButton_Top);
	Input.bUseHeld = Down(TEXT("Use")) || Pad(EKeys::Gamepad_FaceButton_Top);
	Input.bAbility = Hit(TEXT("Ability")) || Tap(EKeys::Gamepad_RightShoulder);
	Input.bNextGadget = Hit(TEXT("Gadget")) || Tap(EKeys::Gamepad_DPad_Right) || Tap(EKeys::MouseScrollDown) || Tap(EKeys::MouseScrollUp);
	static const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
	for (int32 i = 0; i < 4; ++i)
	{
		if (Tap(Numbers[i]))
		{
			Input.PickGadget = i;
		}
	}
}

FVector APlayerCat::WishDirection() const
{
	return FRotator(0, CameraYaw, 0).RotateVector(FVector(Input.Move.Y, Input.Move.X, 0));
}

void APlayerCat::Tick(float DeltaSeconds)
{
	if (!bScripted)
	{
		ReadKeys();
	}
	Prompt.Reset();
	AbilityWait = FMath::Max(0.f, AbilityWait - DeltaSeconds);
	AbilityTime -= DeltaSeconds;
	DodgeTime -= DeltaSeconds;
	GadgetWait -= DeltaSeconds;
	HurtSafe -= DeltaSeconds;
	HurtTime += DeltaSeconds;
	CounterTime -= DeltaSeconds;
	PounceAge += DeltaSeconds;
	if (PounceAge > .15f && (bClimbing || VaultTime > 0 || Car || GetCharacterMovement()->IsMovingOnGround()))
	{
		bAirPounced = false;
	}
	Trauma = FMath::Max(0.f, Trauma - DeltaSeconds * 1.6f);
	if (VanishTime > 0 && (VanishTime -= DeltaSeconds) <= 0)
	{
		GetMesh()->SetRenderInMainPass(true);
		ACity::Get(this)->Puff(GetActorLocation(), FLinearColor(.1f, .05f, .2f), 2);
	}
	DodgeAge += DeltaSeconds;
	FinishRest -= DeltaSeconds;
	if (SlowLeft > 0)
	{
		SlowLeft -= FApp::GetDeltaTime();
		const float T = 1 - FMath::Max(0.f, SlowLeft) / SlowLength;
		const float Now = SlowLeft <= 0 ? 1 : SlowLength <= .2f ? SlowScale : FMath::Lerp(SlowScale, 1.f, FMath::SmoothStep(.4f, 1.f, T));
		UGameplayStatics::SetGlobalTimeDilation(this, Now);
		CustomTimeDilation = bSlowNotMe ? FMath::Min(2.4f, 1 / Now) : 1;
	}
	if (IsFinishing())
	{
		TickFinish(DeltaSeconds);
	}
	if (OutTime > 0)
	{
		Input = FCatInput();
		OutTime -= DeltaSeconds;
		TickCamera(DeltaSeconds);
		Super::Tick(DeltaSeconds);
		if (OutTime <= 0)
		{
			OutTime = .01f;
			ANLGame::Get(this)->PlayerDown();
		}
		return;
	}
	if ((TreatTime -= DeltaSeconds) <= 0)
	{
		Treat = ETreat::None;
	}
	if ((HurtTime > 6 || Treat == ETreat::Matcha) && Health < MaxHealth)
	{
		Health = FMath::Min(MaxHealth, Health + 9 * DeltaSeconds);
	}
	if (Treat == ETreat::Coffee)
	{
		Stamina = MaxStamina;
	}
	TickUse();
	if (Car)
	{
		TickCar(DeltaSeconds);
		TickCamera(DeltaSeconds);
		Super::Tick(DeltaSeconds);
		return;
	}
	if (Input.bAbility)
	{
		UseAbility();
	}
	TickGadget(DeltaSeconds);
	if (GetActorLocation().Z < -205)
	{
		// Cats and water do not mix
		WaterTime -= DeltaSeconds;
		if (WaterTime <= 0)
		{
			WaterTime = .5f;
			Hurt(5, FVector(0, -480, 420), nullptr);
			ACity::Get(this)->Puff(GetActorLocation(), FLinearColor(.5f, .8f, .9f), 1.4f, FVector(0, 0, 260));
		}
	}
	// Footsteps
	const float Pace = Super::GetVelocity().Size2D();
	if (!GetCharacterMovement()->IsFalling() && !bClimbing && Pace > 60 && !Input.bSneak)
	{
		StepTime -= DeltaSeconds * Pace;
		if (StepTime < 0)
		{
			StepTime = Pace > 600 ? 190 : 105;
			NLSound::At(this, "Step#", GetActorLocation(), Pace > 600 ? .55f : .3f, 1.1f);
		}
	}
	ClimbCooldown -= DeltaSeconds;
	ComboTime -= DeltaSeconds;
	DodgeCooldown -= DeltaSeconds;
	if (StrikeTime > 0 && (StrikeTime -= DeltaSeconds) <= 0)
	{
		Strike();
	}
	JumpBuffer = Input.bJump ? Tune::JumpBufferTime : JumpBuffer - DeltaSeconds;

	if (VaultTime > 0)
	{
		VaultTime -= DeltaSeconds;
		const float T = 1 - FMath::Clamp(VaultTime / Tune::VaultDuration, 0.f, 1.f);
		FVector P = FMath::Lerp(VaultFrom, VaultTo, FMath::SmoothStep(0.35f, 1.f, T));
		P.Z = FMath::Lerp(VaultFrom.Z, VaultTo.Z, FMath::Sin(FMath::Min(1.f, T * 1.5f) * HALF_PI));
		P -= GetActorForwardVector() * VaultBulge * FMath::Sin(T * PI);
		SetActorLocation(P);
		if (VaultTime <= 0)
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			GetCharacterMovement()->Velocity = GetActorForwardVector() * 220;
		}
	}
	else if (bClimbing)
	{
		TickClimb(DeltaSeconds);
	}
	else
	{
		TickGround(DeltaSeconds);
	}
	if (Input.bMeow && !IsActing() && !bClimbing)
	{
		Act("Meow");
		static const TCHAR* Calm[] = { TEXT("Greet"), TEXT("Ask"), TEXT("Greet"), TEXT("Happy") };
		const bool bCross = ATown::Get(this)->Paws() > 0 || HurtTime < 6;
		NLSound::Voice(this, TEXT("You"), bCross ? TEXT("Annoyed") : Calm[FMath::RandHelper(UE_ARRAY_COUNT(Calm))], GetActorLocation(), 1);
		ATown::Get(this)->Noise(GetActorLocation(), 900);
	}
	TickCamera(DeltaSeconds);
	Super::Tick(DeltaSeconds);
}

void APlayerCat::TickGround(float DeltaSeconds)
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	const bool bAir = Move->IsFalling();
	const FVector Wish = WishDirection();
	const bool bSprint = Input.bSprint && !Input.bSneak && !bBoxed && !bAiming && Stamina > 1 && Wish.SizeSquared() > 0.1f;

	Coyote = bAir ? Coyote - DeltaSeconds : Tune::CoyoteTime;
	if (!bAir)
	{
		Stamina = FMath::Clamp(Stamina + (bSprint && !(AbilityTime > 0 && CatIndex == 0) ? -Tune::SprintCost : Tune::GroundGain) * DeltaSeconds, 0.f, MaxStamina);
		const float Zoom = AbilityTime > 0 && CatIndex == 0 ? 1.45f : 1;
		const float Damp = CatIndex == 5 && ACity::Get(this)->Raining() > .4f ? .9f : 1;
		Move->MaxWalkSpeed = (IsSneaking() || bAiming ? Tune::Sneak : bSprint ? Tune::Sprint : Tune::Trot) * Kind().Speed * Zoom * Damp;
		if (Zoom > 1 && Wish.SizeSquared() > .1f && FMath::FRand() < DeltaSeconds * 14)
		{
			ACity::Get(this)->Puff(GetActorLocation() - FVector(0, 0, 30), FLinearColor(1, .6f, .2f), .7f);
		}
	}
	FallSpeed = bAir ? -Move->Velocity.Z : 0;
	AddMovementInput(Wish);

	if (JumpBuffer > 0 && Coyote > 0)
	{
		Jump_();
	}
	// Letting go early makes a shorter hop
	if (bAir && !Input.bJumpHeld && Move->Velocity.Z > 260 && !IsActing())
	{
		Move->Velocity.Z = FMath::FInterpTo(Move->Velocity.Z, 260, DeltaSeconds, 14);
	}
	// A click during a blow counts for the next one, so a combo does not need perfect timing
	AttackWait = Input.bAttack ? .26f : AttackWait - DeltaSeconds;
	if (AttackWait > 0 && !bAiming)
	{
		Attack();
	}
	if (Input.bDodge && DodgeCooldown <= 0 && !bAir)
	{
		const FVector Dir = Wish.IsNearlyZero() ? -GetActorForwardVector() : Wish.GetSafeNormal();
		LaunchCharacter(Dir * 950 + FVector(0, 0, 160), true, true);
		Act("Dodge");
		DodgeCooldown = Has(TEXT("Quick")) ? .45f : .7f;
		DodgeTime = Has(TEXT("Quick")) ? .56f : .42f;
		DodgeAge = AttackWait = 0;
		StrikeTime = 0;
		Squash(.22f);
		if (UFx* Fx = UFx::Get(this)) { Fx->Ghosts(this, 2, .07f, Hue::Dim(Hue::Mint, 1), Hue::Dim(Hue::Mint, 1)); }
		bDodged = false;
		bBoxed = false;
		BoxMesh->SetVisibility(false);
		NLSound::At(this, "Dodge", GetActorLocation(), .7f);
	}

	FHitResult Wall;
	if (bAir && ClimbCooldown <= 0 && Stamina > 5 && Wish.SizeSquared() > 0.1f && FindWall(Wall, 10, 60) && (Wish | Wall.ImpactNormal) < -0.45f)
	{
		if (!TryVault())
		{
			StartClimb(Wall);
		}
	}
}

void APlayerCat::Jump_()
{
	JumpBuffer = Coyote = 0;
	bBoxed = false;
	BoxMesh->SetVisibility(false);
	LaunchCharacter(FVector(0, 0, Tune::JumpSpeed), false, true);
	NLSound::At(this, "Jump", GetActorLocation(), .5f);
	Act("Jump");
}

void APlayerCat::Attack()
{
	bBoxed = false;
	BoxMesh->SetVisibility(false);
	ATown* Town = ATown::Get(this);
	if (AFolk* Prey = TakedownTarget())
	{
		// From behind, without a sound
		SetActorRotation(FRotator(0, (Prey->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0));
		AttackWait = 0;
		Act("Slam", 1.5f);
		++Takedowns;
		Prey->Hurt(999, GetActorForwardVector() * 60, this, true);
		NLSound::At(this, "Hit#", GetActorLocation(), .3f, .8f);
		return;
	}
	const bool bAir = GetCharacterMovement()->IsFalling(), bCounter = CounterTime > 0;
	const bool bRunning = GetVelocity().Size2D() > 620 && ComboTime <= 0;
	if (IsActing() && !bAir && !bRunning && !(bCounter && Anim()->IsPlaying("Dodge")))
	{
		return; // It waits in AttackWait
	}
	AttackWait = 0;
	NLSound::At(this, "Swipe#", GetActorLocation(), .6f);
	// The answer to a dodge finds its enemy from much further away
	Marked = Town->NearestFoe(GetActorLocation() + (Input.Move.IsNearlyZero() || bCounter ? GetActorForwardVector() : WishDirection()) * (bCounter ? 0 : 90), bCounter ? 520 : 260);
	if (Marked)
	{
		SetActorRotation(FRotator(0, (Marked->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0));
	}
	UFx* Fx = UFx::Get(this);
	if (Marked && !bAir && Combo == 2 && ComboTime > 0 && Marked->GetCharacterMovement()->IsFalling())
	{
		// Up after an enemy who is still in the air, to knock them down again
		const FVector D = Marked->GetActorLocation() - GetActorLocation();
		Combo = 3;
		ComboTime = 0;
		bAirPounced = true;
		PounceAge = 0;
		LaunchCharacter(D.GetSafeNormal2D() * FMath::Clamp((D.Size2D() - 120) * 4, 40., 700.) + FVector(0, 0, 540), true, true);
		Act("SwipeR", 1.1f);
		Squash(.25f);
		StrikeTime = .13f;
		if (Fx) { Fx->Slash(this, "fpaw_r", .22f, Hue::Gold, 1.3f); }
		return;
	}
	if (bAir && bAirPounced)
	{
		// Still falling after a pounce: a swipe that does not hold the cat up
		if (!IsActing())
		{
			Act("SwipeR", 1.15f);
			Combo = 0;
			StrikeTime = .11f;
			if (Fx) { Fx->Slash(this, "fpaw_r", .2f, Hue::Mint); }
		}
		return;
	}
	if (bAir || bRunning)
	{
		if (!Anim()->IsPlaying("Pounce"))
		{
			bAirPounced = true;
			PounceAge = 0;
			LaunchCharacter(GetActorForwardVector() * Tune::PounceSpeed + FVector(0, 0, Tune::PounceLift), true, true);
			Act("Pounce");
			Combo = 2;
			StrikeTime = .28f;
			Squash(.18f);
		}
		return;
	}
	Combo = bCounter ? 2 : ComboTime > 0 ? (Combo + 1) % 3 : 0;
	ComboTime = .85f;
	static const FName Moves[] = { "SwipeR", "SwipeL", "Slam" };
	Act(Moves[Combo], Combo == 2 ? 1.25f : 1.15f);
	const float Gap = Marked ? FVector::Dist2D(Marked->GetActorLocation(), GetActorLocation()) : 0;
	LaunchCharacter(GetActorForwardVector() * (Marked ? FMath::Clamp((Gap - 130) * 7.5f, 60.f, bCounter ? 2400.f : 1050.f) : Combo == 2 ? 420 : 260), true, false);
	StrikeTime = Combo == 2 ? .22f : .11f;
	Squash(bCounter ? .3f : .12f);
	if (Fx)
	{
		const FLinearColor Ink = bCounter ? Hue::Pink : Combo == 2 ? Hue::Gold : Hue::Mint;
		if (Combo != 1) { Fx->Slash(this, "fpaw_r", StrikeTime + .1f, Ink, Combo == 2 ? 1.35f : 1); }
		if (Combo != 0) { Fx->Slash(this, "fpaw_l", StrikeTime + .1f, Ink, Combo == 2 ? 1.35f : 1); }
		if (bCounter) { Fx->Ghosts(this, 3, .05f, Hue::Pink, Hue::Mint); }
	}
}

bool APlayerCat::Has(const TCHAR* Upgrade) const
{
	const ANLGame* Game = ANLGame::Get(this);
	return Game && Game->Save && Game->Has(Upgrade);
}

/** The moment a swipe connects. */
void APlayerCat::Strike()
{
	const FVector Dir = GetActorForwardVector();
	SmearPaw(Combo == 1 ? -1 : 1);
	TArray<FOverlapResult> Found;
	FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::AllDynamicObjects);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatStrike), false, this);
	GetWorld()->OverlapMultiByObjectType(Found, GetActorLocation() + Dir * 82 + FVector(0, 0, Combo == 3 ? 40 : 0), FQuat::Identity, Objects, FCollisionShape::MakeSphere(Combo == 3 ? 105 : 78), Q);
	TSet<AActor*> Done;
	for (const FOverlapResult& R : Found)
	{
		AActor* A = R.GetActor();
		if (!A || Done.Contains(A))
		{
			continue;
		}
		Done.Add(A);
		if (AProp* Prop = Cast<AProp>(A))
		{
			Bill(Prop->Hit(Dir * (Combo == 2 ? 620 : 430) + FVector(0, 0, 230), (Combo == 2 ? 24 : 13) * Kind().Claws));
			NLSound::At(this, "Hit#", A->GetActorLocation(), .5f);
		}
		else if (AFolk* F = Cast<AFolk>(A); F && F->Side != ESide::Friend && !F->IsDown())
		{
			Claw(F);
			if (IsFinishing())
			{
				return;
			}
		}
		else if (ACar* C = Cast<ACar>(A))
		{
			C->Bash(5 * Kind().Claws);
			NLSound::At(this, "Hit#", A->GetActorLocation(), .5f, .7f);
		}
	}
}

/** One blow on somebody. The first two are quick, the third sends them flying, and a fourth in the air sends them back down. */
void APlayerCat::Claw(AFolk* F)
{
	ATown* Town = ATown::Get(this);
	UFx* Fx = UFx::Get(this);
	const FVector Dir = GetActorForwardVector(), At = (F->GetActorLocation() + GetActorLocation()) / 2 + Dir * 20 + FVector(0, 0, 25);
	const bool bThird = Combo == 2, bDown = Combo == 3;
	// Heavy blows are more often critical, and the one after a perfect dodge always is
	const bool bCounter = CounterTime > 0 && F->IsFoe();
	const bool bCritical = F->IsFoe() && (bCounter || FMath::FRand() < (bThird ? .22f : .07f));
	CounterTime = bCounter ? 0 : CounterTime;
	const float Blow = (bThird ? 20 : bDown ? 15 : 11) * Kind().Claws * (Has(TEXT("Claws")) ? 1.25f : 1) * (bCritical ? 1.8f : 1) * (Treat == ETreat::Tteokbokki ? 1.35f : 1);
	if (F->IsFoe() && F->Health <= Blow && (F->bBoss || FinishRest <= 0))
	{
		bool bLast = true;
		for (const AFolk* O : Town->Folk)
		{
			bLast &= !IsValid(O) || O == F || !O->IsFoe() || O->IsDown() || O->Mind != EMind::Fight || FVector::Dist(O->GetActorLocation(), GetActorLocation()) > 1800;
		}
		if (bLast)
		{
			BeginFinish(F);
			return;
		}
	}
	const float Lift = bThird ? (Has(TEXT("Heavy")) ? 780 : 620) : bDown ? -700 : bCritical ? 260 : 90;
	F->Hurt(Blow, Dir * (bCounter ? 620 : bThird ? 230 : bDown ? 420 : 210) * (bCritical ? 1.35f : 1) + FVector(0, 0, Lift), this);
	F->Squash(bDown ? -.3f : bThird ? .3f : -.18f);
	Shake(bCritical ? .4f : bThird || bDown ? .3f : .14f);
	if (bThird || bDown || bCritical)
	{
		// A click, a body and a thump, so that it sounds as heavy as it looks
		NLSound::At(this, "Crack", At, .35f, FMath::FRandRange(1.1f, 1.35f));
		NLSound::At(this, "Boom", At, bCritical ? .4f : .24f, FMath::FRandRange(1.5f, 1.8f));
	}
	if (Fx)
	{
		Fx->Star(At, bCritical ? 120 : bThird || bDown ? 95 : 58, bCounter ? Hue::Pink : bCritical ? Hue::Coral : Hue::Gold);
		static const TCHAR* Quick[] = { TEXT("PAF!"), TEXT("TAP!"), TEXT("SWISH!") };
		static const TCHAR* Ends[] = { TEXT("PAW PUNCH!"), TEXT("SOFT PAW, HARD HIT!"), TEXT("ONE-TWO-MEOW!") };
		const FVector Over = At + FVector(0, 0, 55) + GetActorRightVector() * FMath::FRandRange(-45.f, 45.f);
		if (bCounter) { Fx->Word(TEXT("PAYBACK!"), Over, 86, Hue::Pink, .9f, true); }
		else if (bCritical) { Fx->Word(TEXT("KAPOW!"), Over, 84, Hue::Coral, .8f); }
		else if (bDown) { Fx->Word(TEXT("DOWN, KITTY!"), Over, 66, Hue::Gold, .7f); }
		else if (bThird) { Fx->Word(Ends[FMath::RandHelper(UE_ARRAY_COUNT(Ends))], Over, 68, Hue::Gold, .75f); }
		else { Fx->Word(Quick[FMath::RandHelper(UE_ARRAY_COUNT(Quick))], Over, 36, Hue::Cream, .4f); }
		if (bCritical) { Fx->Focus(F->GetActorLocation(), .45f, bCounter ? .8f : .6f); }
	}
	if (!(bCritical && ActionShot(F, .5f, .2f, bCounter ? 5 : 9)) && CineTime <= 0)
	{
		SlowTime(.05f, bCritical ? .13f : bThird || bDown ? .09f : .045f);
	}
	for (int32 i = 0; i < 4; ++i)
	{
		ACity::Get(this)->Puff(At, FLinearColor(1, .85f, .45f), .45f, FMath::VRand() * 260);
	}
}

void APlayerCat::BeginFinish(AFolk* F)
{
	Victim = F;
	FinishWay = (F->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	FinishFrom = GetActorLocation();
	FinishAge = FinishReal = FinishBeat = 0;
	Kneads = 0;
	bFinishHit = false;
	FinishRest = 14;
	StrikeTime = 0;
	F->Daze(5);
	FHitResult Wall;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatFinish), false, this);
	Q.AddIgnoredActor(F);
	const FVector From = F->GetActorLocation() + FVector(0, 0, 20);
	const bool bWall = GetWorld()->SweepSingleByChannel(Wall, From, From + FinishWay * 560, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(22), Q) && FMath::Abs(Wall.ImpactNormal.Z) < .3f && (Wall.ImpactNormal | FinishWay) < -.5f;
	const bool bAir = GetCharacterMovement()->IsFalling() || F->GetCharacterMovement()->IsFalling();
	Finish = bWall ? EFinish::Wall : bAir ? EFinish::Air : EFinish::Biscuits;
	Finish = WantFinish ? EFinish(WantFinish) : Finish;
	WantFinish = 0;
	NLSound::Play(this, "Crack", .5f, 1.2f);
	NLSound::Play(this, "Slow", .5f);
	if (UFx* Fx = UFx::Get(this)) { Fx->Star((F->GetActorLocation() + GetActorLocation()) / 2 + FVector(0, 0, 25), 90, Hue::Gold); }
	if (Finish == EFinish::Wall)
	{
		Act("Slam", 1.2f);
		F->Act("Hurt", .5f, 2);
		F->LaunchCharacter(FinishWay * 1700 + FVector(0, 0, 220), true, true);
		F->Squash(.4f);
		AimShot(42, 1.5f, 4, F);
		CinePitch = -7;
		CineZoom = 1.05f;
	}
	else if (Finish == EFinish::Air)
	{
		F->Act("Hurt", .5f, 2);
		F->LaunchCharacter(FinishWay * 60 + FVector(0, 0, 820), true, true);
		Act("Jump", 1.4f);
		AimShot(34, 1.4f, 4, F);
		CinePitch = 12;
		CineZoom = .95f;
	}
	else
	{
		F->GetCharacterMovement()->StopMovementImmediately();
		F->Act("Knockout", 1.5f, 9);
		F->HopTime = 4; // So that nobody pushes the two of them apart
		Act("Jump", 1.6f);
		AimShot(44, 1.9f, 4, F);
		CinePitch = -13;
		CineZoom = .82f;
		CineFov = 66;
		CineAt = FinishWay * 70 - FVector(0, 0, 62); // Both of them, and the one underneath most of all
	}
	SlowTime(.05f, .1f);
}

/** Runs on the game's clock, so slow motion stretches it like everything else. */
void APlayerCat::TickFinish(float DeltaSeconds)
{
	AFolk* F = Victim;
	UFx* Fx = UFx::Get(this);
	FinishAge += DeltaSeconds;
	FinishReal += FApp::GetDeltaTime();
	HurtSafe = .4f;
	if (!IsValid(F) || F->IsDown() || Car || bFrozen || IsKnockedOut() || FinishReal > 5)
	{
		EndFinish(FVector::ZeroVector);
		return;
	}
	auto Land = [&](const TCHAR* Line, FVector Where, float Slow)
	{
		bFinishHit = true;
		FinishBeat = FinishAge;
		NLSound::At(this, "Hit#", Where, 1, .75f);
		NLSound::At(this, "Crack", Where, .8f, .8f);
		NLSound::At(this, "Boom", Where, .7f, 1.1f);
		Shake(.55f);
		SlowTime(bActionOn ? .1f : .05f, bActionOn ? Slow : .14f);
		if (Fx)
		{
			Fx->Impact();
			Fx->Star(Where, 190, Hue::Gold);
			Fx->Focus(Where, .7f, 1);
			Fx->Word(Line, Where + FVector(0, 0, 95), 104, Hue::Coral, 1.25f, true);
		}
		for (int32 i = 0; i < 10; ++i) { ACity::Get(this)->Puff(Where, FLinearColor(.85f, .8f, .7f), .8f, FMath::VRand() * 420); }
	};
	const FVector P = GetActorLocation(), At = F->GetActorLocation();
	if (Finish == EFinish::Wall)
	{
		CineAt = FMath::VInterpTo(CineAt, ((At - P) * .55f).GetClampedToMaxSize(300), FApp::GetDeltaTime(), 9); // The camera goes along with whoever is flying
		if (!bFinishHit && FinishAge > .05f && (F->GetVelocity().Size2D() < 700 || FinishAge > .7f))
		{
			F->GetCharacterMovement()->StopMovementImmediately();
			F->GetCharacterMovement()->SetMovementMode(MOVE_Flying); // Stuck there like a poster
			F->SetActorRotation((-FinishWay).Rotation());
			F->Squash(-.45f);
			Land(TEXT("WALL SLAM!"), At + FinishWay * 25 + FVector(0, 0, 20), .7f);
		}
		if (bFinishHit && FinishAge > FinishBeat + .5f)
		{
			EndFinish(-FinishWay * 90);
		}
	}
	else if (Finish == EFinish::Air)
	{
		if (Kneads == 0 && FinishAge > .10f)
		{
			Kneads = 1;
			SetActorRotation(FinishWay.Rotation());
			LaunchCharacter((At - P).GetSafeNormal2D() * FMath::Clamp(((At - P).Size2D() - 95) * 3, 0., 500.) + FVector(0, 0, 800), true, true);
			Act("SwipeR", .8f, .5f);
			Squash(.35f);
			if (Fx) { Fx->Slash(this, "fpaw_r", .3f, Hue::Gold, 1.4f, true); }
		}
		if (!bFinishHit && FinishAge > .40f)
		{
			Act("SwipeL", 1.3f);
			SmearPaw(-1);
			if (Fx) { Fx->Slash(this, "fpaw_l", .13f, Hue::Coral, 1.6f, true); }
			F->LaunchCharacter(FinishWay * 330 + FVector(0, 0, 420), true, true);
			F->Squash(.4f);
			Land(TEXT("UPPERCAT!"), (P + At) / 2 + FVector(0, 0, 20), .7f);
		}
		if (bFinishHit && FinishAge > FinishBeat + .45f)
		{
			EndFinish(FinishWay * 260 - FVector(0, 0, 500));
		}
	}
	else
	{
		// Up on top, and then what every cat does on something soft
		const float S = F->GetActorScale3D().Z, Up = FMath::Clamp(FinishAge / .32f, 0.f, 1.f);
		const FVector Top = At + FVector(0, 0, 24 * S + 18);
		if (!bFinishHit || FinishAge < FinishBeat + .3f)
		{
			GetCharacterMovement()->SetMovementMode(MOVE_Flying);
			GetCharacterMovement()->StopMovementImmediately();
			const float Hop = bFinishHit ? 0 : FinishAge > 1.12f ? FMath::Sin(FMath::Clamp((FinishAge - 1.12f) / .28f, 0.f, 1.f) * PI) * 70 : FMath::Sin(Up * PI) * 90;
			SetActorLocation(FMath::Lerp(FinishFrom, Top, FMath::SmoothStep(0.f, 1.f, Up)) + FVector(0, 0, Hop));
		}
		if (Kneads < 7 && FinishAge > .36f + Kneads * .105f)
		{
			Act(Kneads & 1 ? "SwipeL" : "SwipeR", 2.6f);
			SmearPaw(Kneads & 1 ? -1 : 1);
			F->Squash(-.3f);
			Squash(-.1f);
			NLSound::At(this, "Hit#", At, .45f, 1.3f + Kneads * .06f);
			if (Fx)
			{
				const FVector Spot0 = At + FRotator(0, Kneads * 137.f, 0).Vector() * 45 + FVector(0, 0, 60);
				Fx->Star(Spot0, 40, Hue::Pink);
				if (Kneads % 2 == 0) { Fx->Word(TEXT("SQUISH"), Spot0 + FVector(0, 0, 30), 38, Hue::Pink, .45f); }
			}
			++Kneads;
		}
		if (Kneads == 7 && FinishAge > 1.12f)
		{
			++Kneads;
			Act("Slam", 1.15f);
		}
		if (!bFinishHit && FinishAge > 1.39f)
		{
			F->Squash(-.5f);
			Land(TEXT("DEADLY BISCUITS!"), At + FVector(0, 0, 15), .65f);
		}
		if (bFinishHit && FinishAge > FinishBeat + .32f)
		{
			EndFinish(FVector::ZeroVector);
			LaunchCharacter(-FinishWay * 330 + FVector(0, 0, 420), true, true);
			Act("Jump");
		}
	}
}

void APlayerCat::EndFinish(FVector Push)
{
	AFolk* F = Victim;
	Finish = EFinish::None;
	Victim = nullptr;
	HurtSafe = .8f;
	if (!Car && GetCharacterMovement()->MovementMode == MOVE_Flying)
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	}
	if (IsValid(F) && !F->IsDown())
	{
		F->HopTime = 0;
		F->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		F->Hurt(9999, Push, this, true);
	}
}

bool APlayerCat::FindWall(FHitResult& Hit, float Height, float Reach) const
{
	const FVector Dir = bClimbing ? -WallNormal : (Input.Move.IsNearlyZero() ? GetActorForwardVector() : WishDirection().GetSafeNormal());
	const FVector From = GetActorLocation() + FVector(0, 0, Height);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatWall), false, this);
	return GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * Reach, ECC_WorldStatic, Q) && FMath::Abs(Hit.ImpactNormal.Z) < 0.35f
		&& Hit.GetComponent() && Hit.GetComponent()->GetCollisionProfileName() != "InvisibleWall"; // The edge of the map is not for climbing
}

/** Hops onto a ledge when the wall ends just above the cat. */
bool APlayerCat::TryVault()
{
	FHitResult Hit;
	if (FindWall(Hit, 62, 75))
	{
		return false;
	}
	const FVector Dir = bClimbing ? -WallNormal : WishDirection().GetSafeNormal();
	const FVector Over = GetActorLocation() + Dir * 62;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatVault), false, this);
	const FCollisionShape Body = FCollisionShape::MakeSphere(22);
	if (!GetWorld()->SweepSingleByChannel(Hit, Over + FVector(0, 0, 120), Over - FVector(0, 0, 45), FQuat::Identity, ECC_WorldStatic, Body, Q)
		|| Hit.bStartPenetrating || Hit.ImpactNormal.Z < 0.7f)
	{
		return false;
	}
	BeginVault(FVector(Over.X, Over.Y, Hit.ImpactPoint.Z), Dir, 0);
	return true;
}

/** Swings around a cornice, awning or balcony that juts out above the cat. */
bool APlayerCat::TryOverhang()
{
	// As wide as the cat, or a narrow ledge stops the climb without being found
	FHitResult Lip, Top;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatOverhang), false, this);
	const FVector P = GetActorLocation();
	const FCollisionShape Body = FCollisionShape::MakeSphere(20);
	if (!GetWorld()->SweepSingleByChannel(Lip, P, P + FVector(0, 0, 70), FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(GetCapsuleComponent()->GetScaledCapsuleRadius() - 1), Q))
	{
		return false;
	}
	// Look down onto the lip from above. A solid hit there means it is too thick to pass.
	// First onto a roof beyond the wall, then onto an awning or balcony in front of it.
	// A second look further in, for a parapet whose edge lies right below the first one.
	for (const float Out : { -25.f, -42.f, 12.f })
	{
		const FVector Over = P + WallNormal * Out;
		if (GetWorld()->SweepSingleByChannel(Top, Over + FVector(0, 0, 280), Over + FVector(0, 0, 40), FQuat::Identity, ECC_WorldStatic, Body, Q)
			&& !Top.bStartPenetrating && Top.ImpactNormal.Z > 0.7f)
		{
			BeginVault(FVector(Over.X, Over.Y, Top.ImpactPoint.Z), -WallNormal, Out < 0 ? 85 : 110);
			return true;
		}
	}
	return false;
}

void APlayerCat::BeginVault(FVector Target, FVector Dir, float Bulge)
{
	VaultFrom = GetActorLocation();
	VaultTo = Target + FVector(0, 0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2);
	VaultBulge = Bulge;
	VaultTime = Tune::VaultDuration;
	bClimbing = false;
	SetActorRotation(Dir.Rotation());
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetCharacterMovement()->StopMovementImmediately();
	Act("Pounce", 1.6f, Tune::VaultDuration);
}

void APlayerCat::StartClimb(const FHitResult& Wall)
{
	bClimbing = true;
	WallNormal = Wall.ImpactNormal.GetSafeNormal2D();
	GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	GetCharacterMovement()->StopMovementImmediately();
	ActTime = 0;
}

void APlayerCat::StopClimb(FVector Push)
{
	bClimbing = false;
	ClimbCooldown = 0.35f;
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	GetCharacterMovement()->Velocity = Push;
}

void APlayerCat::TickClimb(float DeltaSeconds)
{
	FHitResult Wall;
	const bool bWall = FindWall(Wall, 10, 85);
	if (Input.Move.Y > 0.1f && (TryVault() || TryOverhang()))
	{
		return;
	}
	if (!bWall)
	{
		StopClimb(FVector::ZeroVector);
		return;
	}
	WallNormal = Wall.ImpactNormal.GetSafeNormal2D();
	const FRotator Facing = (-WallNormal).Rotation();
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), Facing, DeltaSeconds, 16));
	if (Input.bJump)
	{
		SetActorRotation(WallNormal.Rotation());
		StopClimb(WallNormal * 560 + FVector(0, 0, 620));
		Act("Jump");
		return;
	}
	const bool bMoving = !Input.Move.IsNearlyZero(0.1f);
	const bool bRun = AbilityTime > 0 && CatIndex == 5;
	Stamina = FMath::Clamp(Stamina + (bRun ? 0.f : bMoving ? -Tune::ClimbCost / Kind().Climb : Tune::HangGain) * DeltaSeconds, 0.f, MaxStamina);
	if (Stamina <= 0 || Input.bSneak)
	{
		StopClimb(WallNormal * 120);
		return;
	}
	const FVector Right = FVector::CrossProduct(FVector::UpVector, -WallNormal);
	const FVector Slide = (FVector::UpVector * Input.Move.Y + Right * Input.Move.X * 0.8f) * Tune::ClimbSpeed * Kind().Climb * (bRun ? 2.4f : 1);
	// Stay a constant distance from the wall
	float Gap = Wall.Distance - 40;
	FHitResult Ahead;
	if (Input.Move.Y > 0.1f && FindWall(Ahead, 62, 75) && !Ahead.bStartPenetrating && Ahead.Distance > 5 && Ahead.Distance < Wall.Distance - 3)
	{
		Gap = FMath::Max(Ahead.Distance - 40, -32.f); // The wall comes forward above, under a gable for instance: lean out and climb on past it
	}
	FHitResult Block;
	SetActorLocation(GetActorLocation() + Slide * DeltaSeconds, true, &Block);
	// A move of its own: a ledge that stops the cat from getting closer must not stop it from climbing on
	SetActorLocation(GetActorLocation() - WallNormal * Gap * FMath::Min(1.f, DeltaSeconds * 12), true);
	if (Block.bBlockingHit && Block.ImpactNormal.Z > 0.7f && Input.Move.Y < -0.1f)
	{
		StopClimb(FVector::ZeroVector);
	}
}

void APlayerCat::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	if (FallSpeed > 500)
	{
		NLSound::At(this, "Land", GetActorLocation(), FMath::Clamp(FallSpeed / 1800, .25f, .9f));
		for (int32 i = 0; i < 5; ++i)
		{
			ACity::Get(this)->Puff(GetActorLocation() - FVector(0, 0, 40), FLinearColor(.75f, .7f, .62f), .5f, FRotator(0, i * 72, 0).Vector() * 220);
		}
		Act("Land", FallSpeed > 1100 ? 0.8f : 1.5f);
	}
}

void APlayerCat::ChooseMove(float DeltaSeconds)
{
	if (Car)
	{
		Anim()->Play("Drive", 0.15f);
		return;
	}
	if (bClimbing)
	{
		const float Rate = Input.Move.IsNearlyZero(0.1f) ? 0 : (Input.Move.Y < -0.1f ? -1.1f : 1.35f);
		Anim()->Play("Climb", 0.12f, Rate);
		return;
	}
	if (GetCharacterMovement()->IsFalling())
	{
		Anim()->Play("Fall", 0.2f);
		return;
	}
	ChooseGroundMove(Super::GetVelocity().Size2D(), IsSneaking());
}

void APlayerCat::TickCamera(float DeltaSeconds)
{
	const float Real = FApp::GetDeltaTime();
	CameraYaw += Input.Look.X;
	CameraPitch = FMath::Clamp(CameraPitch + Input.Look.Y, -70.f, 38.f);
	IdleLook = Input.Look.IsNearlyZero(.01f) ? IdleLook + Real : 0;
	if (Car && IdleLook > .9f && FMath::Abs(Car->Forward()) > 260)
	{
		// Swing round behind the car when the player leaves the camera alone
		const float Behind = Car->GetActorRotation().Yaw + (Car->Forward() < 0 ? 180 : 0);
		CameraYaw += FMath::FindDeltaAngleDegrees(CameraYaw, Behind) * FMath::Min(1.f, Real * 2.6f);
		CameraPitch = FMath::FInterpTo(CameraPitch, -13, Real, 1.6f);
	}
	const float Wobble = bShakeOn ? Trauma * Trauma : 0;
	const float T = GetWorld()->GetRealTimeSeconds() * 26;
	// Action shots ease in and out in real time, because sudden turns make people queasy
	CineTime -= Real;
	CineRest -= Real;
	CineBlend = FMath::FInterpTo(CineBlend, CineTime > 0 ? 1.f : 0.f, Real, CineTime > 0 ? 9 : 5);
	const float Cine = FMath::SmoothStep(0.f, 1.f, CineBlend);
	Arm->TargetOffset = CineAt * Cine;
	if (const UFx* Fx = UFx::Get(this))
	{
		// The stark picture on the last blow: no colour and hard shadows, for five frames
		FPostProcessSettings& Look = Camera->PostProcessSettings;
		Look.bOverride_ColorSaturation = Look.bOverride_ColorContrast = Fx->Stark() > 0;
		Look.ColorSaturation = FVector4(1, 1, 1, 0);
		Look.ColorContrast = FVector4(1, 1, 1, 2.6f);
	}
	Arm->SetWorldRotation(FRotator(FMath::Lerp(CameraPitch, CinePitch, Cine) + Wobble * 3.2f * FMath::PerlinNoise1D(T), CameraYaw + CineTurn * Cine + Wobble * 3.2f * FMath::PerlinNoise1D(T + 90), Wobble * 2.5f * FMath::PerlinNoise1D(T + 40)));
	ClearView(Real);
	const float Speed = GetVelocity().Size();
	const float Reach = Car ? Car->Length * 1.55f + 90 : bAiming ? 185 : IsSneaking() ? 300 : bClimbing ? 440 : 380;
	ArmLength = FMath::FInterpTo(ArmLength, Reach, DeltaSeconds, bAiming ? 10 : 4);
	Arm->TargetArmLength = ArmLength * FMath::Lerp(1.f, CineZoom, Cine);
	Arm->SocketOffset = FMath::VInterpTo(Arm->SocketOffset, bAiming ? FVector(0, 62, 26) : Car ? FVector(0, 0, 90) : FVector::ZeroVector, DeltaSeconds, 9);
	Arm->CameraLagSpeed = Car ? 22 : 14;
	const float Fov = CineTime > 0 && CineFov > 0 ? CineFov : Car ? FMath::GetMappedRangeValueClamped(FVector2D(300, 2300), FVector2D(78, 96), Speed) : bAiming ? 66 : Speed > 620 ? 88 : 78;
	Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, Fov, DeltaSeconds, bAiming ? 10 : 5));
}

/** Whoever is between the camera and the player turns to dots, and so does the player when a wall squeezes the camera close. */
void APlayerCat::ClearView(float Dt)
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	const bool bMine = PC && PC->GetViewTarget() == this;
	const FVector Eye = Camera->GetComponentLocation(), Me = Spot() + FVector(0, 0, 20);
	FBall Q[3];
	for (AFolk* F : ATown::Get(this)->Folk)
	{
		if (!IsValid(F) || (F->GetFade() == 1 && (!bMine || F->IsHidden() || FVector::DistSquared(F->GetActorLocation(), Eye) > FMath::Square(900))))
		{
			continue;
		}
		float Want = 1;
		F->Balls(Q);
		for (const FBall& B : Q)
		{
			const FVector On = FMath::ClosestPointOnSegment(B.At, Eye, Me);
			if (bMine && !F->Ride && FVector::Dist(On, Me) > 70)
			{
				Want = FMath::Min(Want, FMath::GetMappedRangeValueClamped(FVector2D(2, 24), FVector2D(.16f, 1), FVector::Dist(On, B.At) - B.R));
			}
			Want = bMine ? FMath::Min(Want, FMath::GetMappedRangeValueClamped(FVector2D(35, 125), FVector2D(0, 1), FVector::Dist(Eye, B.At) - B.R)) : Want;
		}
		F->SetFade(FMath::FInterpConstantTo(F->GetFade(), Want, Dt, 6));
	}
	float Near = 1e4f;
	Balls(Q);
	for (const FBall& B : Q) { Near = FMath::Min(Near, float(FVector::Dist(Eye, B.At)) - B.R); }
	const float Want = Car || !bMine ? 1 : FMath::GetMappedRangeValueClamped(FVector2D(12, 55), FVector2D(0, 1), Near);
	SetFade(FMath::FInterpConstantTo(GetFade(), Want, Dt, 7));
	GetMesh()->SetOwnerNoSee(GetFade() < .04f);
	for (UStaticMeshComponent* C : Clothes) { C->SetOwnerNoSee(GetFade() < .6f); }
}

// ------------------------------------------------------------- health, cars and gadgets

const FCatKind& APlayerCat::Kind() const
{
	return CatKinds[CatIndex];
}

FVector APlayerCat::Spot() const
{
	return Car ? Car->GetActorLocation() : GetActorLocation();
}

FVector APlayerCat::GetVelocity() const
{
	return Car ? Car->Velocity : Super::GetVelocity();
}

void APlayerCat::SetCat(int32 Index)
{
	CatIndex = FMath::Clamp(Index, 0, 5);
	SetSpecies(Kind().Name);
	const float Part = Health / MaxHealth;
	MaxHealth = 100 * Kind().Health;
	Health = MaxHealth * Part;
	AbilityTime = 0;
	Dress(TArray<FString>(Worn));
}

void APlayerCat::Dress(const TArray<FString>& Names)
{
	// The clothes fit Biscuit. The others have bigger or smaller heads and very different necks
	static const float Heads[] = { 1, 1.12f, 1, 1.13f, .93f, .91f }, Necks[] = { 1, 2.02f, .97f, 2.12f, .90f, .78f };
	Worn = Names;
	Worn.SetNum(Clothes.Num());
	const USkeletalMesh* Body = GetMesh()->GetSkeletalMeshAsset();
	for (int32 i = 0; Body && i < Clothes.Num(); ++i)
	{
		UStaticMeshComponent* C = Clothes[i];
		C->SetStaticMesh(Worn[i].IsEmpty() ? nullptr : ACity::Kit(Worn[i]));
		const FName Bone = i < 2 ? "head" : "neck";
		const float H = Heads[CatIndex], N = Necks[CatIndex];
		const FTransform Fit = i < 2 ? FTransform(FRotator::ZeroRotator, FVector(50, 0, 80), FVector(H))
			: FTransform(FRotator(45, 0, 0), FVector(33.5f, 0, 67.5f), FVector(FMath::Sqrt(N), N, N));
		C->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, Bone);
		C->SetRelativeTransform(Fit.GetRelativeTransform(Rest(Bone))); // The clothes were drawn for the pose at rest
	}
}

void APlayerCat::SlowTime(float Scale, float Seconds, bool bNotMe)
{
	UGameplayStatics::SetGlobalTimeDilation(this, Scale);
	SlowScale = Scale;
	SlowLeft = SlowLength = Seconds;
	bSlowNotMe = bNotMe;
	CustomTimeDilation = bNotMe ? FMath::Min(2.4f, 1 / Scale) : 1;
}

bool APlayerCat::ActionShot(const AActor* At, float Seconds, float Slow, float Rest)
{
	if (!bActionOn || CineRest > 0 || bFrozen || IsKnockedOut())
	{
		return false;
	}
	AimShot(Car ? 38 : 52, Seconds, Rest, At);
	SlowTime(Slow, Seconds);
	NLSound::Play(this, "Slow", .5f);
	return true;
}

/** Swings the camera to whichever side has more room, and never far enough to lose track of which way is forward. */
void APlayerCat::AimShot(float Turn, float Seconds, float Rest, const AActor* At)
{
	if (!bActionOn)
	{
		return;
	}
	const FVector P = Spot() + FVector(0, 0, 40);
	float Room[2];
	for (int32 i = 0; i < 2; ++i)
	{
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CatAction), false, this);
		Q.AddIgnoredActor(Car);
		const FVector To = P - FRotator(-8, CameraYaw + (i ? -Turn : Turn), 0).Vector() * 500;
		Room[i] = GetWorld()->LineTraceSingleByChannel(Hit, P, To, ECC_WorldStatic, Q) ? Hit.Distance : 500;
	}
	CineTurn = Room[0] >= Room[1] ? Turn : -Turn;
	CineTime = Seconds;
	CineRest = Rest;
	CineAt = At ? (At->GetActorLocation() - Spot()) * .35f : FVector::ZeroVector;
	CineAt = CineAt.GetClampedToMaxSize(120);
	CinePitch = FMath::Clamp(CameraPitch, -14.f, -5.f);
	CineZoom = Car ? .85f : .72f;
	CineFov = 0;
}

void APlayerCat::Hurt(float Amount, FVector Push, AActor* By)
{
	if (bFrozen || IsKnockedOut())
	{
		return;
	}
	if (DodgeTime > 0 && By)
	{
		// Any dodge avoids the blow. One in the last third of a second slows everybody else down and readies a counter
		if (!bDodged && DodgeAge < (Has(TEXT("Quick")) ? .51f : .34f))
		{
			bDodged = true;
			CounterTime = 2.5f;
			ActionShot(By, .5f, .2f, 6);
			SlowTime(.2f, 1.1f, true);
			Stamina = FMath::Min(MaxStamina, Stamina + 25);
			NLSound::Play(this, "Slow", .7f);
			if (UFx* Fx = UFx::Get(this))
			{
				Fx->Ghosts(this, 4, .06f, Hue::Mint, Hue::Pink);
				Fx->Focus(GetActorLocation(), .5f, .55f);
				Fx->Word(TEXT("MISSED ME!"), GetActorLocation() + FVector(0, 0, 85), 78, Hue::Teal, .95f, true);
			}
		}
		return;
	}
	if (HurtSafe > 0)
	{
		return;
	}
	Health -= Amount * (Car ? .5f : 1) * (ANLGame::Get(this)->Prefs->bGentle ? .4f : 1) * (Has(TEXT("Collar")) ? .75f : 1);
	HurtTime = 0;
	HurtSafe = .6f;
	Squash(-.25f);
	Shake(.4f);
	NLSound::Play(this, "Hit#", .8f, .85f);
	if (Amount > 7) { NLSound::Voice(this, TEXT("You"), TEXT("Hurt"), GetActorLocation(), .7f); }
	if (!Car)
	{
		if (bClimbing)
		{
			StopClimb(WallNormal * 120);
		}
		bBoxed = false;
		BoxMesh->SetVisibility(false);
		LaunchCharacter(Push, true, true);
		if (Amount > 7)
		{
			Act("Hurt", 1.6f);
		}
	}
	if (Health <= 0)
	{
		Health = 0;
		LeaveCar();
		VaultTime = 0;
		OutTime = 2.6f;
		Act("Knockout", 1, 9);
		SlowTime(.35f, .8f);
		NLSound::Play(this, "Lose", .8f);
	}
}

void APlayerCat::Revive()
{
	OutTime = 0;
	ActTime = 0;
	Health = MaxHealth;
	Stamina = MaxStamina;
	HurtSafe = 1.5f;
	UGameplayStatics::SetGlobalTimeDilation(this, 1);
	CustomTimeDilation = 1;
	SlowLeft = 0;
}

void APlayerCat::Place(FVector At, float Yaw)
{
	if (IsFinishing()) { EndFinish(FVector::ZeroVector); }
	LeaveCar();
	bClimbing = false;
	VaultTime = 0;
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	SetActorLocationAndRotation(At, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	CameraYaw = Yaw;
	CameraPitch = -14;
}

void APlayerCat::Knocked(AFolk* Who)
{
	++Defeated;
	if (Has(TEXT("Snack")) && Who->IsFoe() && !IsKnockedOut())
	{
		Health = FMath::Min(MaxHealth, Health + 12);
	}
	if (Who->Bounty > 0)
	{
		ANLGame::Get(this)->Earn(Who->Bounty + FMath::RandHelper(8));
	}
	for (int32 i = 0; i < 6; ++i)
	{
		ACity::Get(this)->Puff(Who->GetActorLocation(), FLinearColor(1, .9f, .5f), .6f, FMath::VRand() * 320);
	}
}

void APlayerCat::Bill(int32 Dollars)
{
	if (Dollars <= 0)
	{
		return;
	}
	Damage += Dollars;
	++Broken;
	NLSound::At(this, Dollars == 45 ? "Smash" : "Crack", Spot() + GetActorForwardVector() * 80, .8f);
	ATown::Get(this)->Crime(Spot(), .2f);
	ATown::Get(this)->Noise(Spot(), 1500);
}

void APlayerCat::EnterCar(ACar* InCar, bool bCrime)
{
	if (Car || !InCar || InCar->IsWreck())
	{
		return;
	}
	ATown* Town = ATown::Get(this);
	if (bClimbing)
	{
		StopClimb(FVector::ZeroVector);
	}
	bBoxed = bAiming = false;
	BoxMesh->SetVisibility(false);
	if (InCar->bTraffic || InCar->bCop)
	{
		// Out you come
		const FVector Door = InCar->DoorSpot();
		AFolk* Out = Town->AddFolk(InCar->bCop ? "PoliceDog" : "TownCat", InCar->bCop ? ESide::Police : ESide::Civilian, Door, InCar->GetActorRotation().Yaw);
		if (!InCar->bCop)
		{
			Out->Scare(InCar->GetActorLocation());
			Out->Say(TEXT("My car!"));
		}
	}
	const bool bStolen = !InCar->bOwned && bCrime;
	const float Severity = InCar->bCop ? 1.6f : .8f;
	InCar->bTraffic = InCar->bCop = false;
	InCar->bSiren = false;
	Car = InCar;
	Car->Driver = this;
	Car->Grip = Kind().Drive;
	TakeSeat(Car, 1, true); // Out of sight in a closed car, but the camera hangs on it
	GetMesh()->SetVisibility(Car->bOpenTop, true);
	ActTime = 0;
	NLSound::At(this, "Click", GetActorLocation(), 1, .6f);
	if (bStolen)
	{
		Town->Crime(Spot(), Severity);
	}
}

void APlayerCat::LeaveCar()
{
	if (!Car)
	{
		return;
	}
	const FVector Door = Car->DoorSpot();
	const FVector Carry = Car->Velocity * .4f;
	Car->Driver = nullptr;
	Car->Pedals = FVector2D::ZeroVector;
	Car->bHandbrake = false;
	const float Yaw = Car->GetActorRotation().Yaw;
	Car = nullptr;
	LeaveSeat();
	SetActorLocationAndRotation(Door, FRotator(0, Yaw, 0), false, nullptr, ETeleportType::TeleportPhysics);
	GetMesh()->SetVisibility(true, true);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	GetCharacterMovement()->Velocity = Carry;
}

void APlayerCat::TickCar(float DeltaSeconds)
{
	if (Car->IsWreck())
	{
		ACar* Old = Car;
		LeaveCar();
		ATown::Get(this)->Breakdown(Old);
		return;
	}
	Car->Pedals = FVector2D(Input.Move.X, FMath::Abs(Input.Gas) > .05f ? Input.Gas : 0);
	Car->bHandbrake = Input.bJumpHeld;
	Car->bBoost = Input.bSprint && Stamina > 1 && Input.Gas > 0;
	Stamina = FMath::Clamp(Stamina + (Car->bBoost ? -16.f : 14.f) * DeltaSeconds, 0.f, MaxStamina);
	if (Input.bMeow)
	{
		Car->Honk();
	}
}

AFolk* APlayerCat::TakedownTarget() const
{
	if (!IsSneaking() && VanishTime <= 0)
	{
		return nullptr;
	}
	AFolk* F = ATown::Get(this)->NearestFoe(GetActorLocation(), 150);
	if (!F || F->bBoss || F->Mind == EMind::Fight || (F->GetActorForwardVector() | (GetActorLocation() - F->GetActorLocation()).GetSafeNormal2D()) > .1f)
	{
		return nullptr;
	}
	return F;
}

void APlayerCat::TickUse()
{
	if (bFrozen)
	{
		return;
	}
	ANLGame* Game = ANLGame::Get(this);
	if (Game->OfferUse(Prompt))
	{
		if (Input.bUse)
		{
			Game->Use();
		}
		return;
	}
	if (Car)
	{
		if (Input.bUse && Car->Velocity.Size2D() < 900)
		{
			LeaveCar();
		}
		return;
	}
	if (TakedownTarget())
	{
		Prompt = KeyName("Claw") + TEXT("  Silent takedown");
		return;
	}
	if (bBoxed)
	{
		Prompt = KeyName("Use") + TEXT("  Leave the box");
		if (Input.bUse)
		{
			bBoxed = false;
			BoxMesh->SetVisibility(false);
		}
		return;
	}
	if (bClimbing)
	{
		return;
	}
	if (ACar* Near = ATown::Get(this)->NearestCar(GetActorLocation(), 130))
	{
		Prompt = KeyName("Use") + (Near->bOwned ? TEXT("  Drive") : Near->bTraffic || Near->bCop ? TEXT("  Commandeer") : TEXT("  Steal"));
		if (Input.bUse && Near->Velocity.Size2D() < 700)
		{
			EnterCar(Near);
		}
		return;
	}
	TArray<FOverlapResult> Found;
	GetWorld()->OverlapMultiByObjectType(Found, GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(ECC_PhysicsBody), FCollisionShape::MakeSphere(95));
	for (const FOverlapResult& R : Found)
	{
		AProp* P = Cast<AProp>(R.GetActor());
		if (P && P->Kind == "CardBox")
		{
			Prompt = KeyName("Use") + TEXT("  Wear the box");
			if (Input.bUse)
			{
				P->Destroy();
				bBoxed = true;
				BoxMesh->SetVisibility(true);
				NLSound::At(this, "Pick", GetActorLocation(), .6f);
			}
			return;
		}
	}
	if (Game->Story->OfferPet(Prompt) && Input.bUse)
	{
		Game->Story->Pet();
	}
}

void APlayerCat::Blast(float Radius, float Blow, float Push)
{
	const FVector P = GetActorLocation();
	ATown* Town = ATown::Get(this);
	const TArray<TObjectPtr<AFolk>> All = Town->Folk;
	for (AFolk* F : All)
	{
		if (IsValid(F) && !F->IsDown() && FVector::Dist(F->GetActorLocation(), P) < Radius)
		{
			F->Hurt(Blow, (F->GetActorLocation() - P).GetSafeNormal2D() * Push + FVector(0, 0, Push * .5f), this, true);
		}
	}
	TArray<FOverlapResult> Found;
	GetWorld()->OverlapMultiByObjectType(Found, P, FQuat::Identity, FCollisionObjectQueryParams(ECC_PhysicsBody), FCollisionShape::MakeSphere(Radius));
	TSet<AActor*> Done;
	for (const FOverlapResult& R : Found)
	{
		if (AProp* Prop = Cast<AProp>(R.GetActor()); Prop && !Done.Contains(Prop))
		{
			Done.Add(Prop);
			Bill(Prop->Hit((Prop->GetActorLocation() - P).GetSafeNormal() * Push + FVector(0, 0, Push * .4f), Blow));
		}
	}
	for (ACar* C : Town->Cars)
	{
		if (IsValid(C) && FVector::Dist(C->GetActorLocation(), P) < Radius + 120)
		{
			C->Velocity += (C->GetActorLocation() - P).GetSafeNormal2D() * Push;
		}
	}
	for (int32 i = 0; i < 18; ++i)
	{
		ACity::Get(this)->Puff(P - FVector(0, 0, 35), FLinearColor(.8f, .74f, .62f), 1.2f, FRotator(0, i * 20, 0).Vector() * 750);
	}
}

void APlayerCat::UseAbility()
{
	if (AbilityWait > 0 || bClimbing != (CatIndex == 5 && bClimbing))
	{
		return;
	}
	AbilityWait = Kind().Cooldown;
	AbilityTime = Kind().Lasts;
	ATown* Town = ATown::Get(this);
	ANLGame::Get(this)->Pop(Kind().Ability);
	switch (CatIndex)
	{
	case 0:
		NLSound::Play(this, "Dodge", .8f, 1.3f);
		break;
	case 1:
		NLSound::Play(this, "Purr", 1);
		Act("Sit", 1, 1.2f);
		for (AFolk* F : Town->Folk)
		{
			if (IsValid(F) && !F->IsDown() && FVector::Dist(F->GetActorLocation(), GetActorLocation()) < 1500)
			{
				F->Calm(Kind().Lasts);
				F->Say(TEXT("Zzz..."), Kind().Lasts);
			}
		}
		break;
	case 2:
		VanishTime = Kind().Lasts;
		GetMesh()->SetRenderInMainPass(false); // Only the shadow stays
		for (int32 i = 0; i < 6; ++i)
		{
			ACity::Get(this)->Puff(GetActorLocation(), FLinearColor(.08f, .04f, .16f), 1.4f, FMath::VRand() * 160);
		}
		NLSound::Play(this, "Slow", .6f, 1.4f);
		break;
	case 3:
		Act("Slam", 1.2f);
		NLSound::At(this, "Boom", GetActorLocation(), .8f, 1.3f);
		Shake(.8f);
		Blast(480, 34, 820);
		break;
	case 4:
		Act("Meow", .8f);
		NLSound::At(this, "Yowl", GetActorLocation(), 1);
		Shake(.4f);
		Blast(850, 10, 300);
		break;
	default:
		Stamina = MaxStamina;
		NLSound::Play(this, "Pick", .8f, .8f);
		break;
	}
}

void APlayerCat::TickGadget(float DeltaSeconds)
{
	if (Input.PickGadget >= 0 && bHas[Input.PickGadget])
	{
		Gadget = Input.PickGadget;
		NLSound::Play(this, "Blip", .7f);
	}
	if (Input.bNextGadget)
	{
		for (int32 i = 1; i <= 4; ++i)
		{
			if (bHas[(Gadget + i) % 4])
			{
				Gadget = (Gadget + i) % 4;
				NLSound::Play(this, "Blip", .7f);
				break;
			}
		}
	}
	bAiming = Input.bAim && bHas[Gadget] && !bClimbing && VaultTime <= 0 && !bBoxed;
	const bool bLaser = bAiming && Gadget == 3;
	Dot->SetVisibility(bLaser);
	DotLight->SetVisibility(bLaser);
	if (!bAiming)
	{
		return;
	}
	const FVector Eye = Camera->GetComponentLocation(), Look = Camera->GetForwardVector();
	SetActorRotation(FMath::RInterpTo(GetActorRotation(), FRotator(0, Look.Rotation().Yaw, 0), DeltaSeconds, 18));
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CatAim), false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look * 6000, bLaser ? ECC_WorldStatic : ECC_Pawn, Q);
	const FVector At = bHit ? Hit.ImpactPoint : Eye + Look * 6000;
	if (bLaser)
	{
		Dot->SetWorldLocation(At + Hit.ImpactNormal * 3);
		for (AFolk* F : ATown::Get(this)->Folk)
		{
			if (IsValid(F) && F->Side != ESide::Friend && F->Mind != EMind::Flee && FVector::Dist(F->GetActorLocation(), At) < 750)
			{
				F->Lure(FVector(At.X, At.Y, F->GetActorLocation().Z), 1.4f);
			}
		}
		return;
	}
	if (Input.bFire && GadgetWait <= 0)
	{
		if (Ammo[Gadget] <= 0)
		{
			GadgetWait = .4f;
			NLSound::Play(this, "Bad", .4f);
			ANLGame::Get(this)->Pop(TEXT("Empty. Mabel sells refills"));
			return;
		}
		--Ammo[Gadget];
		GadgetWait = GadgetKinds[Gadget].Wait * (Gadget == 0 && Has(TEXT("Band")) ? .6f : 1);
		const FVector From = GetActorLocation() + FVector(0, 0, 38) + GetActorForwardVector() * 34;
		const float Speed = Gadget == 0 ? 3600 : Gadget == 1 ? 2100 : 1350;
		const float Time = FVector::Dist(At, From) / Speed;
		const FVector V = (At - From).GetSafeNormal() * Speed + FVector(0, 0, 490 * FMath::Min(Time, .9f) + (Gadget == 2 ? 160 : 0));
		AShot::Fire(this, Gadget == 0 ? "Stone" : Gadget == 1 ? "Hairball" : "Yarn", From, V);
		Act("SwipeR", 1.8f);
		ATown::Get(this)->Noise(GetActorLocation(), Gadget == 0 ? 350 : 800);
	}
}
