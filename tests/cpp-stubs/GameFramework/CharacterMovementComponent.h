#pragma once
#include "Components/ActorComponent.h"
class UPrimitiveComponent;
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
};
