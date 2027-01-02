#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "CollisionQueryParams.h"

class UMaterialInterface;

struct FBodyInstance
{
	uint8 bAutoWeld : 1;
	FBodyInstance() : bAutoWeld(1) {}
};

class UPrimitiveComponent : public USceneComponent
{
public:
	virtual class UBodySetup* GetBodySetup() { return nullptr; }
	FBodyInstance BodyInstance;
	static UClass* StaticClass() { return nullptr; }
	virtual void PrecachePSOs() {}
	uint8 bReceivesDecals : 1 = 1;
	uint8 bAffectDistanceFieldLighting : 1 = 1;
	uint8 bAffectDynamicIndirectLighting : 1 = 1;
	uint8 bVisibleInRayTracing : 1 = 1;
	void SetBoundsScale(float NewBoundsScale = 1.f) {}
	virtual void UnWeldFromParent() {}
	bool IsWelded() const { return false; }
	virtual float GetMass() const { return 0.f; }
	void SetCollisionEnabled(ECollisionEnabled::Type) {}
	ECollisionEnabled::Type GetCollisionEnabled() const { return ECollisionEnabled::QueryAndPhysics; }
	void SetCollisionObjectType(ECollisionChannel) {}
	ECollisionChannel GetCollisionObjectType() const { return ECC_Visibility; }
	void SetCollisionResponseToChannel(ECollisionChannel Channel, ECollisionResponse NewResponse) {}
	void SetCollisionResponseToChannels(const FCollisionResponseContainer&) {}
	ECollisionResponse GetCollisionResponseToChannel(ECollisionChannel Channel) const { return ECR_Block; }
	const FCollisionResponseContainer& GetCollisionResponseToChannels() const { static FCollisionResponseContainer C; return C; }
	void SetGenerateOverlapEvents(bool) {}
	void IgnoreComponentWhenMoving(UPrimitiveComponent* Component, bool bShouldIgnore) {}
	void SetCollisionProfileName(FName InCollisionProfileName, bool bUpdateOverlaps = true) {}
	void SetCollisionResponseToAllChannels(ECollisionResponse NewResponse) {}
	void SetPhysicsAngularVelocityInDegrees(const FVector& NewAngVel, bool bAddToCurrent = false, FName BoneName = NAME_None) {}
	void SetNotifyRigidBodyCollision(bool bNewNotifyRigidBodyCollision) {}
	bool IsQueryCollisionEnabled() const { return true; }
	bool LineTraceComponent(FHitResult& OutHit, const FVector Start, const FVector End, const FCollisionQueryParams& Params) { return false; }
	bool IsPhysicsCollisionEnabled() const { return true; }
	TBcsDynamicMulticastN<UPrimitiveComponent*, AActor*, UPrimitiveComponent*, FVector, const FHitResult&> OnComponentHit;
	TBcsDynamicMulticastN<UPrimitiveComponent*, AActor*, UPrimitiveComponent*, int32, bool, const FHitResult&> OnComponentBeginOverlap;
	bool GetGenerateOverlapEvents() const { return false; }
	bool IsSimulatingPhysics(FName BoneName = FName()) const { return false; }
	void SetSimulatePhysics(bool) {}
	void SetPhysicsLinearVelocity(const FVector& NewVel, bool bAddToCurrent = false, FName BoneName = NAME_None) {}
	void SetCastShadow(bool) {}
	FVector GetPhysicsLinearVelocity(FName BoneName = NAME_None) const { return FVector(); }
	FVector GetPhysicsAngularVelocityInRadians(FName BoneName = NAME_None) const { return FVector(); }
	void AddForce(const FVector& Force, FName BoneName = NAME_None, bool bAccelChange = false) {}
	void AddTorqueInRadians(const FVector& Torque, FName BoneName = NAME_None, bool bAccelChange = false) {}
	void SetMassOverrideInKg(FName BoneName = NAME_None, float MassInKg = 1.f, bool bOverrideMass = true) {}
	virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* Material) {}
};
