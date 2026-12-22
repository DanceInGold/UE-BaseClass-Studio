#pragma once
#include "CoreMinimal.h"

class FJsonObject;

class FJsonValue
{
public:
	double AsNumber() const { return 0.0; }
	FString AsString() const { return FString(); }
	const TArray<TSharedPtr<FJsonValue>>& AsArray() const { static const TArray<TSharedPtr<FJsonValue>> Empty; return Empty; }
	const TSharedPtr<FJsonObject>& AsObject() const { static const TSharedPtr<FJsonObject> Empty; return Empty; }
};
