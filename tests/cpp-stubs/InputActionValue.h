#pragma once
#include "CoreMinimal.h"
enum class EInputActionValueType : uint8 { Boolean, Axis1D, Axis2D, Axis3D };
struct FInputActionValue
{
	template <typename T> T Get() const;
};
template <> inline bool FInputActionValue::Get<bool>() const { return false; }
template <> inline float FInputActionValue::Get<float>() const { return 0.f; }
template <> inline FVector2D FInputActionValue::Get<FVector2D>() const { return FVector2D(); }
