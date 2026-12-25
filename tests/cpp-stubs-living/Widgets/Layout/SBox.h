#pragma once
#include "SlateLiving.h"
class SBox : public SWidget
{
public:
	struct FArguments
	{
		LIVING_ARG(EHorizontalAlignment, HAlign)
		LIVING_ARG(EVerticalAlignment, VAlign)
		LIVING_ARG(FMargin, Padding)
		LIVING_ARG(EVisibility, Visibility)
		LIVING_ARG(float, WidthOverride)
		LIVING_ARG(float, MaxDesiredHeight)
		LIVING_CONTENT()
	};
};
