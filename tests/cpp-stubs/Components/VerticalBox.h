#pragma once
#include "Components/PanelWidget.h"
class UVerticalBoxSlot;
class UVerticalBox : public UPanelWidget
{
public:
	UVerticalBoxSlot* AddChildToVerticalBox(UWidget* Content) { return nullptr; }
};
