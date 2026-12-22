#pragma once
#include "Dom/JsonValue.h"

class FJsonObject
{
public:
	bool TryGetStringField(const TCHAR* FieldName, FString& OutString) const { return false; }
	bool TryGetArrayField(const TCHAR* FieldName, const TArray<TSharedPtr<FJsonValue>>*& OutArray) const { return false; }
};
