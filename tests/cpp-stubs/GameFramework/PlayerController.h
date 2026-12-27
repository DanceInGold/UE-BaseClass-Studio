#pragma once
#include "GameFramework/Controller.h"
#include "Camera/PlayerCameraManager.h"
class ULocalPlayer;
class UInputComponent;
enum class EMouseLockMode : uint8 { DoNotLock, LockOnCapture, LockAlways, LockInFullscreen };

/** Wie in Unreal: wohin Maus und Tastatur gehen. */
struct FInputModeDataBase
{
	virtual ~FInputModeDataBase() = default;
};
struct FInputModeGameOnly : public FInputModeDataBase {};
struct FInputModeGameAndUI : public FInputModeDataBase
{
	FInputModeGameAndUI& SetHideCursorDuringCapture(bool InHideCursorDuringCapture) { return *this; }
	FInputModeGameAndUI& SetLockMouseToViewportBehavior(EMouseLockMode InMouseLockMode) { return *this; }
};

struct FInputModeUIOnly : public FInputModeDataBase
{
	FInputModeUIOnly& SetWidgetToFocus(TSharedPtr<class SWidget> InWidgetToFocus) { return *this; }
	FInputModeUIOnly& SetLockMouseToViewportBehavior(EMouseLockMode InMouseLockMode) { return *this; }
};

class APlayerController : public AController
{
public:
	virtual void GetPlayerViewPoint(FVector& Location, FRotator& Rotation) const {}
	ULocalPlayer* GetLocalPlayer() const { return nullptr; }
	void PushInputComponent(UInputComponent* Input) {}
	bool PopInputComponent(UInputComponent* Input) { return true; }
	void SetViewTargetWithBlend(AActor* NewViewTarget, float BlendTime = 0.f, EViewTargetBlendFunction BlendFunc = VTBlend_Linear, float BlendExp = 0.f, bool bLockOutgoing = false) {}
	AActor* GetViewTarget() const { return nullptr; }
	void SetShowMouseCursor(bool bShow) {}
	uint32 bShowMouseCursor : 1;
	void FlushPressedKeys() {}
	void SetInputMode(const FInputModeDataBase& InData) {}
	void GetViewportSize(int32& SizeX, int32& SizeY) const {}
	void SetMouseLocation(const int X, const int Y) {}
	TObjectPtr<APlayerCameraManager> PlayerCameraManager;
};
