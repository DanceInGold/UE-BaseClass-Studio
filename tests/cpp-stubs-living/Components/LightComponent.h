#pragma once
#include "Components/SceneComponent.h"
enum class ELightUnits : uint8 { Unitless, Candelas, Lumens, EV };
class ULightComponent : public USceneComponent
{
public:
	float Intensity = 1.f;
	FColor LightColor;
	uint32 CastShadows : 1 = 1;
	uint32 bEnableLightShaftBloom : 1 = 0;
	void SetIntensity(float NewIntensity) {}
	virtual bool IsUsedAsAtmosphereSunLight() const { return false; }
};
