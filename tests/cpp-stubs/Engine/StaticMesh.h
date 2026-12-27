#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
class UStaticMesh : public UObject
{
public:
	FBoxSphereBounds GetBounds() const { return FBoxSphereBounds(); }
};
