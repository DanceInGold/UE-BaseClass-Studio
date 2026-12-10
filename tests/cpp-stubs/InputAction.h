#pragma once
#include "CoreMinimal.h"
#include "InputActionValue.h"
class UInputAction : public UObject
{
public:
	EInputActionValueType ValueType = EInputActionValueType::Boolean;
};
