#pragma once
#include "GameFramework/Actor.h"
class UWaterBodyComponent; class UWaterWavesBase;
class AWaterBody : public AActor { public: void SetWaterWaves(UWaterWavesBase* InWaterWaves) {} UWaterWavesBase* GetWaterWaves() const { return nullptr; } UWaterBodyComponent* GetWaterBodyComponent() const { return nullptr; } };
