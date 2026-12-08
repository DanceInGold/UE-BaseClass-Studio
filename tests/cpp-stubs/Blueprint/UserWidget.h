#pragma once
#include "CoreMinimal.h"

class APawn;
class UWidgetAnimation;

/** Slate-Typen, die in Unreal über UserWidget.h mitkommen. */
struct FGeometry
{
	FVector2D GetLocalSize() const { return FVector2D(); }
	FVector2D AbsoluteToLocal(FVector2D Absolute) const { return Absolute; }
	FVector2D LocalToAbsolute(FVector2D Local) const { return Local; }
};
struct FPaintArgs {};
struct FSlateRect {};
class FSlateWindowElementList {};
struct FWidgetStyle {};
struct FKey
{
	bool operator==(const FKey&) const { return true; }
};
class FReply
{
public:
	static FReply Handled() { return FReply(); }
	static FReply Unhandled() { return FReply(); }
};
class FPointerEvent
{
public:
	FVector2D GetScreenSpacePosition() const { return FVector2D(); }
	FKey GetEffectingButton() const { return FKey(); }
	float GetWheelDelta() const { return 0.f; }
};

struct FPaintContext
{
	FPaintContext(const FGeometry& InAllottedGeometry, const FSlateRect& InMyCullingRect, FSlateWindowElementList& InOutDrawElements, const int32 InLayerId, const FWidgetStyle& InWidgetStyle, const bool bInParentEnabled)
		: MaxLayer(InLayerId) {}
	int32 MaxLayer = 0;
};

class UWidget : public UObject
{
public:
	const FGeometry& GetCachedGeometry() const { return CachedGeometry; }
private:
	FGeometry CachedGeometry;
};

class UUserWidget : public UWidget
{
public:
	APawn* GetOwningPlayerPawn() const { return nullptr; }
	bool IsAnimationPlaying(const UWidgetAnimation*) const { return false; }
	void PlayAnimation(UWidgetAnimation*, float StartAtTime = 0.f, int32 NumLoopsToPlay = 1) {}
	void StopAnimation(const UWidgetAnimation*) {}
protected:
	virtual void NativeConstruct() {}
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) {}
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const { return LayerId; }
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) { return FReply::Unhandled(); }
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) { return FReply::Unhandled(); }
};
