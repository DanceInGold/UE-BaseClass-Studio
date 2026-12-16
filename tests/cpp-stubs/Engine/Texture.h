#pragma once
#include "CoreMinimal.h"

/** In Unreal aus TextureResource.h. */
class FTextureResource;

class UTexture : public UObject
{
public:
	FTextureResource* GetResource() const { return nullptr; }
	void UpdateResource() {}
};
