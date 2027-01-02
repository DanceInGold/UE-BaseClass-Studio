#pragma once
#include "CoreMinimal.h"
inline void DrawDebugSphere(const UWorld*, const FVector&, float Radius, int32 Segments, const FColor&, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
inline void DrawDebugLine(const UWorld*, const FVector&, const FVector&, const FColor&, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
inline void DrawDebugString(const UWorld*, const FVector&, const FString&, class AActor* TestBaseActor = nullptr, const FColor& = FColor::White, float Duration = -1.f, bool bDrawShadow = false, float FontScale = 1.f) {}
inline void DrawDebugDirectionalArrow(const UWorld*, const FVector& Start, const FVector& End, float ArrowSize, const FColor&, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
inline void DrawDebugCircle(const UWorld*, const FVector& Center, float Radius, int32 Segments, const FColor&, bool bPersistent, float LifeTime, uint8 DepthPriority, float Thickness, FVector YAxis, FVector ZAxis, bool bDrawAxis = true) {}
inline void DrawDebugCamera(const UWorld*, const FVector& Location, const FRotator& Rotation, float FOVDeg, float Scale = 1.f, const FColor& = FColor::White, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0) {}
inline void DrawDebugCapsule(const UWorld*, const FVector& Center, float HalfHeight, float Radius, const FQuat& Rotation, const FColor&, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
inline void DrawDebugCoordinateSystem(const UWorld*, const FVector& AxisLoc, const FRotator& AxisRot, float Scale, bool bPersistentLines = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
inline void DrawDebugPoint(const UWorld*, const FVector& Position, float Size, const FColor&, bool bPersistentLines = false, float LifeTime = -1.f, uint8 DepthPriority = 0) {}
inline void DrawDebugBox(const UWorld*, const FVector& Center, const FVector& Extent, const FQuat& Rotation, const FColor&, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
inline void DrawDebugBox(const UWorld*, const FVector& Center, const FVector& Extent, const FColor&, bool bPersistent = false, float LifeTime = -1.f, uint8 DepthPriority = 0, float Thickness = 0.f) {}
