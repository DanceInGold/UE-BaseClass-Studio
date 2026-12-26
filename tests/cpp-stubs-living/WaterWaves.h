#pragma once
#include "CoreMinimal.h"
class UWaterWavesBase : public UObject { public: virtual float GetWaveHeightAtPosition(const FVector& InPosition, float InWaterDepth, float InTime, FVector& OutNormal) const { return 0.f; } };
class UWaterWaves : public UWaterWavesBase {};
