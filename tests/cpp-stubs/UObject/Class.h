#pragma once
#include "CoreMinimal.h"

class FProperty;

class UStruct : public UObject
{
public:
	/** In Unreal aus UField, nur mit Editor-Daten. */
	bool HasMetaData(const TCHAR*) const { return false; }
	const FString& GetMetaData(const TCHAR*) const { static FString Empty; return Empty; }
	FProperty* FindPropertyByName(FName) const { return nullptr; }
};

class UScriptStruct : public UStruct {};

/** In Unreal liefert Get() die Beschreibung des Structs. */
template <typename StructType> struct TBaseStructure { static UScriptStruct* Get() { return nullptr; } };

struct FTopLevelAssetPath
{
	bool operator==(const FTopLevelAssetPath&) const { return true; }
};

class UClass : public UStruct
{
public:
	FTopLevelAssetPath GetClassPathName() const { return FTopLevelAssetPath(); }
	UClass* GetSuperClass() const { return nullptr; }
	bool IsChildOf(const UStruct* Base) const { return true; }
	UObject* GetDefaultObject(bool bCreateIfNeeded = true) const { return nullptr; }
};

/** In Unreal aus UObject/Script.h. */
enum EFunctionFlags : uint32 { FUNC_None = 0, FUNC_BlueprintCallable = 0x04000000, FUNC_BlueprintPure = 0x10000000 };

class UFunction : public UStruct
{
public:
	bool HasAnyFunctionFlags(EFunctionFlags) const { return false; }
	UClass* GetOwnerClass() const { return nullptr; }
	uint16_t ParmsSize = 0;
	bool IsSignatureCompatibleWith(const UFunction* OtherFunction) const { return true; }
};

class UEnum : public UObject
{
public:
	FString GetNameStringByValue(int64) const { return FString(); }
	int64 GetValueByNameString(const FString&) const { return -1; }
};

/** In Unreal aus UObject/ReflectedTypeAccessors.h, das Class.h mitbringt. */
template <typename EnumType> UEnum* StaticEnum() { static UEnum Enum; return &Enum; }

enum class EUniqueObjectNameOptions : uint8 { None = 0 };
/** In Unreal aus UObject/UObjectGlobals.h. */
inline FName MakeUniqueObjectName(UObject* Outer, const UClass* Class, FName BaseName = NAME_None, EUniqueObjectNameOptions Options = EUniqueObjectNameOptions::None) { return BaseName; }
