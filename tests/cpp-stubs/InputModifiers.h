#pragma once
#include "CoreMinimal.h"
class UInputModifier : public UObject {};
class UInputModifierNegate : public UInputModifier
{
public:
	bool bX = true;
	bool bY = true;
	bool bZ = true;
};
enum class EInputAxisSwizzle : uint8 { YXZ, ZYX, XZY, YZX, ZXY };
class UInputModifierSwizzleAxis : public UInputModifier
{
public:
	EInputAxisSwizzle Order = EInputAxisSwizzle::YXZ;
};
