#pragma once
#include "CoreMinimal.h"
#include "EngineNames.h"
#include "Components/ActorComponent.h"

/** In Unreal aus Math/BoxSphereBounds.h, über CoreMinimal.h dabei. */
struct FBoxSphereBounds
{
	FBoxSphereBounds() {}
	explicit FBoxSphereBounds(const FBox&) {}
	FBoxSphereBounds TransformBy(const FTransform&) const { return *this; }
	FBox GetBox() const { return FBox(); }
	FVector Origin;
	FVector BoxExtent;
	double SphereRadius = 0.0;
};

enum ERelativeTransformSpace : int { RTS_World, RTS_Actor, RTS_Component, RTS_ParentBoneSpace };

class USceneComponent : public UActorComponent, protected BcsEngineNames::USceneComponentNames
{
public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const { return FBoxSphereBounds(); }
	static UClass* StaticClass() { return nullptr; }
	FVector GetComponentLocation() const { return FVector(); }
	FRotator GetComponentRotation() const { return FRotator(); }
	FQuat GetComponentQuat() const { return FQuat(); }
	void SetWorldRotation(const FQuat&) {}
	void SetWorldRotation(const FRotator&) {}
	bool IsVisible() const { return true; }
	void SetWorldLocationAndRotation(const FVector& NewLocation, const FRotator& NewRotation) {}
	void SetRelativeLocation(const FVector&) {}
	void SetRelativeScale3D(const FVector&) {}
	virtual FVector GetComponentVelocity() const { return ComponentVelocity; }
	FVector ComponentVelocity;
	FBoxSphereBounds Bounds;
	FVector GetForwardVector() const { return FVector(); }
	FRotator GetRelativeRotation() const { return FRotator(); }
	void SetRelativeRotation(const FRotator&) {}
	void SetRelativeRotation(const FQuat&) {}
	USceneComponent* GetAttachParent() const { return nullptr; }
	const FTransform& GetComponentTransform() const { static FTransform T; return T; }
	void SetMobility(EComponentMobility::Type) {}
	EComponentMobility::Type Mobility = EComponentMobility::Static;
	void SetupAttachment(USceneComponent* InParent, FName InSocketName = FName()) {}
	void DetachFromComponent(const FDetachmentTransformRules&) {}
	void SetVisibility(bool bNewVisibility, bool bPropagateToChildren = false) {}
	bool GetVisibleFlag() const { return true; }
	virtual void UpdateBounds() {}
	void SetHiddenInGame(bool bNewHidden, bool bPropagateToChildren = false) {}
	bool AttachToComponent(USceneComponent* Parent, const FAttachmentTransformRules& AttachmentRules, FName SocketName = NAME_None) { return true; }
	void SetWorldLocationAndRotation(const FVector& NewLocation, const FQuat& NewRotation) {}
	void SetWorldLocation(const FVector& NewLocation, bool bSweep = false, FHitResult* OutSweepHitResult = nullptr, ETeleportType Teleport = ETeleportType::None) {}
	void SetWorldScale3D(const FVector&) {}
	void SetWorldTransform(const FTransform&) {}
	FTransform GetRelativeTransform() const { return FTransform(); }
	void SetRelativeTransform(const FTransform&) {}
	bool IsAttachedTo(const USceneComponent* Component) const { return false; }
	void GetChildrenComponents(bool bIncludeAllDescendants, TArray<USceneComponent*>& Children) const {}
	virtual TArray<FName> GetAllSocketNames() const { return TArray<FName>(); }
	virtual bool DoesSocketExist(FName InSocketName) const { return false; }
	virtual FTransform GetSocketTransform(FName InSocketName, ERelativeTransformSpace TransformSpace = RTS_World) const { return FTransform(); }
};
