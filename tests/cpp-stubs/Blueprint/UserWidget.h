#pragma once
#include "CoreMinimal.h"
#include "EngineNames.h"

class APawn;
class UWidgetAnimation;
class UWidgetTree;
class UPanelSlot;

/** Slate-Typen, die in Unreal über UserWidget.h mitkommen. */
struct FSlateLayoutTransform
{
	FSlateLayoutTransform() = default;
	explicit FSlateLayoutTransform(const FVector2f& InTranslation) {}
};
struct FPaintGeometry {};
struct FSlateRenderTransform {};

struct FGeometry
{
	FPaintGeometry ToPaintGeometry() const { return FPaintGeometry(); }
	FPaintGeometry ToPaintGeometry(const FVector2f& InLocalSize, const FSlateLayoutTransform& InLayoutTransform) const { return FPaintGeometry(); }
	FVector2D GetLocalSize() const { return FVector2D(); }
	const FSlateRenderTransform& GetAccumulatedRenderTransform() const { static const FSlateRenderTransform T; return T; }
	FVector2D AbsoluteToLocal(FVector2D Absolute) const { return Absolute; }
	FVector2D LocalToAbsolute(FVector2D Local) const { return Local; }
	bool IsUnderLocation(const FVector2D& AbsoluteCoordinate) const { return false; }
};
struct FPaintArgs {};
struct FSlateRect {};
class FSlateWindowElementList {};
struct FWidgetStyle
{
	const FLinearColor& GetColorAndOpacityTint() const { return Tint; }
	FLinearColor Tint;
};
struct FKey
{
	FKey() = default;
	FKey(const TCHAR*) {}
	bool operator==(const FKey&) const { return true; }
	bool operator!=(const FKey&) const { return false; }
	bool IsValid() const { return false; }
	FString ToString() const { return FString(); }
};
class FKeyEvent
{
public:
	FKey GetKey() const { return FKey(); }
	bool IsRepeat() const { return false; }
};

/** Slate- und UMG-Typen, die in Unreal über Widget.h (SlateWrapperTypes, Margin, SlateEnums) mitkommen. */
enum class ESlateVisibility : uint8 { Visible, Collapsed, Hidden, HitTestInvisible, SelfHitTestInvisible };
enum EHorizontalAlignment : int { HAlign_Fill, HAlign_Left, HAlign_Center, HAlign_Right };
enum EVerticalAlignment : int { VAlign_Fill, VAlign_Top, VAlign_Center, VAlign_Bottom };
struct FMargin
{
	FMargin() = default;
	FMargin(float Uniform) {}
	FMargin(float Horizontal, float Vertical) {}
	FMargin(float InLeft, float InTop, float InRight, float InBottom) {}
};
namespace ESlateSizeRule { enum Type { Automatic, Fill }; }
struct FSlateChildSize
{
	FSlateChildSize() = default;
	explicit FSlateChildSize(ESlateSizeRule::Type InRule) {}
};
class FReply
{
public:
	static FReply Handled() { return FReply(); }
	static FReply Unhandled() { return FReply(); }
	FReply& CaptureMouse(TSharedRef<class SWidget> InMouseCaptor) { return *this; }
	FReply& ReleaseMouseCapture() { return *this; }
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
		: AllottedGeometry(InAllottedGeometry), OutDrawElements(InOutDrawElements), WidgetStyle(InWidgetStyle), MaxLayer(InLayerId) {}
	const FGeometry& AllottedGeometry;
	FSlateWindowElementList& OutDrawElements;
	const FWidgetStyle& WidgetStyle;
	int32 MaxLayer = 0;
};

class UWidget : public UObject, protected BcsEngineNames::UWidgetNames
{
public:
	const FGeometry& GetCachedGeometry() const { return CachedGeometry; }
	void SetVisibility(ESlateVisibility InVisibility) {}
	void SetRenderTransformAngle(float Angle) {}
	bool IsDesignTime() const { return false; }
	/** Wie in Unreal: jedes Widget hat einen Member Slot. Ein Parameter oder eine lokale Variable Slot verdeckt ihn (C4458). */
	TObjectPtr<UPanelSlot> Slot;
	/** Weitere Member von UWidget, die eine lokale Variable gleichen Namens verdeckt (MSVC C4458). */
	ESlateVisibility Visibility = ESlateVisibility::Visible;
	float RenderOpacity = 1.f;
	FText ToolTipText;
	FVector2D RenderTransformPivot;
	bool bIsVolatile = false;
	bool bIsEnabled = true;
private:
	FGeometry CachedGeometry;
};

class UUserWidget : public UWidget, protected BcsEngineNames::UUserWidgetNames
{
public:
	APawn* GetOwningPlayerPawn() const { return nullptr; }
	UWidget* GetWidgetFromName(const FName& Name) const { return nullptr; }
	class APlayerController* GetOwningPlayer() const { return nullptr; }
	bool IsAnimationPlaying(const UWidgetAnimation*) const { return false; }
	void PlayAnimation(UWidgetAnimation*, float StartAtTime = 0.f, int32 NumLoopsToPlay = 1) {}
	void StopAnimation(const UWidgetAnimation*) {}
	void SetIsFocusable(bool bInIsFocusable) {}
	void AddToViewport(int32 ZOrder = 0) {}
	void RemoveFromParent() {}
	TSharedRef<class SWidget> TakeWidget() { return TSharedRef<class SWidget>(); }
	void SetColorAndOpacity(FLinearColor InColorAndOpacity) {}
	const FLinearColor& GetColorAndOpacity() const { return ColorAndOpacity; }
	FLinearColor ColorAndOpacity;
	TObjectPtr<UWidgetTree> WidgetTree;
	/** Weitere Member von UUserWidget, die eine lokale Variable gleichen Namens verdeckt (MSVC C4458), z. B. Padding. */
	FMargin Padding;
	FLinearColor ForegroundColor;
	int32 Priority = 0;
	bool bIsFocusable = false;
	bool bStopAction = false;
	TObjectPtr<UWidget> DesiredFocusWidget;
	TObjectPtr<UObject> InputComponent;
protected:
	virtual void NativeOnInitialized() {}
	virtual void NativeConstruct() {}
	virtual void NativeDestruct() {}
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) {}
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const { return LayerId; }
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) { return FReply::Unhandled(); }
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) { return FReply::Unhandled(); }
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) {}
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) { return FReply::Unhandled(); }
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) { return FReply::Unhandled(); }
};

/** Wie in Unreal: erzeugt ein User Widget, der Besitzer ist ein Widget, eine Welt oder ein Player Controller. */
template <typename WidgetT = UUserWidget, typename OwnerType = UObject*>
WidgetT* CreateWidget(OwnerType OwningObject, TSubclassOf<UUserWidget> UserWidgetClass = nullptr, FName WidgetName = NAME_None)
{
	static_assert(std::is_base_of_v<UUserWidget, WidgetT>, "CreateWidget braucht ein User Widget");
	return nullptr;
}
