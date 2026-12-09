#pragma once
#include "Components/PanelWidget.h"
class UOverlaySlot;
class UOverlay : public UPanelWidget
{
public:
	UOverlaySlot* AddChildToOverlay(UWidget* Content) { return nullptr; }
};
