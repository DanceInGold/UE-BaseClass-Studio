#pragma once
#include "SlateLiving.h"
class STextBlock : public SWidget
{
public:
	struct FArguments
	{
		LIVING_ARG(FText, Text)
		LIVING_ARG(FText, ToolTipText)
		LIVING_ARG(bool, AutoWrapText)
		LIVING_ARG(FSlateFontInfo, Font)
		LIVING_ARG(FLinearColor, ColorAndOpacity)
		template <typename F> FArguments& Text_Lambda(F&& Func) { static_assert(std::is_invocable_r_v<FText, F>); return *this; }
	};
};
