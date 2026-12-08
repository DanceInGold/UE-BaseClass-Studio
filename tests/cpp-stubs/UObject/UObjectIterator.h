#pragma once
#include "CoreMinimal.h"

template <typename T>
class TObjectIterator
{
public:
	explicit operator bool() const { return false; }
	void operator++() {}
	T* operator*() const { return nullptr; }
	T* operator->() const { return nullptr; }
};
