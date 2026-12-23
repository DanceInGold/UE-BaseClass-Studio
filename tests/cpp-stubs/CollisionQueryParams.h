#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
class AActor;
struct FBcsStatId {};
#define SCENE_QUERY_STAT(Name) FBcsStatId()
struct FCollisionQueryParams
{
	FCollisionQueryParams(FBcsStatId, bool bTraceComplex, const AActor* IgnoreActor) {}
	void AddIgnoredActor(const AActor*) {}
};
struct FCollisionObjectQueryParams
{
	void AddObjectTypesToQuery(ECollisionChannel QueryChannel) {}
};
