#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

class USkyLightComponent : public USceneComponent
{
public:
	float Intensity = 1.f;
	void SetIntensity(float NewIntensity) {}
	float VolumetricScatteringIntensity = 1.f;
	void SetVolumetricScatteringIntensity(float) {}
	static UClass* StaticClass() { return nullptr; }
	bool bRealTimeCapture = false;
};
