#pragma once
#include "CoreMinimal.h"
class UEngine : public UObject
{
public:
	void AddOnScreenDebugMessage(uint64 Key, float TimeToDisplay, FColor DisplayColor, const FString& DebugMessage, bool bNewerOnTop = true) {}
};
inline UEngine* GEngine = nullptr;
