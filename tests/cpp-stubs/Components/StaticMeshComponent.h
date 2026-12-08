#pragma once
#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"

class UStaticMesh;

class UStaticMeshComponent : public UPrimitiveComponent
{
public:
	UStaticMesh* GetStaticMesh() const { return nullptr; }
	bool SetStaticMesh(UStaticMesh* NewMesh) { return true; }
};
