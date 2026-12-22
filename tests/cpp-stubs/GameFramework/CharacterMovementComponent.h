#pragma once
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
class UPrimitiveComponent;
/** Wie in Unreal: der Boden, auf dem die Figur steht. */
struct FFindFloorResult
{
	FHitResult HitResult;
	bool IsWalkableFloor() const { return false; }
};

class UCharacterMovementComponent : public UActorComponent
{
public:
	void StopMovementImmediately() {}
	void DisableMovement() {}
	void SetMovementMode(EMovementMode NewMovementMode, uint8 NewCustomMode = 0) {}
	bool IsFalling() const { return false; }
	float MaxWalkSpeed = 600.f;
	float JumpZVelocity = 420.f;
	float AirControl = 0.05f;
	bool bOrientRotationToMovement = false;
	bool bIgnoreBaseRotation = false;
	bool bEnablePhysicsInteraction = true;
	bool bImpartBaseVelocityX = true;
	bool bImpartBaseVelocityY = true;
	bool bImpartBaseVelocityZ = true;
	bool bImpartBaseAngularVelocity = true;
	EMovementMode MovementMode = MOVE_Walking;
	FFindFloorResult CurrentFloor;
};
