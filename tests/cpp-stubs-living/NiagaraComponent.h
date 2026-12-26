#pragma once
#include "Components/PrimitiveComponent.h"

class UMaterialInterface;
class UNiagaraSystem;

class UNiagaraComponent : public UPrimitiveComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	void SetAsset(UNiagaraSystem* InAsset, bool bResetExistingOverrideParameters = true) {}
	UNiagaraSystem* GetAsset() const { return nullptr; }
	void SetVariableFloat(FName InVariableName, float InValue) {}
	void SetVariableBool(FName InVariableName, bool InValue) {}
	void SetVariableVec3(FName InVariableName, FVector InValue) {}
	void SetVariableLinearColor(FName InVariableName, const FLinearColor& InValue) {}
	void SetVariableMaterial(FName InVariableName, UMaterialInterface* Object) {}
};
