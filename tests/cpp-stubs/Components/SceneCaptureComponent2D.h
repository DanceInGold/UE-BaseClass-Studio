#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
#include "ShowFlags.h"

class UTextureRenderTarget2D;

/** In Unreal aus Engine/EngineTypes.h, das dieser Header mitbringt. */
enum ESceneCaptureSource : int { SCS_SceneColorHDR, SCS_SceneColorHDRNoAlpha, SCS_FinalColorLDR, SCS_SceneColorSceneDepth, SCS_SceneDepth, SCS_DeviceDepth, SCS_Normal, SCS_BaseColor, SCS_FinalColorHDR, SCS_FinalToneCurveHDR };

class USceneCaptureComponent : public USceneComponent
{
public:
	uint8 bCaptureEveryFrame : 1 = 1;
	uint8 bCaptureOnMovement : 1 = 1;
	bool bAlwaysPersistRenderingState = false;
	ESceneCaptureSource CaptureSource = SCS_SceneColorHDR;
	FEngineShowFlags ShowFlags;
};

class USceneCaptureComponent2D : public USceneCaptureComponent
{
public:
	float FOVAngle = 90.f;
	TObjectPtr<UTextureRenderTarget2D> TextureTarget;
	FPostProcessSettings PostProcessSettings;
	void CaptureScene() {}
};
