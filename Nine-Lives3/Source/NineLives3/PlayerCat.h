#pragma once

#include "CoreMinimal.h"
#include "Cats.h"
#include "Animal.h"
#include "PlayerCat.generated.h"

class ACar;
class AFolk;
class UCameraComponent;
class UPointLightComponent;
class USpringArmComponent;

/** What the player is asking for this frame. The playtest fills this in instead of the keyboard. */
struct FCatInput
{
	FVector2D Move = FVector2D::ZeroVector; // X right, Y forward
	FVector2D Look = FVector2D::ZeroVector;
	bool bJump = false, bJumpHeld = false, bSprint = false, bSneak = false, bAttack = false, bDodge = false, bMeow = false;
	bool bUse = false, bUseHeld = false, bAbility = false, bAim = false, bFire = false, bNextGadget = false;
	int32 PickGadget = -1;
	float Gas = 0; // Driving: 1 forwards, -1 back
};

UCLASS()
class APlayerCat : public AAnimal
{
	GENERATED_BODY()

public:
	APlayerCat();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	bool IsClimbing() const { return bClimbing; }
	bool IsVaulting() const { return VaultTime > 0; }

	// Where the player is, on foot or at the wheel
	FVector Spot() const;
	virtual FVector GetVelocity() const override;
	bool IsUnseen() const { return VanishTime > 0 || (bBoxed && Super::GetVelocity().Size2D() < 25); }
	bool IsSneaking() const { return bBoxed || (Input.bSneak && !Car); }
	bool IsKnockedOut() const { return OutTime > 0; }
	bool IsAiming() const { return bAiming; }
	bool IsUsingAbility() const { return AbilityTime > 0; }
	bool IsDodging() const { return DodgeTime > 0; }
	bool HasCounter() const { return CounterTime > 0; }
	bool IsFinishing() const { return Finish != EFinish::None; }
	/** The self-test asks for a particular last blow: 1 against a wall, 2 in the air, 3 on the ground. */
	void TryFinish(int32 Which) { WantFinish = Which; FinishRest = 0; }
	/** The smith's heavy claws break through even while a boss is winding up. */
	bool BreaksGuard() const { return Combo == 2 && StrikeTime <= 0 && Has(TEXT("Heavy")); }
	/** Where the player wants to go, on the ground. */
	FVector WishDirection() const;

	void SetCat(int32 Index);
	/** Puts clothes on, by the names of their models. An empty name leaves that place bare. */
	void Dress(const TArray<FString>& Names);
	TArray<FString> Worn; // Head, eyes, neck
	void Hurt(float Amount, FVector Push, AActor* By);
	void Knocked(AFolk* Who);
	void Bill(int32 Dollars);
	void Shake(float Amount) { Trauma = FMath::Min(1.f, Trauma + Amount); }
	void EnterCar(ACar* InCar, bool bCrime = true);
	void LeaveCar();
	/** Puts the cat somewhere safe and stops whatever it was doing. */
	void Place(FVector At, float Yaw);
	void Revive();
	/** Up to a fifth of a second is a plain hit stop. Longer moments start slow and run back up to full speed. bNotMe leaves the player quick. */
	void SlowTime(float Scale, float Seconds, bool bNotMe = false);
	/** A short slow-motion close-up from the side. Too soon after the last one, it does nothing. */
	bool ActionShot(const AActor* At, float Seconds, float Slow, float Rest);

	UPROPERTY() TObjectPtr<ACar> Car;
	int32 CatIndex = 0, Gadget = 0;
	int32 Ammo[4] = { 0, 0, 0, 0 };
	bool bHas[4] = { false, false, false, false };
	float Health = 100, MaxHealth = 100, AbilityWait = 0;
	bool bFrozen = false; // A cutscene or menu has control
	bool bBoxed = false;
	int32 Broken = 0, ShotBreaks = 0, Defeated = 0, Takedowns = 0;
	FVector LastBlast = FVector::ZeroVector;
	double BlastTime = -10;
	float OutTime = 0, HurtTime = 0, VanishTime = 0;
	float LookSpeed = 1;
	bool bInvertY = false, bShakeOn = true, bActionOn = true;
	FString Prompt;

	FCatInput Input;
	bool bScripted = false;
	float Stamina = 100, MaxStamina = 100;
	ETreat Treat = ETreat::None;
	float TreatTime = 0;
	int32 Damage = 0; // Dollars of other people's property
	float CameraYaw = 0, CameraPitch = -14;

protected:
	virtual void ChooseMove(float DeltaSeconds) override;

private:
	void ReadKeys();
	void TickCar(float DeltaSeconds);
	void TickGadget(float DeltaSeconds);
	void TickUse();
	void UseAbility();
	void Blast(float Radius, float Damage, float Push);
	AFolk* TakedownTarget() const;
	void TickCamera(float DeltaSeconds);
	void TickGround(float DeltaSeconds);
	void TickClimb(float DeltaSeconds);
	bool FindWall(FHitResult& Hit, float Height, float Reach) const;
	bool TryVault();
	bool TryOverhang();
	void BeginVault(FVector Target, FVector Dir, float Bulge);
	void StartClimb(const FHitResult& Wall);
	void StopClimb(FVector Push);
	void Jump_();
	void Attack();
	void Strike();
	void Claw(AFolk* F);
	bool Has(const TCHAR* Upgrade) const;
	void AimShot(float Turn, float Seconds, float Rest, const AActor* At);
	/** The last blow of a fight is a little scene of its own. Which one depends on where the enemy stands. */
	enum class EFinish : uint8 { None, Wall, Air, Biscuits };
	void BeginFinish(AFolk* F);
	void TickFinish(float DeltaSeconds);
	void EndFinish(FVector Push);
	EFinish Finish = EFinish::None;
	UPROPERTY() TObjectPtr<AFolk> Victim;
	FVector FinishWay = FVector::ForwardVector, FinishFrom = FVector::ZeroVector;
	float FinishAge = 0, FinishBeat = 0, FinishRest = 0, FinishReal = 0;
	int32 Kneads = 0, WantFinish = 0;
	bool bFinishHit = false;
	float SlowScale = 1, SlowLength = 1, AttackWait = 0, DodgeAge = 9;
	bool bSlowNotMe = false;
	float CinePitch = -10, CineZoom = .72f, CineFov = 0; // How the current action shot is framed
	void ClearView(float DeltaSeconds);

	UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BoxMesh;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Clothes;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dot;
	UPROPERTY() TObjectPtr<UPointLightComponent> DotLight;
	UPROPERTY() TObjectPtr<AFolk> Marked;
	bool bAiming = false, bDodged = false;
	bool bAirPounced = false; // One pounce for each jump or fall
	float PounceAge = 9, CounterTime = 0; // After a perfect dodge the next blow is critical
	float CineTime = 0, CineBlend = 0, CineTurn = 60, CineRest = 0, ArmLength = 380;
	FVector CineAt = FVector::ZeroVector;
	float AbilityTime = 0, Trauma = 0, DodgeTime = 0, GadgetWait = 0, StepTime = 0, IdleLook = 0, SlowLeft = 0, WaterTime = 0, HurtSafe = 0;
	const struct FCatKind& Kind() const;

	bool bClimbing = false, bWasFalling = false;
	FVector WallNormal = FVector::ZeroVector;
	FVector VaultFrom, VaultTo;
	float VaultBulge = 0, VaultTime = 0, Coyote = 0, JumpBuffer = 0, ClimbCooldown = 0, ComboTime = 0, DodgeCooldown = 0, FallSpeed = 0;
	int32 Combo = 0;
	float StrikeTime = 0;
};
