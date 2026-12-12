#pragma once
#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class UTexture;

class UCanvas : public UObject
{
public:
	float ClipX = 0.f;
	float ClipY = 0.f;
	void K2_DrawTexture(UTexture* RenderTexture, FVector2D ScreenPosition, FVector2D ScreenSize, FVector2D CoordinatePosition, FVector2D CoordinateSize = FVector2D(1.0, 1.0),
		FLinearColor RenderColor = FLinearColor(1.f, 1.f, 1.f, 1.f), EBlendMode BlendMode = BLEND_Translucent, float Rotation = 0.f, FVector2D PivotPoint = FVector2D(0.5, 0.5)) {}
};
