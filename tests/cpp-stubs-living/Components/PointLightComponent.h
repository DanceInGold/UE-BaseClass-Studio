#pragma once
#include "Components/LightComponent.h"
class UPointLightComponent : public ULightComponent
{
public:
	ELightUnits IntensityUnits = ELightUnits::Unitless;
	float AttenuationRadius = 0.f;
};
