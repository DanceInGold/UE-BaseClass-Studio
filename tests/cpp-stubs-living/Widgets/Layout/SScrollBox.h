#pragma once
#include "SlateLiving.h"
class SScrollBox : public SWidget
{
public:
	struct FArguments
	{
		FArguments& operator+(const FLivingSlot&) { return *this; }
	};
	static FLivingSlot Slot() { return FLivingSlot(); }
};
