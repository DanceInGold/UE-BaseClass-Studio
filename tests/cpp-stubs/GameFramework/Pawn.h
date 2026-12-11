#pragma once
#include "GameFramework/Actor.h"
#include "GameFramework/Controller.h"
class APawn : public AActor
{
public:
	AController* GetController() const { return Controller; }
	bool IsLocallyControlled() const { return true; }
	bool IsPlayerControlled() const { return true; }
	void AddMovementInput(FVector WorldDirection, float ScaleValue = 1.f, bool bForce = false) {}
	virtual void AddControllerYawInput(float Val) {}
	virtual void AddControllerPitchInput(float Val) {}
	bool bUseControllerRotationPitch = false;
	bool bUseControllerRotationYaw = false;
	bool bUseControllerRotationRoll = false;
	virtual void NotifyControllerChanged() {}
	TObjectPtr<AController> Controller;
};
