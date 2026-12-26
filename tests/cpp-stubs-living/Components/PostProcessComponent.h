#pragma once
#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
class UPostProcessComponent : public USceneComponent
{
public:
	FPostProcessSettings Settings;
	float Priority = 0.f;
	float BlendWeight = 1.f;
	uint32 bEnabled : 1 = 1;
	uint32 bUnbound : 1 = 1;
};
