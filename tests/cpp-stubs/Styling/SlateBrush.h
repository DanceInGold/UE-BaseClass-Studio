#pragma once
#include "CoreMinimal.h"

/** Wie in Unreal: ein Bild (Textur oder Material) mit Größe und Zeichenart. */
struct FSlateBrush
{
	UObject* GetResourceObject() const { return nullptr; }
	void SetResourceObject(UObject* InResourceObject) {}
	FVector2f ImageSize = FVector2f(32.f, 32.f);
};
