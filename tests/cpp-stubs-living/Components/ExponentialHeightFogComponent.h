#pragma once
#include "Components/SceneComponent.h"
struct FExponentialHeightFogData { float FogDensity = 0.f; float FogHeightFalloff = 0.f; float FogHeightOffset = 0.f; };
class UExponentialHeightFogComponent : public USceneComponent
{
public:
	float FogDensity = 0.f;
	float FogHeightFalloff = 0.f;
	FExponentialHeightFogData SecondFogData;
	uint32 bEnableVolumetricFog : 1 = 0;
	float VolumetricFogDistance = 0.f;
	void SetVolumetricFog(bool bNewValue) { bEnableVolumetricFog = bNewValue; }
	FLinearColor SkyAtmosphereAmbientContributionColorScale = FLinearColor::White;
};
