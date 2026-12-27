#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
class AActor;
struct FBcsStatId {};
#define SCENE_QUERY_STAT(Name) FBcsStatId()
struct FCollisionQueryParams
{
	FCollisionQueryParams() {}
	FCollisionQueryParams(FBcsStatId, bool bTraceComplex, const AActor* IgnoreActor) {}
	FCollisionQueryParams(FName InTraceTag, bool bTraceComplex, const AActor* IgnoreActor) {}
	void AddIgnoredActor(const AActor*) {}
	void AddIgnoredActors(const TArray<AActor*>&) {}
};
struct FComponentQueryParams : public FCollisionQueryParams
{
	FComponentQueryParams() {}
};
struct FCollisionObjectQueryParams
{
	enum InitType { AllObjects, AllStaticObjects, AllDynamicObjects };
	FCollisionObjectQueryParams() {}
	FCollisionObjectQueryParams(InitType QueryType) {}
	explicit FCollisionObjectQueryParams(ECollisionChannel QueryChannel) {}
	void AddObjectTypesToQuery(ECollisionChannel QueryChannel) {}
};
