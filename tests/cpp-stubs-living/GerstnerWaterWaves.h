#pragma once
#include "WaterWaves.h"
struct FGerstnerWave
{
	FVector Direction; float WaveLength = 0.f; float Amplitude = 0.f; float Steepness = 0.f; FVector2D WaveVector; float WaveSpeed = 0.f; float PhaseOffset = 0.f;
};
class UGerstnerWaterWaveGeneratorBase : public UObject { public: virtual void GenerateGerstnerWaves_Implementation(TArray<FGerstnerWave>& OutWaves) const {} };
class UGerstnerWaterWaves : public UWaterWaves
{
public:
	TObjectPtr<UGerstnerWaterWaveGeneratorBase> GerstnerWaveGenerator;
	const TArray<FGerstnerWave>& GetGerstnerWaves() const { static TArray<FGerstnerWave> W; return W; }
	void RecomputeWaves(bool bAllowBPScript) {}
};
