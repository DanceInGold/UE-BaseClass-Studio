#pragma once
#include "CoreMinimal.h"
class UMaterial;
class UWorld;
class UEngine : public UObject
{
public:
	TObjectPtr<UMaterial> VertexColorMaterial;
	void AddOnScreenDebugMessage(uint64 Key, float TimeToDisplay, FColor DisplayColor, const FString& DebugMessage, bool bNewerOnTop = true) {}
	bool Exec(UWorld* InWorld, const TCHAR* Cmd) { return true; }
};
inline UEngine* GEngine = nullptr;
