#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "Engine/Scene.h"
#include "ShowFlags.h"

class UTextureRenderTarget2D;

/** In Unreal aus Engine/EngineTypes.h, das dieser Header mitbringt. */
enum ESceneCaptureSource : int { SCS_SceneColorHDR, SCS_SceneColorHDRNoAlpha, SCS_FinalColorLDR, SCS_SceneColorSceneDepth, SCS_SceneDepth, SCS_DeviceDepth, SCS_Normal, SCS_BaseColor, SCS_FinalColorHDR, SCS_FinalToneCurveHDR };

/** In Unreal aus Engine/EngineTypes.h. */
enum class ESceneCapturePrimitiveRenderMode : uint8 { PRM_LegacySceneCapture, PRM_RenderScenePrimitives, PRM_UseShowOnlyList };
namespace ECameraProjectionMode { enum Type : int { Perspective, Orthographic }; }

class USceneCaptureComponent : public USceneComponent
{
public:
	uint8 bCaptureEveryFrame : 1 = 1;
	uint8 bCaptureOnMovement : 1 = 1;
	bool bAlwaysPersistRenderingState = false;
	ESceneCaptureSource CaptureSource = SCS_SceneColorHDR;
	FEngineShowFlags ShowFlags;
	ESceneCapturePrimitiveRenderMode PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_LegacySceneCapture;
	void ShowOnlyActorComponents(AActor* InActor, const bool bIncludeFromChildActors = false) {}
};

class USceneCaptureComponent2D : public USceneCaptureComponent
{
public:
	float FOVAngle = 90.f;
	ECameraProjectionMode::Type ProjectionType = ECameraProjectionMode::Perspective;
	float OrthoWidth = 512.f;
	uint8 bAutoCalculateOrthoPlanes : 1 = 1;
	uint8 bUpdateOrthoPlanes : 1 = 0;
	TObjectPtr<UTextureRenderTarget2D> TextureTarget;
	FPostProcessSettings PostProcessSettings;
	void CaptureScene() {}
};
