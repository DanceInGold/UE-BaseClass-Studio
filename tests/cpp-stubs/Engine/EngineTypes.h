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
