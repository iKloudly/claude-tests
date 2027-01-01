#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Bodies.generated.h"

/**
 * Keeps animals out of walls, things and each other. The movement capsule only covers the middle of a body,
 * so this looks at where the head, chest and hips really are and slides the whole animal clear, after everybody has moved.
 */
UCLASS()
class UBodies : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UBodies, STATGROUP_Tickables); }

	float Deepest = 0; // The player's worst overlap left after the last frame, in centimetres, for the self-test

private:
	struct FBody;
	void Part(FBody& A, FBody& B, float Dt);
	void Clear(FBody& A, float Dt);
	TMap<TWeakObjectPtr<class AFolk>, float> Squeezed; // How long a friend has been in the player's way
};
