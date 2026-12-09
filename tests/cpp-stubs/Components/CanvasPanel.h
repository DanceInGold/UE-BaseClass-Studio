#pragma once
#include "Components/PanelWidget.h"
class UCanvasPanelSlot;
class UCanvasPanel : public UPanelWidget
{
public:
	UCanvasPanelSlot* AddChildToCanvas(UWidget* Content) { return nullptr; }
};
