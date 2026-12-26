#pragma once
#ifndef UE_ARRAY_COUNT
#define UE_ARRAY_COUNT(Array) (sizeof(Array) / sizeof((Array)[0]))
#endif
#include "CoreMinimal.h"

struct FScreenshotRequest
{
	static void RequestScreenshot(const FString& InFilename, bool bInShowUI, bool bAddFilenameSuffix, bool bHdrScreenshot = false) {}
};
