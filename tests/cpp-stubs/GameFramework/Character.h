#pragma once
#include "EngineNames.h"
#include "GameFramework/Pawn.h"
class UCharacterMovementComponent;
class UCapsuleComponent;
class UPrimitiveComponent;
class ACharacter : public APawn, protected BcsEngineNames::ACharacterNames
{
public:
	UCharacterMovementComponent* GetCharacterMovement() const { return nullptr; }
	UCapsuleComponent* GetCapsuleComponent() const { return nullptr; }
	UPrimitiveComponent* GetMovementBase() const { return nullptr; }
	virtual void SetBase(UPrimitiveComponent* NewBase, const FName BoneName = NAME_None, bool bNotifyActor = true) {}
	virtual void Jump() {}
	virtual void StopJumping() {}
};
