#pragma once
#include "CoreMinimal.h"
/** Wie in Unreal: Ort, Richtung und Blickwinkel einer Kamera. */
struct FMinimalViewInfo
{
	FVector Location;
	FRotator Rotation;
	float FOV = 90.f;
};
