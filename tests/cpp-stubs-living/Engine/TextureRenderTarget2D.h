#pragma once
#include "Engine/Texture2D.h"
#include "TextureResource.h"

enum ERangeCompressionMode { RCM_UNorm, RCM_SNorm, RCM_MinMaxNorm, RCM_MinMax };
struct FReadSurfaceDataFlags { explicit FReadSurfaceDataFlags(ERangeCompressionMode InCompressionMode = RCM_UNorm) {} };
enum ETextureRenderTargetFormat { RTF_R16f, RTF_RG16f, RTF_RGBA16f };

class FTextureRenderTargetResource : public FTextureResource
{
public:
	bool ReadLinearColorPixels(TArray<FLinearColor>& OutImageData, FReadSurfaceDataFlags InFlags = FReadSurfaceDataFlags(RCM_MinMax)) { return false; }
};

class UTextureRenderTarget2D : public UTexture
{
public:
	static UClass* StaticClass() { return nullptr; }
	int32 SizeX = 0;
	int32 SizeY = 0;
	FLinearColor ClearColor;
	TextureAddress AddressX = TA_Wrap;
	TextureAddress AddressY = TA_Wrap;
	ETextureRenderTargetFormat RenderTargetFormat = RTF_RGBA16f;
	uint8 bCanCreateUAV : 1 = 0;
	void InitAutoFormat(uint32 InSizeX, uint32 InSizeY) {}
	void UpdateResourceImmediate(bool bClearRenderTarget = true) {}
	FTextureRenderTargetResource* GameThread_GetRenderTargetResource() { return nullptr; }
};
