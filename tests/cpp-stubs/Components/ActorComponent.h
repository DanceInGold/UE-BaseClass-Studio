#pragma once
#include "CoreMinimal.h"
#include "UObject_Net.h"

class AActor;

enum ELevelTick { LEVELTICK_All };
struct FActorComponentTickFunction { bool bCanEverTick = false; };

class UActorComponent : public UObject
{
public:
	AActor* GetOwner() const { return nullptr; }
	void SetIsReplicatedByDefault(bool) {}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {}
	FActorComponentTickFunction PrimaryComponentTick;
protected:
	virtual void BeginPlay() {}
public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) {}
};
