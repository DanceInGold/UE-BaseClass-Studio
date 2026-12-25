#pragma once
#include "CoreMinimal.h"

class FPaths
{
public:
	static FString ProjectContentDir() { return FString(); }
	template <typename... T> static FString Combine(const FString& A, const T&... Rest) { return A; }
};
