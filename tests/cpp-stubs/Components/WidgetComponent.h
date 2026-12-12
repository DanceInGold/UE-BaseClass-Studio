#pragma once
#include "CoreMinimal.h"
#include "Components/SceneComponent.h"

/** Wie in Unreal (UMG): zeigt ein User Widget im Raum. */
class UWidgetComponent : public USceneComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	class UUserWidget* GetUserWidgetObject() const { return nullptr; }
};
