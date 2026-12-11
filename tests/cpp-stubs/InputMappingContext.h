#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"
class UInputAction;
class UInputModifier;
struct FEnhancedActionKeyMapping
{
	TArray<TObjectPtr<UInputModifier>> Modifiers;
};
class UInputMappingContext : public UObject
{
public:
	FEnhancedActionKeyMapping& MapKey(const UInputAction* Action, FKey ToKey) { static FEnhancedActionKeyMapping M; return M; }
};
