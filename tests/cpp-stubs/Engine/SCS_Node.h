#pragma once
#include "CoreMinimal.h"
class UActorComponent;
class USCS_Node : public UObject
{
public:
	TObjectPtr<UActorComponent> ComponentTemplate;
	FName ParentComponentOrVariableName;
	const TArray<USCS_Node*>& GetChildNodes() const { static TArray<USCS_Node*> Nodes; return Nodes; }
	FName GetVariableName() const { return FName(); }
};
