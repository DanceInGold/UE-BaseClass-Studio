#pragma once
#include "CoreMinimal.h"
#include "UObject/Class.h"

typedef uint64 EPropertyFlags;
constexpr EPropertyFlags CPF_Parm = 0x80;
constexpr EPropertyFlags CPF_OutParm = 0x100;
constexpr EPropertyFlags CPF_ReturnParm = 0x400;
enum EPropertyPortFlags { PPF_None = 0 };

class FField
{
public:
	virtual ~FField() = default;
	FName GetFName() const { return FName(); }
	FString GetName() const { return FString(); }
	/** In Unreal nur mit Editor-Daten. */
	bool HasMetaData(const TCHAR*) const { return false; }
	const FString& GetMetaData(const TCHAR*) const { static FString Empty; return Empty; }
};

/** In Unreal aus UObject/UnrealType.h. */
struct FPropertyChangedEvent
{
	FProperty* Property = nullptr;
	FName GetMemberPropertyName() const { return FName(); }
};

class FProperty : public FField
{
public:
	template <typename ValueType> ValueType* ContainerPtrToValuePtr(void* Container, int32 ArrayIndex = 0) const { return static_cast<ValueType*>(Container); }
	template <typename ValueType> const ValueType* ContainerPtrToValuePtr(const void* Container, int32 ArrayIndex = 0) const { return static_cast<const ValueType*>(Container); }
	bool HasAnyPropertyFlags(EPropertyFlags) const { return false; }
	void InitializeValue_InContainer(void*) const {}
	void DestroyValue_InContainer(void*) const {}
	/** Liest einen Wert aus Text. In Unreal nullptr, wenn er nicht passt. */
	const TCHAR* ImportText_Direct(const TCHAR* Buffer, void* PropertyPtr, UObject* OwnerObject, int32 PortFlags) const { return Buffer; }
	void ExportTextItem_Direct(FString& ValueStr, const void* PropertyValue, const void* DefaultValue, UObject* Parent, int32 PortFlags, UObject* ExportRootScope = nullptr) const {}
};

class FNumericProperty : public FProperty
{
public:
	bool IsFloatingPoint() const { return false; }
	double GetFloatingPointPropertyValue(const void*) const { return 0.0; }
	int64 GetSignedIntPropertyValue(const void*) const { return 0; }
};

class FBoolProperty : public FProperty
{
public:
	bool GetPropertyValue(const void*) const { return false; }
	bool GetPropertyValue_InContainer(const void*, int32 ArrayIndex = 0) const { return false; }
	void SetPropertyValue_InContainer(void*, bool, int32 ArrayIndex = 0) const {}
};

class FFloatProperty : public FNumericProperty
{
public:
	float GetPropertyValue_InContainer(const void*, int32 ArrayIndex = 0) const { return 0.f; }
	void SetPropertyValue_InContainer(void*, float, int32 ArrayIndex = 0) const {}
};

class FDoubleProperty : public FNumericProperty
{
public:
	double GetPropertyValue_InContainer(const void*, int32 ArrayIndex = 0) const { return 0.0; }
	void SetPropertyValue_InContainer(void*, double, int32 ArrayIndex = 0) const {}
};

class FNameProperty : public FProperty
{
public:
	FName GetPropertyValue_InContainer(const void*, int32 ArrayIndex = 0) const { return FName(); }
	void SetPropertyValue_InContainer(void*, const FName&, int32 ArrayIndex = 0) const {}
};

/** Sucht ein Feld eines bestimmten Typs per Name. */
template <typename T>
T* FindFProperty(const UStruct* Owner, FName FieldName) { return nullptr; }

class FObjectPropertyBase : public FProperty
{
public:
	TObjectPtr<UClass> PropertyClass;
	UObject* GetObjectPropertyValue(const void*) const { return nullptr; }
	UObject* GetObjectPropertyValue_InContainer(const void*, int32 ArrayIndex = 0) const { return nullptr; }
	void SetObjectPropertyValue_InContainer(void*, UObject*, int32 ArrayIndex = 0) const {}
};

class FStructProperty : public FProperty
{
public:
	TObjectPtr<UScriptStruct> Struct;
};

/** In Unreal aus UObject/ScriptDelegates.h, das CoreMinimal mitbringt. */
class FScriptDelegate
{
public:
	void BindUFunction(UObject* InObject, const FName& InFunctionName) {}
};

class FMulticastDelegateProperty : public FProperty
{
public:
	TObjectPtr<UFunction> SignatureFunction;
	void AddDelegate(FScriptDelegate ScriptDelegate, UObject* Parent = nullptr, void* PropertyValue = nullptr) const {}
	void RemoveDelegate(const FScriptDelegate& ScriptDelegate, UObject* Parent = nullptr, void* PropertyValue = nullptr) const {}
};

class FArrayProperty : public FProperty
{
public:
	FProperty* Inner = nullptr;
};

/** Wie in Unreal: eine Variante für veränderbare und eine für konstante Felder. */
template <typename To>
To* CastField(FField* Field) { return dynamic_cast<To*>(Field); }
template <typename To>
const To* CastField(const FField* Field) { return dynamic_cast<const To*>(Field); }

class FScriptArrayHelper
{
public:
	FScriptArrayHelper(const FArrayProperty*, const void*) {}
	int32 Num() const { return 0; }
	uint8* GetRawPtr(int32 Index = 0) { return nullptr; }
};

template <typename T>
class TFieldIterator
{
public:
	explicit TFieldIterator(const UStruct*) {}
	explicit operator bool() const { return false; }
	void operator++() {}
	T* operator*() const { return nullptr; }
	T* operator->() const { return nullptr; }
};
