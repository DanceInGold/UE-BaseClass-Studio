#pragma once
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

template <typename T>
class TActorIterator
{
public:
	explicit TActorIterator(UWorld* World, TSubclassOf<T> ActorClass = TSubclassOf<T>()) {}
	explicit operator bool() const { return false; }
	void operator++() {}
	T* operator*() const { return nullptr; }
	T* operator->() const { return nullptr; }
};
