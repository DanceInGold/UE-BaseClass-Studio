#pragma once
#include "Components/PanelSlot.h"
class UOverlaySlot : public UPanelSlot
{
public:
	void SetPadding(FMargin InPadding) {}
	void SetHorizontalAlignment(EHorizontalAlignment InHorizontalAlignment) {}
	void SetVerticalAlignment(EVerticalAlignment InVerticalAlignment) {}
};
