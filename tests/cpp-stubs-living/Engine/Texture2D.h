#pragma once
#include "Engine/Texture.h"
enum EPixelFormat { PF_Unknown, PF_R32_FLOAT, PF_FloatRGBA };
enum TextureFilter { TF_Nearest, TF_Bilinear };
enum TextureAddress { TA_Wrap, TA_Clamp };
struct FTexturePlatformData;
class UTexture2D : public UTexture
{
public:
	uint8 SRGB : 1 = 0;
	TextureFilter Filter = TF_Bilinear;
	TextureAddress AddressX = TA_Wrap;
	TextureAddress AddressY = TA_Wrap;
	static UTexture2D* CreateTransient(int32 InSizeX, int32 InSizeY, EPixelFormat InFormat = PF_Unknown, const FName InName = NAME_None) { return nullptr; }
	int32 GetSizeX() const { return 0; }
	FTexturePlatformData* GetPlatformData() { return nullptr; }
};
