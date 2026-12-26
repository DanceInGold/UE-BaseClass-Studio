#pragma once
#include "Components/PrimitiveComponent.h"

class UMaterialInterface;
class UNiagaraSystem;

class UNiagaraDataInterface : public UObject
{
};

/** In Unreal aus NiagaraUserRedirectionParameterStore.h, das dieser Header mitbringt. */
struct FNiagaraUserRedirectionParameterStore
{
	const TArray<UNiagaraDataInterface*>& GetDataInterfaces() const { static TArray<UNiagaraDataInterface*> None; return None; }
};

class UNiagaraComponent : public UPrimitiveComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	void SetAsset(UNiagaraSystem* InAsset, bool bResetExistingOverrideParameters = true) {}
	UNiagaraSystem* GetAsset() const { return nullptr; }
	FNiagaraUserRedirectionParameterStore& GetOverrideParameters() { static FNiagaraUserRedirectionParameterStore Store; return Store; }
	void SetVariableFloat(FName InVariableName, float InValue) {}
	void SetVariableBool(FName InVariableName, bool InValue) {}
	void SetVariableVec3(FName InVariableName, FVector InValue) {}
	void SetVariableLinearColor(FName InVariableName, const FLinearColor& InValue) {}
	void SetVariableMaterial(FName InVariableName, UMaterialInterface* Object) {}
};
