#pragma once
#include "CoreMinimal.h"
class UPrimitiveComponent;
class AActor;
struct FHitResult
{
	FVector ImpactPoint;
	FVector ImpactNormal;
	FVector Location;
	UPrimitiveComponent* GetComponent() const { return nullptr; }
	AActor* GetActor() const { return nullptr; }
};
