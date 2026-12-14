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
};
