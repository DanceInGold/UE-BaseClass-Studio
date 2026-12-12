#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "InputCoreTypes.h"

class UWidgetComponent;

enum class EWidgetInteractionSource : uint8 { World, Mouse, CenterScreen, Custom };

/** Wie in Unreal (UMG): ein virtueller Zeiger, der Widget Components anklickt. */
class UWidgetInteractionComponent : public USceneComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	EWidgetInteractionSource InteractionSource = EWidgetInteractionSource::World;
	float InteractionDistance = 500.f;
	int32 VirtualUserIndex = 0;
	void PressPointerKey(FKey Key) {}
	void ReleasePointerKey(FKey Key) {}
	bool ScrollWheel(float ScrollDelta) { return false; }
	UWidgetComponent* GetHoveredWidgetComponent() const { return nullptr; }
};
