#pragma once
#include "Components/StaticMeshComponent.h"
class UInstancedStaticMeshComponent : public UStaticMeshComponent
{
public:
	int32 NumCustomDataFloats = 0;
	TArray<float> PerInstanceSMCustomData;
	virtual TArray<int32> AddInstances(const TArray<FTransform>& InstanceTransforms, bool bShouldReturnIndices, bool bWorldSpace = false, bool bUpdateNavigation = true) { return TArray<int32>(); }
	virtual bool BatchUpdateInstancesTransforms(int32 StartInstanceIndex, const TArray<FTransform>& NewInstancesTransforms, bool bWorldSpace = false, bool bMarkRenderStateDirty = false, bool bTeleport = false) { return true; }
	virtual bool SetCustomDataValue(int32 InstanceIndex, int32 CustomDataIndex, float CustomDataValue, bool bMarkRenderStateDirty = false) { return true; }
	int32 GetInstanceCount() const { return 0; }
	bool GetInstanceTransform(int32 InstanceIndex, FTransform& OutInstanceTransform, bool bWorldSpace = false) const { return false; }
	void SetCullDistances(int32 StartCullDistance, int32 EndCullDistance) {}
};
