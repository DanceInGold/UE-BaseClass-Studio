#pragma once
#include "CoreMinimal.h"
template <typename T> struct TObjectKey { TObjectKey() = default; TObjectKey(const T*) {} bool operator==(const TObjectKey&) const { return true; } };
