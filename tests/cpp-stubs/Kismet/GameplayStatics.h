#pragma once
#include "CoreMinimal.h"
class AActor;
class UGameplayStatics
{
public:
	static void GetAllActorsWithTag(const UObject* WorldContextObject, FName Tag, TArray<AActor*>& OutActors) {}
};
