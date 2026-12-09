#pragma once
#include "Components/PanelSlot.h"
#include "Widgets/Layout/Anchors.h"
class UCanvasPanelSlot : public UPanelSlot
{
public:
	void SetAnchors(FAnchors InAnchors) {}
	void SetOffsets(FMargin InOffset) {}
};
