#pragma once

#include "CoreMinimal.h"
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

	void SetCat(int32 Index);
	void Hurt(float Amount, FVector Push, AActor* By);
	void Knocked(AFolk* Who);
	void Bill(int32 Dollars);
	void Shake(float Amount) { Trauma = FMath::Min(1.f, Trauma + Amount); }
	void EnterCar(ACar* InCar, bool bCrime = true);
	void LeaveCar();
	/** Puts the cat somewhere safe and stops whatever it was doing. */
	void Place(FVector At, float Yaw);
	void Revive();
	void SlowTime(float Scale, float Seconds);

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
	bool bInvertY = false, bShakeOn = true;
	FString Prompt;

	FCatInput Input;
	bool bScripted = false;
	float Stamina = 100, MaxStamina = 100;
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
	FVector WishDirection() const;

	UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BoxMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Dot;
	UPROPERTY() TObjectPtr<UPointLightComponent> DotLight;
	UPROPERTY() TObjectPtr<AFolk> Marked;
	bool bAiming = false, bDodged = false;
	float AbilityTime = 0, Trauma = 0, DodgeTime = 0, GadgetWait = 0, StepTime = 0, IdleLook = 0, SlowLeft = 0, WaterTime = 0, HurtSafe = 0;
	const struct FCatKind& Kind() const;

	bool bClimbing = false, bWasFalling = false;
	FVector WallNormal = FVector::ZeroVector;
	FVector VaultFrom, VaultTo;
	float VaultBulge = 0, VaultTime = 0, Coyote = 0, JumpBuffer = 0, ClimbCooldown = 0, ComboTime = 0, DodgeCooldown = 0, FallSpeed = 0;
	int32 Combo = 0;
	float StrikeTime = 0;
};
