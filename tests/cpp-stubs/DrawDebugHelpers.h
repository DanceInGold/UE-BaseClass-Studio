#pragma once
#include "CoreMinimal.h"
inline void DrawDebugSphere(const UWorld*, const FVector&, float Radius, int32 Segments, const FColor&, bool bPersistent, float LifeTime, uint8 DepthPriority, float Thickness) {}
inline void DrawDebugLine(const UWorld*, const FVector&, const FVector&, const FColor&, bool bPersistent, float LifeTime, uint8 DepthPriority, float Thickness) {}
inline void DrawDebugString(const UWorld*, const FVector&, const FString&, class AActor* TestBaseActor, const FColor&, float Duration, bool bDrawShadow) {}
