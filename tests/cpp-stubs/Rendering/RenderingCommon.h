#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

typedef uint32 SlateIndex;
class ISlateUpdatableInstanceBuffer;
enum class ESlateVertexRounding : uint8 { Disabled, Enabled };

struct FSlateVertex
{
	template <ESlateVertexRounding Rounding>
	static FSlateVertex Make(const FSlateRenderTransform& RenderTransform, const FVector2f& InLocalPosition, const FVector2f& InTexCoord, const FColor& InColor) { return FSlateVertex(); }
};
