#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonValue.h"

/**
 * JSON helpers shared by several .cpp files of the plugin.
 *
 * Kept here on purpose instead of in an anonymous namespace per file: Unreal merges the .cpp files
 * of a module into one translation unit in unity builds. Two helpers with the same name in anonymous
 * namespaces are then defined twice (MSVC C2084). scripts/check-unity.mjs checks this before every build.
 */
namespace BcsJson
{
	inline TArray<TSharedPtr<FJsonValue>> ToJsonArray(const TArray<FString>& Values)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		Out.Reserve(Values.Num());
		for (const FString& Value : Values)
		{
			Out.Add(MakeShared<FJsonValueString>(Value));
		}
		return Out;
	}
}
