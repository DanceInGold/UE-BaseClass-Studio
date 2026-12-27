#pragma once
#include "GameFramework/Actor.h"
enum EViewTargetBlendFunction : int { VTBlend_Linear, VTBlend_Cubic, VTBlend_EaseIn, VTBlend_EaseOut, VTBlend_EaseInOut, VTBlend_PreBlended };
class APlayerCameraManager : public AActor
{
public:
	FVector GetCameraLocation() const { return FVector(); }
	FRotator GetCameraRotation() const { return FRotator(); }
	void SetGameCameraCutThisFrame() {}
	virtual void StartCameraFade(float FromAlpha, float ToAlpha, float Duration, FLinearColor Color, bool bShouldFadeAudio = false, bool bHoldWhenFinished = false) {}
	virtual void SetManualCameraFade(float InFadeAmount, FLinearColor Color, bool bInFadeAudio) {}
};
