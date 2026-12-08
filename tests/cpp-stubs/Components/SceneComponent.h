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
};
