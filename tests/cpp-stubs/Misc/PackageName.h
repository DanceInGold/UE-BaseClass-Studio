#pragma once
#include "CoreMinimal.h"
class FPackageName
{
public:
	static FString LongPackageNameToFilename(const FString& InLongPackageName, const FString& InExtension = FString()) { return FString(); }
	static const FString& GetAssetPackageExtension() { static FString E; return E; }
};
