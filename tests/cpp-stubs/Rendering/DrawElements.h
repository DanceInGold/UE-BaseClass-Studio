#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"

enum class ESlateDrawEffect : uint8 { None = 0, NoBlending = 1 << 0, IgnoreTextureAlpha = 1 << 6 };

/** Wie in Unreal: legt Zeichenelemente in der Liste eines Fensters an. */
class FSlateDrawElement
{
public:
	enum ERotationSpace { RelativeToElement, RelativeToWorld };
	static void MakeRotatedBox(FSlateWindowElementList& ElementList, uint32 InLayer, const FPaintGeometry& PaintGeometry, const FSlateBrush* InBrush,
		ESlateDrawEffect InDrawEffects = ESlateDrawEffect::None, float Angle = 0.f, TOptional<FVector2f> InRotationPoint = TOptional<FVector2f>(),
		ERotationSpace RotationSpace = RelativeToElement, const FLinearColor& InTint = FLinearColor(1.f, 1.f, 1.f, 1.f)) {}
	static void MakeBox(FSlateWindowElementList& ElementList, uint32 InLayer, const FPaintGeometry& PaintGeometry, const FSlateBrush* InBrush,
		ESlateDrawEffect InDrawEffects = ESlateDrawEffect::None, const FLinearColor& InTint = FLinearColor(1.f, 1.f, 1.f, 1.f)) {}
};
