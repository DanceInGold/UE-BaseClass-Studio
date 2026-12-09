#pragma once
#include "Components/PanelWidget.h"
class UContentWidget : public UPanelWidget
{
public:
	UPanelSlot* SetContent(UWidget* Content) { return nullptr; }
};
