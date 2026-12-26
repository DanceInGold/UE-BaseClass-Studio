#pragma once
#include "Engine/StreamableManager.h"
class UAssetManager : public UObject
{
public:
	static FStreamableManager& GetStreamableManager() { static FStreamableManager Manager; return Manager; }
};
