#pragma once
#include "Async/Future.h"

enum class EAsyncExecution : uint8 { TaskGraph, TaskGraphMainThread, Thread, ThreadPool };

template <typename CallableType>
auto Async(EAsyncExecution Execution, CallableType&& Callable) -> TFuture<decltype(Callable())>
{
	return TFuture<decltype(Callable())>();
}
