#pragma once
#include "SlateLiving.h"
class SWrapBox : public SWidget
{
public:
	struct FArguments
	{
		LIVING_ARG(bool, UseAllottedSize)
		LIVING_ARG(FVector2D, InnerSlotPadding)
	};
	FLivingSlot AddSlot() { return FLivingSlot(); }
};
