#pragma once
#include "CoreMinimal.h"
class UActorComponent;
class USCS_Node : public UObject
{
public:
	TObjectPtr<UActorComponent> ComponentTemplate;
	FName GetVariableName() const { return FName(); }
};
