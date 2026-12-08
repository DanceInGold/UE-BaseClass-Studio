#pragma once
#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"
class AActor;
class UGameplayStatics
{
public:
	static void GetAllActorsWithTag(const UObject* WorldContextObject, FName Tag, TArray<AActor*>& OutActors) {}
	static AActor* GetActorOfClass(const UObject* WorldContextObject, TSubclassOf<AActor> ActorClass) { return nullptr; }
};
