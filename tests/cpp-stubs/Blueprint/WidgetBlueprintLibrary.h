#pragma once
#include "Blueprint/UserWidget.h"

class UFont;

class UWidgetBlueprintLibrary : public UObject
{
public:
	static void DrawLine(FPaintContext& Context, FVector2D PositionA, FVector2D PositionB, FLinearColor Tint = FLinearColor(1.f, 1.f, 1.f, 1.f), bool bAntiAlias = true, float Thickness = 1.0f) {}
	static void DrawTextFormatted(FPaintContext& Context, const FText& Text, FVector2D Position, UFont* Font, int32 FontSize = 16, FName FontTypeFace = FName(TEXT("Regular")), FLinearColor Tint = FLinearColor(1.f, 1.f, 1.f, 1.f)) {}
};
