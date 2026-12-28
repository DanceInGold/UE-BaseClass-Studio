#pragma once
#include "CoreMinimal.h"
#include "EngineNames.h"
#include "UObject_Net.h"
#include "Engine/EngineTypes.h"

class AActor;

enum ELevelTick { LEVELTICK_All };
struct FActorComponentTickFunction { bool bCanEverTick = false; ETickingGroup TickGroup = TG_PrePhysics; };

class UActorComponent : public UObject, protected BcsEngineNames::UActorComponentNames
{
public:
	static UClass* StaticClass() { return nullptr; }
	bool IsPhysicsStateCreated() const { return true; }
	AActor* GetOwner() const { return nullptr; }
	template <typename T>
	T* GetOwner() const { return nullptr; }
	bool ComponentHasTag(FName) const { return false; }
	TArray<FName> ComponentTags;
	void SetIsReplicatedByDefault(bool) {}
	virtual void Activate(bool bReset = false) {}
	virtual void Deactivate() {}
	bool IsActive() const { return true; }
	virtual void SetActive(bool bNewActive, bool bReset = false) {}
	bool bAutoActivate = false;
	void SetAutoActivate(bool bNewAutoActivate) {}
	void DestroyComponent(bool bPromoteChildren = false) {}
	void RegisterComponent() {}
	void UnregisterComponent() {}
	bool IsRegistered() const { return false; }
	void MarkRenderStateDirty() {}
	void SetCanEverAffectNavigation(bool bRelevant) {}
	virtual void ApplyWorldOffset(const FVector& InOffset, bool bWorldShift) {}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {}
	FActorComponentTickFunction PrimaryComponentTick;
protected:
	virtual void BeginPlay() {}
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) {}
public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) {}
};

/** In Unreal aus UObject/UObjectGlobals.h, das über diesen Header mitkommt. */
template <typename T>
T* NewObject(UObject* Outer = nullptr, FName Name = FName())
{
	return nullptr;
}
template <typename T>
T* NewObject(UObject* Outer, FName Name, EObjectFlags Flags)
{
	return nullptr;
}
template <typename T>
T* NewObject(UObject* Outer, const UClass* Class, FName Name = FName(), EObjectFlags Flags = EObjectFlags())
{
	return nullptr;
}
