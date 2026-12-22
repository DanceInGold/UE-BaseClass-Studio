#pragma once
#include "CoreMinimal.h"

class UPhysicsSettings : public UObject
{
public:
	static UPhysicsSettings* Get() { return nullptr; }
	float MaxPhysicsDeltaTime = 0.f;
	uint32 bSubstepping : 1;
	uint32 bTickPhysicsAsync : 1;
	float MaxSubstepDeltaTime = 0.f;
	int32 MaxSubsteps = 0;
};
