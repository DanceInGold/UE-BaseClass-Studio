#pragma once
#include "CoreMinimal.h"

class FPaths
{
public:
	static FString ProjectContentDir() { return FString(); }
	static FString Combine(const FString& A, const FString& B) { return A; }
};
