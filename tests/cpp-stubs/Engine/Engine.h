#pragma once
#include "CoreMinimal.h"
class UMaterial;
class UEngine : public UObject
{
public:
	TObjectPtr<UMaterial> VertexColorMaterial;
	void AddOnScreenDebugMessage(uint64 Key, float TimeToDisplay, FColor DisplayColor, const FString& DebugMessage, bool bNewerOnTop = true) {}
};
inline UEngine* GEngine = nullptr;
