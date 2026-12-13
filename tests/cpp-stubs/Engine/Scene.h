#pragma once
#include "CoreMinimal.h"

struct FPostProcessSettings
{
	uint8 bOverride_AutoExposureBias : 1 = 0;
	float AutoExposureBias = 0.f;
};
