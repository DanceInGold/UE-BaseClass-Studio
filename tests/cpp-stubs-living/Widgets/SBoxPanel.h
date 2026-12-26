#pragma once
#include "SlateLiving.h"
class SVerticalBox : public SWidget
{
public:
	struct FArguments
	{
	};
	FLivingSlot AddSlot() { return FLivingSlot(); }
};
