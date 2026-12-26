#pragma once
#include "Components/SceneComponent.h"
struct FPostProcessSettings
{
	uint8 bOverride_WhiteTemp : 1; uint8 bOverride_ColorSaturation : 1; uint8 bOverride_ColorContrast : 1; uint8 bOverride_ColorGain : 1;
	uint8 bOverride_ColorSaturationShadows : 1; uint8 bOverride_VignetteIntensity : 1; uint8 bOverride_BloomIntensity : 1; uint8 bOverride_AutoExposureBias : 1; uint8 bOverride_AutoExposureSpeedDown : 1; float AutoExposureSpeedDown;
	uint8 bOverride_LocalExposureHighlightContrastScale : 1; uint8 bOverride_LocalExposureShadowContrastScale : 1;
	float WhiteTemp; FVector4 ColorSaturation; FVector4 ColorContrast; FVector4 ColorGain; FVector4 ColorSaturationShadows;
	float VignetteIntensity; float BloomIntensity; float AutoExposureBias;
	float LocalExposureHighlightContrastScale; float LocalExposureShadowContrastScale;
};
class UPostProcessComponent : public USceneComponent
{
public:
	FPostProcessSettings Settings;
	float Priority = 0.f;
	float BlendWeight = 1.f;
	uint32 bEnabled : 1 = 1;
	uint32 bUnbound : 1 = 1;
};
