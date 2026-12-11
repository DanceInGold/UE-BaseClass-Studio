#pragma once
#include "CoreMinimal.h"
struct FSavePackageArgs;
class UPackage : public UObject
{
public:
	void MarkPackageDirty() {}
	static bool SavePackage(UPackage* InOuter, UObject* InAsset, const TCHAR* Filename, const FSavePackageArgs& SaveArgs) { return true; }
};
inline UPackage* CreatePackage(const TCHAR* PackageName) { return nullptr; }
