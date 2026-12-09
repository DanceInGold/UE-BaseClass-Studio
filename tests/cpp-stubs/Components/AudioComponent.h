#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

class UAudioComponent : public USceneComponent
{
public:
	bool IsPlaying() const { return false; }
	virtual void FadeIn(float FadeInDuration, float FadeVolumeLevel = 1.f, float StartTime = 0.f) {}
	virtual void FadeOut(float FadeOutDuration, float FadeVolumeLevel) {}
	virtual void Stop() {}
};
