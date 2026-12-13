#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Components/StaticMeshComponent.h"

class AStaticMeshActor : public AActor
{
public:
	static UClass* StaticClass() { return nullptr; }
	UStaticMeshComponent* GetStaticMeshComponent() const { return nullptr; }
};
