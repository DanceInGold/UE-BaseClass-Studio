#pragma once
#include "UObject/UnrealType.h"

class FEnumProperty : public FProperty
{
public:
	FNumericProperty* GetUnderlyingProperty() const { return nullptr; }
	UEnum* GetEnum() const { return nullptr; }
};
