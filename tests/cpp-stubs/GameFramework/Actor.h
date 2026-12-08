#pragma once
#include "CoreMinimal.h"
#include "UObject_Net.h"
#include "Components/ActorComponent.h"

struct FActorTickFunction { bool bCanEverTick = false; };

class AActor : public UObject
{
public:
	FVector GetActorLocation() const { return FVector(); }
	FRotator GetActorRotation() const { return FRotator(); }
	FVector GetActorForwardVector() const { return FVector(); }
	bool SetActorRotation(const FRotator&) { return true; }
	bool HasAuthority() const { return true; }
	bool ActorHasTag(FName) const { return false; }
	template <typename T>
	T* FindComponentByClass() const
	{
		static_assert(std::is_base_of_v<UActorComponent, T>, "FindComponentByClass braucht ein Component");
		return nullptr;
	}
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {}
	virtual void Tick(float DeltaSeconds) {}
	FActorTickFunction PrimaryActorTick;
	bool bReplicates = false;
protected:
	virtual void BeginPlay() {}
};
