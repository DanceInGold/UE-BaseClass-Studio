#pragma once
#include "GameFramework/Actor.h"
class APawn;
class AController : public AActor
{
public:
	FRotator GetControlRotation() const { return FRotator(); }
	virtual void SetControlRotation(const FRotator&) {}
	bool IsMoveInputIgnored() const { return false; }
	bool IsLookInputIgnored() const { return false; }
	virtual void SetIgnoreMoveInput(bool bNewMoveInput) {}
	virtual void SetIgnoreLookInput(bool bNewLookInput) {}
	APawn* GetPawn() const { return nullptr; }
	bool IsLocalController() const { return true; }
};
