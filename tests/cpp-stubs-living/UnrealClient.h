#pragma once
#include "CoreMinimal.h"

struct FScreenshotRequest
{
	static void RequestScreenshot(const FString& InFilename, bool bInShowUI, bool bAddFilenameSuffix, bool bHdrScreenshot = false) {}
};
