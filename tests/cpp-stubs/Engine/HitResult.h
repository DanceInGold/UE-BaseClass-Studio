#pragma once
#include "CoreMinimal.h"
class UPrimitiveComponent;
struct FHitResult
{
	UPrimitiveComponent* GetComponent() const { return nullptr; }
};
