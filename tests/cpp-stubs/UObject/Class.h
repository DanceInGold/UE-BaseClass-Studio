#pragma once
#include "CoreMinimal.h"
class UClass : public UObject
{
public:
	UClass* GetSuperClass() const { return nullptr; }
	UObject* GetDefaultObject(bool bCreateIfNeeded = true) const { return nullptr; }
};
