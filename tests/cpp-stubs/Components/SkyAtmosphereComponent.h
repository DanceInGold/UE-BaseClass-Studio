#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

enum class ESkyAtmosphereTransformMode : uint8
{
	PlanetTopAtAbsoluteWorldOrigin,
	PlanetTopAtComponentTransform,
	PlanetCenterAtComponentTransform,
};

class USkyAtmosphereComponent : public USceneComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	float MieScatteringScale = 0.f;
	void SetMieScatteringScale(float NewValue) {}
	ESkyAtmosphereTransformMode TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtAbsoluteWorldOrigin;
};
