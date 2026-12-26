#pragma once
#include "AssetRegistry/AssetData.h"
class IAssetRegistry
{
public:
	static IAssetRegistry& GetChecked() { static IAssetRegistry Registry; return Registry; }
	bool GetAssetsByPath(FName PackagePath, TArray<FAssetData>& OutAssetData, bool bRecursive = false, bool bIncludeOnlyOnDiskAssets = false) const { return true; }
};
