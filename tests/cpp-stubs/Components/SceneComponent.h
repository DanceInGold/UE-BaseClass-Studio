#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

class USceneComponent : public UActorComponent
{
public:
	FVector GetComponentLocation() const { return FVector(); }
	FVector GetForwardVector() const { return FVector(); }
	FRotator GetRelativeRotation() const { return FRotator(); }
	void SetRelativeRotation(const FRotator&) {}
	USceneComponent* GetAttachParent() const { return nullptr; }
	const FTransform& GetComponentTransform() const { static FTransform T; return T; }
	bool IsMovable() const { return true; }
	void SetMobility(EComponentMobility::Type) {}
	void SetupAttachment(USceneComponent* InParent, FName InSocketName = FName()) {}
	void DetachFromComponent(const FDetachmentTransformRules&) {}
	void SetVisibility(bool bNewVisibility, bool bPropagateToChildren = false) {}
	void SetHiddenInGame(bool bNewHidden, bool bPropagateToChildren = false) {}
};
