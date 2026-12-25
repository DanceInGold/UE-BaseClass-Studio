#pragma once

#include "CoreMinimal.h"
#include "GerstnerWaterWaves.h"
#include "BcsLivingWaves.generated.h"

/** Hands the waves of the living world to the Water plugin, so ships float on exactly the sea that is drawn. */
UCLASS()
class BCSLIVINGWORLD_API UBcsLivingWaves : public UGerstnerWaterWaveGeneratorBase
{
	GENERATED_BODY()

public:
	/** Direction, length and height of every wave, in the order of the material. */
	TArray<FGerstnerWave> Waves;

	virtual void GenerateGerstnerWaves_Implementation(TArray<FGerstnerWave>& OutWaves) const override;
};
