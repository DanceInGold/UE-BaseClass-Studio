#pragma once
#include "CoreMinimal.h"
#include "EngineNames.h"
#include "Blueprint/UserWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"

/** Wie in Unreal: Grundklasse aller Slate-Widgets. */
class SWidget : protected BcsEngineNames::SWidgetNames
{
public:
	virtual ~SWidget() = default;
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) {}
	virtual bool SupportsKeyboardFocus() const { return false; }
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) { return FReply::Unhandled(); }
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) { return FReply::Unhandled(); }
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) { return FReply::Unhandled(); }
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) { return FReply::Unhandled(); }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) { return FReply::Unhandled(); }
	void ForceVolatile(bool bForce) {}
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const = 0;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const = 0;
protected:
	template <typename T> static TSharedRef<T> SharedThis(T* This) { return TSharedRef<T>(); }
};

class SLeafWidget : public SWidget {};
