#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"

/** In Unreal aus NiagaraComponentPool.h. */
enum class ENCPoolMethod : uint8 { None, AutoRelease, ManualRelease, ManualRelease_OnComplete, FreeInPool };

/** In Unreal aus dem Modul Niagara (Build.cs: PublicDependencyModuleNames "Niagara"). */
class UNiagaraFunctionLibrary
{
public:
	static UNiagaraComponent* SpawnSystemAttached(UNiagaraSystem* SystemTemplate, USceneComponent* AttachToComponent, FName AttachPointName, FVector Location, FRotator Rotation, EAttachLocation::Type LocationType, bool bAutoDestroy, bool bAutoActivate = true, ENCPoolMethod PoolingMethod = ENCPoolMethod::None, bool bPreCullCheck = true) { return nullptr; }
	static UNiagaraComponent* SpawnSystemAtLocation(const UObject* WorldContextObject, UNiagaraSystem* SystemTemplate, FVector Location, FRotator Rotation = FRotator(), FVector Scale = FVector(1.0, 1.0, 1.0), bool bAutoDestroy = true, bool bAutoActivate = true) { return nullptr; }
};
