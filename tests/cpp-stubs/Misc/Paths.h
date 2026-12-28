#pragma once
#include "CoreMinimal.h"

class FPaths
{
public:
	static FString ProjectContentDir() { return FString(); }
	static FString ProjectSavedDir() { return FString(); }
	static FString ProjectDir() { return FString(); }
	static FString GetBaseFilename(const FString& InPath, bool bRemovePath = true) { return FString(); }
	static FString ConvertRelativePathToFull(const FString& InPath) { return FString(); }
	template <typename... T> static FString Combine(const FString& A, const T&... Rest) { return A; }
};
