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

class FAutoConsoleCommandWithWorldAndArgs
{
public:
	FAutoConsoleCommandWithWorldAndArgs(const TCHAR* Name, const TCHAR* Help, const FConsoleCommandWithWorldAndArgsDelegate& Command) {}
};
