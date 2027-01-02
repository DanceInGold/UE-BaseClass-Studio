#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
class UMaterialInterface;
struct FStaticMaterial {};
class UStaticMesh : public UObject
{
public:
	FBoxSphereBounds GetBounds() const { return FBoxSphereBounds(); }
	const TArray<FStaticMaterial>& GetStaticMaterials() const { static const TArray<FStaticMaterial> None; return None; }
	UMaterialInterface* GetMaterial(int32 MaterialIndex) const { return nullptr; }
	virtual bool GetPhysicsTriMeshData(struct FTriMeshCollisionData* CollisionData, bool InUseAllTriData) { return false; }
	virtual bool ContainsPhysicsTriMeshData(bool InUseAllTriData) const { return false; }
};
