#pragma once
#include "CoreMinimal.h"
#include "Components/MeshComponent.h"

class UStaticMesh;

class UStaticMeshComponent : public UMeshComponent
{
public:
	UStaticMesh* GetStaticMesh() const { return nullptr; }
	bool SetStaticMesh(UStaticMesh* NewMesh) { return true; }
	int32 WorldPositionOffsetDisableDistance = 0;
};
