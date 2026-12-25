#pragma once
#include "SlateLiving.h"
class SBorder : public SWidget
{
public:
	struct FArguments
	{
		FArguments& BorderImage(const FSlateBrush*) { return *this; }
		LIVING_ARG(FLinearColor, BorderBackgroundColor)
		LIVING_ARG(FMargin, Padding)
		LIVING_CONTENT()
	};
};
