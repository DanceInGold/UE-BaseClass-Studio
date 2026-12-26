#pragma once
#include "CoreMinimal.h"
struct FTimespan { static FTimespan FromDays(double Days) { return FTimespan(); } };
struct FDateTime
{
	FDateTime() = default;
	FDateTime(int32 Year, int32 Month, int32 Day, int32 Hour = 0) {}
	static FDateTime UtcNow() { return FDateTime(); }
	static FDateTime FromUnixTimestamp(int64) { return FDateTime(); }
	FDateTime operator+(const FTimespan&) const { return *this; }
	int64 ToUnixTimestamp() const { return 0; }
	int32 GetYear() const { return 0; }
	int32 GetMonth() const { return 0; }
	int32 GetDay() const { return 0; }
	FString ToString(const TCHAR* Format) const { return FString(); }
};
