#pragma once
#include "CoreMinimal.h"
#include "UObject/Class.h"
class USimpleConstructionScript;
class UBlueprintGeneratedClass : public UClass
{
public:
	TObjectPtr<USimpleConstructionScript> SimpleConstructionScript;
};
