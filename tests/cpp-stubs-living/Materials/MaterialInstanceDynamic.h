#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialInterface.h"
class UTexture;
class UMaterialInstanceDynamic : public UMaterialInterface
{
public:
	static UMaterialInstanceDynamic* Create(UMaterialInterface* ParentMaterial, UObject* InOuter) { return nullptr; }
	FLinearColor K2_GetVectorParameterValue(FName ParameterName) { return FLinearColor(); }
	float K2_GetScalarParameterValue(FName ParameterName) { return 0.f; }
	UTexture* K2_GetTextureParameterValue(FName ParameterName) { return nullptr; }
	void SetVectorParameterValue(FName ParameterName, FLinearColor Value) {}
	void SetDoubleVectorParameterValue(FName ParameterName, FVector4 Value) {}
	void SetScalarParameterValue(FName ParameterName, float Value) {}
	void SetTextureParameterValue(FName ParameterName, UTexture* Value) {}
};
