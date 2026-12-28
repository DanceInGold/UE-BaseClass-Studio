#pragma once
#include "Dom/JsonValue.h"

class FJsonObject
{
public:
	bool TryGetStringField(const TCHAR* FieldName, FString& OutString) const { return false; }
	bool TryGetArrayField(const TCHAR* FieldName, const TArray<TSharedPtr<FJsonValue>>*& OutArray) const { return false; }
	bool TryGetNumberField(const TCHAR* FieldName, double& OutNumber) const { return false; }
	bool TryGetBoolField(const TCHAR* FieldName, bool& OutBool) const { return false; }
};
