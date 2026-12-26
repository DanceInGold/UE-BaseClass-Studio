#pragma once
#include "CoreMinimal.h"
class UWorld;

template <typename T>
class TAutoConsoleVariable
{
public:
	TAutoConsoleVariable(const TCHAR* Name, const T& DefaultValue, const TCHAR* Help) {}
	T GetValueOnGameThread() const { return T(); }
};

class FConsoleCommandWithWorldAndArgsDelegate
{
public:
	template <typename F>
	static FConsoleCommandWithWorldAndArgsDelegate CreateLambda(F&& Func)
	{
		static_assert(std::is_invocable_v<F, const TArray<FString>&, UWorld*>, "Signatur passt nicht zu (const TArray<FString>&, UWorld*)");
		return FConsoleCommandWithWorldAndArgsDelegate();
	}
};

class FConsoleCommandWithArgsDelegate
{
public:
	template <typename F>
	static FConsoleCommandWithArgsDelegate CreateLambda(F&& Func)
	{
		static_assert(std::is_invocable_v<F, const TArray<FString>&>, "Signatur passt nicht zu (const TArray<FString>&)");
		return FConsoleCommandWithArgsDelegate();
	}
};

class FAutoConsoleCommand
{
public:
	FAutoConsoleCommand(const TCHAR* Name, const TCHAR* Help, const FConsoleCommandWithArgsDelegate& Command) {}
};

class FAutoConsoleCommandWithWorldAndArgs
{
public:
	FAutoConsoleCommandWithWorldAndArgs(const TCHAR* Name, const TCHAR* Help, const FConsoleCommandWithWorldAndArgsDelegate& Command) {}
};

enum EConsoleVariableFlags : int { ECVF_Default = 0 };

class IConsoleVariable
{
public:
	virtual ~IConsoleVariable() = default;
	int32 GetInt() const { return 0; }
	void SetWithCurrentPriority(int32 InValue) {}
	float GetFloat() const { return 0.f; }
};

class IConsoleManager
{
public:
	static IConsoleManager& Get() { static IConsoleManager Manager; return Manager; }
	IConsoleVariable* FindConsoleVariable(const TCHAR* Name, bool bTrackFrequentCalls = true) const { return nullptr; }
	IConsoleVariable* RegisterConsoleVariable(const TCHAR* Name, int32 DefaultValue, const TCHAR* Help, uint32 Flags = ECVF_Default) { return nullptr; }
};
