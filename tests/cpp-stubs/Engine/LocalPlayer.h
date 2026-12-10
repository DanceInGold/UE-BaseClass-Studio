#pragma once
#include "CoreMinimal.h"
class ULocalPlayer : public UObject
{
public:
	template <typename T> T* GetSubsystem() const { return nullptr; }
};
