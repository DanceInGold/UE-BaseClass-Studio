#pragma once
#include "GameFramework/Actor.h"
class UCameraComponent;
class ACameraActor : public AActor
{
public:
	UCameraComponent* GetCameraComponent() const { return nullptr; }
};
