#pragma once
#include "CoreMinimal.h"

class FProperty;

class UStruct : public UObject
{
public:
	FProperty* FindPropertyByName(FName) const { return nullptr; }
};

class UScriptStruct : public UStruct {};

class UClass : public UStruct
{
public:
	UClass* GetSuperClass() const { return nullptr; }
	UObject* GetDefaultObject(bool bCreateIfNeeded = true) const { return nullptr; }
};

class UFunction : public UStruct
{
public:
	uint16_t ParmsSize = 0;
};

class UEnum : public UObject
{
public:
	FString GetNameStringByValue(int64) const { return FString(); }
};
