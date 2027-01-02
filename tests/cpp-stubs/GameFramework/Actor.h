#pragma once
#include "CoreMinimal.h"
#include "EngineNames.h"
#include "UObject_Net.h"
#include "Components/ActorComponent.h"

struct FActorTickFunction { bool bCanEverTick = false; ETickingGroup TickGroup = TG_PrePhysics; };
class USceneComponent;
class UPrimitiveComponent;
class AController;
struct FCollisionQueryParams;
class UDamageType;

class AActor : public UObject, protected BcsEngineNames::AActorNames
{
public:
	static UClass* StaticClass() { return nullptr; }
	FVector GetActorLocation() const { return FVector(); }
	FRotator GetActorRotation() const { return FRotator(); }
	FVector GetActorForwardVector() const { return FVector(); }
	FVector GetActorUpVector() const { return FVector(); }
	FQuat GetActorQuat() const { return FQuat(); }
	FVector GetActorScale3D() const { return FVector(); }
	FVector GetActorRightVector() const { return FVector(); }
	FTransform GetActorTransform() const { return FTransform(); }
	void SetActorEnableCollision(bool) {}
	bool GetActorEnableCollision() const { return true; }
	void SetActorHiddenInGame(bool) {}
	void DetachFromActor(const FDetachmentTransformRules&) {}
	void AddTickPrerequisiteActor(AActor* PrerequisiteActor) {}
	bool AttachToActor(AActor* ParentActor, const FAttachmentTransformRules& AttachmentRules, FName SocketName = NAME_None) { return true; }
	void AddActorWorldOffset(const FVector&, bool bSweep = false) {}
	bool SetActorLocationAndRotation(const FVector&, const FRotator&, bool bSweep = false, FHitResult* OutSweepHitResult = nullptr, ETeleportType Teleport = ETeleportType::None) { return true; }
	void SetActorRelativeRotation(const FRotator&) {}
	virtual void GetSimpleCollisionCylinder(float& CollisionRadius, float& CollisionHalfHeight) const {}
	bool Destroy() { return true; }
	FVector GetVelocity() const { return FVector(); }
	void GetActorBounds(bool bOnlyCollidingComponents, FVector& Origin, FVector& BoxExtent, bool bIncludeFromChildActors = false) const {}
	bool ActorLineTraceSingle(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel TraceChannel, const FCollisionQueryParams& Params) const { return false; }
	void SetActorScale3D(const FVector&) {}
	AActor* GetOwner() const { return nullptr; }
	class APawn* GetInstigator() const { return nullptr; }
	bool IsAttachedTo(const AActor* Other) const { return false; }
	AController* GetInstigatorController() const { return nullptr; }
	bool SetActorRotation(const FRotator&) { return true; }
	bool SetActorLocation(const FVector&, bool bSweep = false, FHitResult* OutSweepHitResult = nullptr, ETeleportType Teleport = ETeleportType::None) { return true; }
	bool HasAuthority() const { return true; }
	bool ActorHasTag(FName) const { return false; }
	TArray<FName> Tags;
	ESpawnActorCollisionHandlingMethod SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::Undefined;
	/** Reihenfolge wie in der Komponentenliste des Blueprints. */
	TArray<TObjectPtr<UActorComponent>> BlueprintCreatedComponents;
	template <typename T>
	T* FindComponentByClass() const
	{
		static_assert(std::is_base_of_v<UActorComponent, T>, "FindComponentByClass braucht ein Component");
		return nullptr;
	}
	template <typename T>
	void GetComponents(TArray<T*>& OutComponents, bool bIncludeFromChildActors = false) const
	{
		static_assert(std::is_base_of_v<UActorComponent, T>, "GetComponents braucht ein Component");
	}
	FBox CalculateComponentsBoundingBoxInLocalSpace(bool bNonColliding = false, bool bIncludeFromChildActors = false) const { return FBox(); }
	FBox GetComponentsBoundingBox(bool bNonColliding = false, bool bIncludeFromChildActors = false) const { return FBox(); }
	virtual void EnableInput(class APlayerController* PlayerController) {}
	TObjectPtr<class UInputComponent> InputComponent;
	USceneComponent* GetRootComponent() const { return nullptr; }
	AActor* GetAttachParentActor() const { return nullptr; }
	void GetAttachedActors(TArray<AActor*>& OutActors, bool bResetArray = true, bool bRecursivelyIncludeAttachedActors = false) const {}
	bool SetRootComponent(USceneComponent* NewRootComponent) { return true; }
	void SetReplicateMovement(bool bInReplicateMovement) {}
	void SetLifeSpan(float InLifespan) {}
	float GetLifeSpan() const { return 0.f; }
	bool IsActorBeingDestroyed() const { return false; }
	bool GetIsReplicated() const { return false; }
	bool SetActorTransform(const FTransform&, bool bSweep = false, FHitResult* OutSweepHitResult = nullptr, ETeleportType Teleport = ETeleportType::None) { return true; }
	void AddInstanceComponent(UActorComponent* Component) {}
	bool AttachToComponent(USceneComponent* Parent, const FAttachmentTransformRules& AttachmentRules, FName SocketName = NAME_None) { return true; }
	TBcsDynamicMulticastN<AActor*, float, AController*, FVector, UPrimitiveComponent*, FName, FVector, const UDamageType*, AActor*> OnTakePointDamage;
	TBcsDynamicMulticastN<AActor*, float, const UDamageType*, FVector, const FHitResult&, AController*, AActor*> OnTakeRadialDamage;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {}
	virtual void Tick(float DeltaSeconds) {}
	virtual void CalcCamera(float DeltaTime, struct FMinimalViewInfo& OutResult) {}
	FActorTickFunction PrimaryActorTick;
	bool bReplicates = false;
protected:
	virtual void BeginPlay() {}
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) {}
#if WITH_EDITORONLY_DATA
	/** World Partition: aus heißt immer geladen. */
	uint8 bIsSpatiallyLoaded : 1 = 1;
#endif
};

template <typename T>
class TInlineComponentArray : public TArray<T>
{
public:
	explicit TInlineComponentArray(const AActor* Actor, bool bIncludeFromChildActors = false) {}
};
