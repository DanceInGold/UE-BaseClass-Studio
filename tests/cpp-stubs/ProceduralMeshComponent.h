#pragma once
#include "Components/MeshComponent.h"

struct FProcMeshTangent {};

struct FProcMeshVertex
{
	FVector Position;
	FVector Normal;
	FColor Color;
	FVector2D UV0;
	FVector2D UV1;
	FVector2D UV2;
	FVector2D UV3;
};

struct FProcMeshSection
{
	TArray<FProcMeshVertex> ProcVertexBuffer;
	TArray<uint32> ProcIndexBuffer;
};

/** In Unreal aus dem Plugin ProceduralMeshComponent. */
class UProceduralMeshComponent : public UMeshComponent
{
public:
	bool bUseAsyncCooking = false;
	bool bUseComplexAsSimpleCollision = true;
	void SetCollisionConvexMeshes(const TArray<TArray<FVector>>& ConvexMeshes) {}
	void CreateMeshSection_LinearColor(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FLinearColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision, bool bSRGBConversion = false) {}
	void CreateMeshSection_LinearColor(int32 SectionIndex, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector>& Normals, const TArray<FVector2D>& UV0, const TArray<FVector2D>& UV1, const TArray<FVector2D>& UV2, const TArray<FVector2D>& UV3, const TArray<FLinearColor>& VertexColors, const TArray<FProcMeshTangent>& Tangents, bool bCreateCollision, bool bSRGBConversion = false) {}
	int32 GetNumSections() const { return 0; }
	void ClearMeshSection(int32 SectionIndex) {}
	FProcMeshSection* GetProcMeshSection(int32 SectionIndex) { return nullptr; }
};
