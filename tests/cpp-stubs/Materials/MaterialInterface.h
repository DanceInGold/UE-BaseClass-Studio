#pragma once
#include "CoreMinimal.h"

class UMaterial;
class UMaterialInterface : public UObject
{
public:
	virtual UMaterial* GetMaterial() { return nullptr; }
	virtual const UMaterial* GetMaterial() const { return nullptr; }
};
