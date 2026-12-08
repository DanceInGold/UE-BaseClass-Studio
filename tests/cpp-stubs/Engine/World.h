#pragma once
#include "CoreMinimal.h"

class FTimerManager;
class AActor;
struct FHitResult;
struct FCollisionQueryParams;
enum ECollisionChannel : int;

class UWorld : public UObject
{
public:
	FTimerManager& GetTimerManager() const;
	double GetTimeSeconds() const { return 0.0; }
	bool LineTraceSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel, const FCollisionQueryParams& Params) const { return false; }
};
