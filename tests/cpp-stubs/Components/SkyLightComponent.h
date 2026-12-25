#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

class USkyLightComponent : public USceneComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	bool bRealTimeCapture = false;
};
