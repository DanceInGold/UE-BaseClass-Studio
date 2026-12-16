#pragma once
#include "CoreMinimal.h"

class FTextureResource
{
};

class FTextureRenderTargetResource : public FTextureResource
{
public:
	bool ReadPixels(TArray<FColor>& OutImageData) { return false; }
};
