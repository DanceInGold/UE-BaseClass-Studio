#pragma once
#include "CoreMinimal.h"
class UInputMappingContext;
class UEnhancedInputLocalPlayerSubsystem : public UObject
{
public:
	void AddMappingContext(const UInputMappingContext* MappingContext, int32 Priority) {}
	void RemoveMappingContext(const UInputMappingContext* MappingContext) {}
};
