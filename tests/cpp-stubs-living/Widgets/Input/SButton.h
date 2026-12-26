#pragma once
#include "SlateLiving.h"
class SButton : public SWidget
{
public:
	struct FArguments
	{
		LIVING_ARG(bool, IsFocusable)
		LIVING_ARG(FMargin, ContentPadding)
		LIVING_CONTENT()
		template <typename F> FArguments& OnClicked_Lambda(F&& Func) { static_assert(std::is_invocable_r_v<FReply, F>); return *this; }
	};
};
