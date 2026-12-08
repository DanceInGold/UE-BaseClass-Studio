#pragma once
#include "CoreMinimal.h"

class APawn;
class UWidgetAnimation;
struct FGeometry {};

class UUserWidget : public UObject
{
public:
	APawn* GetOwningPlayerPawn() const { return nullptr; }
	bool IsAnimationPlaying(const UWidgetAnimation*) const { return false; }
	void PlayAnimation(UWidgetAnimation*, float StartAtTime = 0.f, int32 NumLoopsToPlay = 1) {}
	void StopAnimation(const UWidgetAnimation*) {}
protected:
	virtual void NativeConstruct() {}
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) {}
};
