#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"

class ISlateStyle
{
public:
	const FSlateBrush* GetBrush(const FName PropertyName) const { return nullptr; }
};

class FCoreStyle
{
public:
	static const ISlateStyle& Get() { static const ISlateStyle Style; return Style; }
};
