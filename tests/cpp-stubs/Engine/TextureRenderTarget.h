#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture.h"

/** In Unreal aus TextureResource.h. */
class FTextureRenderTargetResource;

class UTextureRenderTarget : public UTexture
{
public:
	FTextureRenderTargetResource* GameThread_GetRenderTargetResource() { return nullptr; }
};
