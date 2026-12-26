#pragma once
#include "CoreMinimal.h"
class UMaterialInterface;
class UTextureRenderTarget2D;
class UKismetRenderingLibrary
{
public:
	static void DrawMaterialToRenderTarget(UObject* WorldContextObject, UTextureRenderTarget2D* TextureRenderTarget, UMaterialInterface* Material) {}
};
