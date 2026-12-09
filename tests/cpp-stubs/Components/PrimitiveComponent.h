#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

class UMaterialInterface;

class UPrimitiveComponent : public USceneComponent
{
public:
	void SetCollisionEnabled(ECollisionEnabled::Type) {}
	ECollisionEnabled::Type GetCollisionEnabled() const { return ECollisionEnabled::QueryAndPhysics; }
	void SetCollisionObjectType(ECollisionChannel) {}
	ECollisionChannel GetCollisionObjectType() const { return ECC_Visibility; }
	void SetCollisionResponseToChannels(const FCollisionResponseContainer&) {}
	const FCollisionResponseContainer& GetCollisionResponseToChannels() const { static FCollisionResponseContainer C; return C; }
	void SetGenerateOverlapEvents(bool) {}
	bool GetGenerateOverlapEvents() const { return false; }
	bool IsSimulatingPhysics(FName BoneName = FName()) const { return false; }
	void SetSimulatePhysics(bool) {}
	void SetPhysicsLinearVelocity(const FVector& NewVel, bool bAddToCurrent = false, FName BoneName = NAME_None) {}
	void SetCastShadow(bool) {}
	virtual void SetMaterial(int32 ElementIndex, UMaterialInterface* Material) {}
};
