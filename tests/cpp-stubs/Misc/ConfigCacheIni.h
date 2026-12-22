#pragma once
#include "CoreMinimal.h"

class FConfigCacheIni
{
public:
	bool GetBool(const TCHAR* Section, const TCHAR* Key, bool& Value, const FString& Filename) { return false; }
};
extern FConfigCacheIni* GConfig;
extern FString GEngineIni;
