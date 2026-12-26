#pragma once
#include "SlateLiving.h"
class SSlider : public SWidget
{
public:
	struct FArguments
	{
		LIVING_ARG(bool, IsFocusable)
		LIVING_ARG(FText, ToolTipText)
		LIVING_ARG(float, MinValue)
		LIVING_ARG(float, MaxValue)
		template <typename F> FArguments& Value_Lambda(F&& Func) { static_assert(std::is_invocable_r_v<float, F>); return *this; }
		template <typename F> FArguments& OnValueChanged_Lambda(F&& Func) { static_assert(std::is_invocable_v<F, float>); return *this; }
	};
};
