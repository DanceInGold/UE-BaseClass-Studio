#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Templates/SubclassOf.h"

class FTimerManager;
class AActor;
struct FHitResult;
struct FCollisionQueryParams;
struct FCollisionObjectQueryParams;
struct FComponentQueryParams;
struct FOverlapResult;
class UPrimitiveComponent;
enum ECollisionChannel : int;

class APawn;
class UClass;

struct FActorSpawnParameters
{
	AActor* Owner = nullptr;
	APawn* Instigator = nullptr;
	ESpawnActorCollisionHandlingMethod SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::Undefined;
	EObjectFlags ObjectFlags = RF_Transactional;
};

/** In Unreal aus Engine/EngineBaseTypes.h. */
enum ENetMode : int { NM_Standalone, NM_DedicatedServer, NM_ListenServer, NM_Client };

/** Wie in Unreal: DECLARE_MULTICAST_DELEGATE_OneParam(FOnActorSpawned, AActor*), hier nur der Teil für AddOnActorSpawnedHandler. */
struct FOnActorSpawned
{
	struct FDelegate
	{
		template <typename UserClass, typename MemberOwner>
		static FDelegate CreateUObject(UserClass* Object, void (MemberOwner::*Method)(AActor*))
		{
			static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Handler gehört nicht zur Klasse");
			return FDelegate();
		}
	};
};

/** In Unreal aus Engine/EngineBaseTypes.h: Adresse des Levels mit Optionen wie "?Name". */
struct FURL
{
	bool HasOption(const TCHAR* Test) const { return false; }
};

class UWorld : public UObject
{
public:
	FURL URL;
	bool FindTeleportSpot(const AActor* TestActor, FVector& TestLocation, FRotator TestRotation) { return true; }
	FDelegateHandle AddOnActorSpawnedHandler(const FOnActorSpawned::FDelegate& InHandler) const { return FDelegateHandle(); }
	void RemoveOnActorSpawnedHandler(FDelegateHandle InHandle) const {}
	ENetMode GetNetMode() const { return NM_Standalone; }
	FTimerManager& GetTimerManager() const;
	double GetTimeSeconds() const { return 0.0; }
	double GetRealTimeSeconds() const { return 0.0; }
	float GetGravityZ() const { return -980.f; }
	template <typename T>
	T* SpawnActor(UClass* Class, const FTransform& Transform, const FActorSpawnParameters& Params = FActorSpawnParameters()) { return nullptr; }
	float GetDeltaSeconds() const { return 0.f; }
	template <typename T>
	T* SpawnActor(const FActorSpawnParameters& Params = FActorSpawnParameters()) { return nullptr; }
	template <typename T>
	T* SpawnActor(const FVector& Location, const FRotator& Rotation, const FActorSpawnParameters& Params = FActorSpawnParameters()) { return nullptr; }
	class APlayerController* GetFirstPlayerController() const { return nullptr; }
	class UGameViewportClient* GetGameViewport() const { return nullptr; }
	bool OverlapBlockingTestByChannel(const FVector& Pos, const FQuat& Rot, ECollisionChannel TraceChannel, const FCollisionShape& CollisionShape, const FCollisionQueryParams& Params) const { return false; }
	bool OverlapAnyTestByObjectType(const FVector& Pos, const FQuat& Rot, const FCollisionObjectQueryParams& ObjectQueryParams, const FCollisionShape& CollisionShape) const { return false; }
	bool OverlapMultiByObjectType(TArray<FOverlapResult>& OutOverlaps, const FVector& Pos, const FQuat& Rot, const FCollisionObjectQueryParams& ObjectQueryParams, const FCollisionShape& CollisionShape, const FCollisionQueryParams& Params) const { return false; }
	bool ComponentOverlapMulti(TArray<FOverlapResult>& OutOverlaps, const UPrimitiveComponent* PrimComp, const FVector& Pos, const FQuat& Rot, const FComponentQueryParams& Params, const FCollisionObjectQueryParams& ObjectQueryParams) const { return false; }
	bool SweepSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, const FQuat& Rot, ECollisionChannel Channel, const FCollisionShape& Shape, const FCollisionQueryParams& Params) const { return false; }
	bool LineTraceMultiByObjectType(TArray<FHitResult>& OutHits, const FVector& Start, const FVector& End, const FCollisionObjectQueryParams& ObjectQueryParams, const FCollisionQueryParams& Params) const { return false; }
	bool LineTraceSingleByChannel(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel, const FCollisionQueryParams& Params) const { return false; }
};
