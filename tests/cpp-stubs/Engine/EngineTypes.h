#pragma once
#include "CoreMinimal.h"
#include "Engine/HitResult.h"
enum ECollisionChannel : int { ECC_WorldStatic, ECC_Visibility = 0, ECC_Camera = 1, ECC_Pawn = 3, ECC_PhysicsBody = 5, ECC_Vehicle = 6 };

/** Wie in Unreal: Mischart beim Zeichnen, z. B. für UCanvas::K2_DrawTexture. */
enum EBlendMode : int { BLEND_Opaque, BLEND_Masked, BLEND_Translucent, BLEND_Additive };

enum class ETeleportType : uint8 { None, TeleportPhysics, ResetPhysics };

namespace EEndPlayReason
{
	enum Type : int { Destroyed, LevelTransition, EndPlayInEditor, RemovedFromWorld, Quit };
}

enum ETickingGroup : int { TG_PrePhysics, TG_StartPhysics, TG_DuringPhysics, TG_EndPhysics, TG_PostPhysics, TG_PostUpdateWork };

enum EMovementMode : int { MOVE_None, MOVE_Walking, MOVE_NavWalking, MOVE_Falling, MOVE_Swimming, MOVE_Flying, MOVE_Custom };

struct FCollisionShape
{
	static FCollisionShape MakeCapsule(float Radius, float HalfHeight) { return FCollisionShape(); }
	static FCollisionShape MakeBox(const FVector& BoxHalfExtent) { return FCollisionShape(); }
	static FCollisionShape MakeSphere(float Radius) { return FCollisionShape(); }
};

namespace ECollisionEnabled
{
	enum Type : int { NoCollision, QueryOnly, PhysicsOnly, QueryAndPhysics };
}

namespace EComponentMobility
{
	enum Type : int { Static, Stationary, Movable };
}

enum ECollisionResponse : int { ECR_Ignore, ECR_Overlap, ECR_Block };
struct FCollisionResponseContainer
{
	bool SetResponse(ECollisionChannel Channel, ECollisionResponse NewResponse) { return true; }
	ECollisionResponse GetResponse(ECollisionChannel Channel) const { return ECR_Block; }
};
enum EObjectTypeQuery : int { ObjectTypeQuery1, ObjectTypeQuery_MAX = 32 };
/** Wie in Unreal: ObjectTypeQuery_MAX, wenn der Kanal ein Trace-Kanal ist. */
class UEngineTypes : public UObject
{
public:
	static EObjectTypeQuery ConvertToObjectType(ECollisionChannel CollisionChannel) { return ObjectTypeQuery1; }
};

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
