#pragma once
#include "Components/LightComponent.h"
class UDirectionalLightComponent : public ULightComponent
{
public:
	uint32 bAtmosphereSunLight : 1 = 0;
	int32 AtmosphereSunLightIndex = 0;
	FLinearColor AtmosphereSunDiskColorScale;
	uint32 bCastCloudShadows : 1 = 0;
	uint32 bCastShadowsOnClouds : 1 = 0;
	float CloudShadowOnSurfaceStrength = 1.0f;
	float CloudShadowOnAtmosphereStrength = 1.0f;
	float CloudShadowExtent = 150.0f;
	void SetAtmosphereSunLight(bool bNewValue) {}
	float VolumetricScatteringIntensity = 1.f;
	void SetVolumetricScatteringIntensity(float NewIntensity) {}
};
