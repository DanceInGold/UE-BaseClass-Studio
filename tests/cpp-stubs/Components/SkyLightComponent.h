#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

class USkyLightComponent : public USceneComponent
{
public:
	float Intensity = 1.f;
	void SetIntensity(float NewIntensity) {}
	static UClass* StaticClass() { return nullptr; }
	bool bRealTimeCapture = false;
};
