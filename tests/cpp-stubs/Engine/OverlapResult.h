#pragma once
#include "CoreMinimal.h"
class UPrimitiveComponent;
class AActor;
struct FOverlapResult
{
	AActor* GetActor() const { return nullptr; }
	UPrimitiveComponent* GetComponent() const { return nullptr; }
};
