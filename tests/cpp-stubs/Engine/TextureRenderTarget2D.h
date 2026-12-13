#pragma once
#include "CoreMinimal.h"
#include "Engine/TextureRenderTarget.h"

/** In Unreal aus PixelFormat.h, das dieser Header mitbringt. */
enum EPixelFormat : uint8 { PF_Unknown = 0, PF_B8G8R8A8 = 2, PF_FloatRGBA = 10 };

class UTextureRenderTarget2D : public UTextureRenderTarget
{
public:
	int32 SizeX = 0;
	int32 SizeY = 0;
	FLinearColor ClearColor;
	void InitCustomFormat(uint32 InSizeX, uint32 InSizeY, EPixelFormat InOverrideFormat, bool bInForceLinearGamma) {}
	void InitAutoFormat(uint32 InSizeX, uint32 InSizeY) {}
	void UpdateResourceImmediate(bool bClearRenderTarget = true) {}
};
