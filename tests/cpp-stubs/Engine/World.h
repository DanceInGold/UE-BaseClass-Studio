#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Templates/SubclassOf.h"

class FTimerManager;
class AActor;
struct FHitResult;
struct FCollisionQueryParams;
enum ECollisionChannel : int;

class APawn;
class UClass;

struct FActorSpawnParameters
{
	AActor* Owner = nullptr;
	APawn* Instigator = nullptr;
	ESpawnActorCollisionHandlingMethod SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::Undefined;
};

class UWorld : public UObject
{
public:
	FTimerManager& GetTimerManager() const;
	double GetTimeSeconds() const { return 0.0; }
	template <typename T>
	T* SpawnActor(UClass* Class, const FTransform& Transform, const FActorSpawnParameters& Params = FActorSpawnParameters()) { return nullptr; }
	bool LineTraceSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel, const FCollisionQueryParams& Params) const { return false; }
};
