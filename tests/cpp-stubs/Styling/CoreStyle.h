#pragma once
#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Fonts/SlateFontInfo.h"

class ISlateStyle
{
public:
	const FSlateBrush* GetBrush(const FName PropertyName) const { return nullptr; }
};

class FCoreStyle
{
public:
	static const ISlateStyle& Get() { static const ISlateStyle Style; return Style; }
	static FSlateFontInfo GetDefaultFontStyle(const FName InTypefaceFontName, const float InSize) { return FSlateFontInfo(); }
};
