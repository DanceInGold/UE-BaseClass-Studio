#pragma once
#include "CoreMinimal.h"
class FAssetRegistryModule
{
public:
	static void AssetCreated(UObject* NewAsset) {}
};
