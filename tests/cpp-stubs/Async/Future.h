#pragma once
#include "CoreMinimal.h"

/** Wie in Unreal: Ergebnis einer Aufgabe im Hintergrund, nur verschiebbar. */
template <typename T>
class TFuture
{
public:
	TFuture() = default;
	TFuture(TFuture&&) = default;
	TFuture& operator=(TFuture&&) = default;
	TFuture(const TFuture&) = delete;
	TFuture& operator=(const TFuture&) = delete;
	bool IsValid() const { return false; }
	bool IsReady() const { return false; }
	const T& Get() const { static const T Result = T(); return Result; }
	void Reset() {}
};
