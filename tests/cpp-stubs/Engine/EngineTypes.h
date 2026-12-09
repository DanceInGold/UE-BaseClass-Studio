#pragma once
#include "CoreMinimal.h"
#include "Engine/HitResult.h"
enum ECollisionChannel : int { ECC_Visibility = 0 };

namespace ECollisionEnabled
{
	enum Type : int { NoCollision, QueryOnly, PhysicsOnly, QueryAndPhysics };
}

namespace EComponentMobility
{
	enum Type : int { Static, Stationary, Movable };
}

struct FCollisionResponseContainer {};

struct FDetachmentTransformRules
{
	static const FDetachmentTransformRules KeepWorldTransform;
};
inline const FDetachmentTransformRules FDetachmentTransformRules::KeepWorldTransform;

struct FAttachmentTransformRules
{
	static const FAttachmentTransformRules KeepRelativeTransform;
	static const FAttachmentTransformRules KeepWorldTransform;
	static const FAttachmentTransformRules SnapToTargetNotIncludingScale;
};
inline const FAttachmentTransformRules FAttachmentTransformRules::KeepRelativeTransform;
inline const FAttachmentTransformRules FAttachmentTransformRules::KeepWorldTransform;
inline const FAttachmentTransformRules FAttachmentTransformRules::SnapToTargetNotIncludingScale;

namespace EAttachLocation
{
	enum Type : int { KeepRelativeOffset, KeepWorldPosition, SnapToTarget, SnapToTargetIncludingScale };
}

enum class ESpawnActorCollisionHandlingMethod : uint8 { Undefined, AlwaysSpawn, AdjustIfPossibleButAlwaysSpawn, AdjustIfPossibleButDontSpawnIfColliding, DontSpawnIfColliding };
