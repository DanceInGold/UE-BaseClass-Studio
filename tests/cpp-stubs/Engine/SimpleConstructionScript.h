#pragma once
#include "CoreMinimal.h"
class USCS_Node;
class USimpleConstructionScript : public UObject
{
public:
	const TArray<USCS_Node*>& GetAllNodes() const { static TArray<USCS_Node*> Nodes; return Nodes; }
};
