#pragma once
#include "Components/Widget.h"
#include "Components/PanelSlot.h"
class UPanelWidget : public UWidget
{
public:
	UPanelSlot* AddChild(UWidget* Content) { return nullptr; }
};
