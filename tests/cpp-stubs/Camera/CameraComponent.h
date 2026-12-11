#pragma once
#include "Components/SceneComponent.h"
class UCameraComponent : public USceneComponent
{
public:
	virtual void SetFieldOfView(float InFieldOfView) {}
	bool bConstrainAspectRatio = false;
	bool bUsePawnControlRotation = false;
};
