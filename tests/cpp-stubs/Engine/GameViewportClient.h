#pragma once
#include "CoreMinimal.h"

class SWidget;

/** Wie in Unreal: das Bild des Spiels, nimmt Slate-Widgets darüber auf. */
class UGameViewportClient : public UObject
{
public:
	void AddViewportWidgetContent(TSharedRef<SWidget> ViewportContent, const int32 ZOrder = 0) {}
	void RemoveViewportWidgetContent(TSharedRef<SWidget> ViewportContent) {}
};
