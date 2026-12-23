#pragma once
#include "CoreMinimal.h"

/** Verweis auf Textur oder Material beim Zeichnen. */
struct FSlateResourceHandle {};

/** Wie in Unreal: ein Bild (Textur oder Material) mit Größe und Zeichenart. */
struct FSlateBrush
{
	UObject* GetResourceObject() const { return nullptr; }
	void SetResourceObject(UObject* InResourceObject) {}
	const FSlateResourceHandle& GetRenderingResource() const { static const FSlateResourceHandle Handle; return Handle; }
	FVector2f ImageSize = FVector2f(32.f, 32.f);
};
