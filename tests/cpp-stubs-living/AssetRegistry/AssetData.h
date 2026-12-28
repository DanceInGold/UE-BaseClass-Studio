#pragma once
#include "CoreMinimal.h"
#include "UObject/Class.h"
struct FAssetData
{
	FTopLevelAssetPath AssetClassPath;
	FSoftObjectPath GetSoftObjectPath() const { return FSoftObjectPath(); }
	UObject* GetAsset() const { return nullptr; }
};
