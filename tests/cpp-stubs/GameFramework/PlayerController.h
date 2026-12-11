#pragma once
#include "GameFramework/Controller.h"
#include "Camera/PlayerCameraManager.h"
class ULocalPlayer;
class UInputComponent;
class APlayerController : public AController
{
public:
	ULocalPlayer* GetLocalPlayer() const { return nullptr; }
	void PushInputComponent(UInputComponent* Input) {}
	bool PopInputComponent(UInputComponent* Input) { return true; }
	void SetViewTargetWithBlend(AActor* NewViewTarget, float BlendTime = 0.f, EViewTargetBlendFunction BlendFunc = VTBlend_Linear, float BlendExp = 0.f, bool bLockOutgoing = false) {}
	AActor* GetViewTarget() const { return nullptr; }
	TObjectPtr<APlayerCameraManager> PlayerCameraManager;
};
