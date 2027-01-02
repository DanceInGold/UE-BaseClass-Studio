#pragma once
#include "CoreMinimal.h"

struct FTriIndices
{
	int32 v0 = 0;
	int32 v1 = 0;
	int32 v2 = 0;
};

struct FTriMeshCollisionData
{
	TArray<FVector3f> Vertices;
	TArray<FTriIndices> Indices;
};
