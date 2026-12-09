#pragma once
#include "Components/PanelWidget.h"
class UHorizontalBoxSlot;
class UHorizontalBox : public UPanelWidget
{
public:
	UHorizontalBoxSlot* AddChildToHorizontalBox(UWidget* Content) { return nullptr; }
};
