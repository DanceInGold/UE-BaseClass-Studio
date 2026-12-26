#pragma once
#include "CoreMinimal.h"

class UNiagaraSystem : public UObject
{
public:
	static UClass* StaticClass() { return nullptr; }
	bool RequestCompile(bool bForce) { return false; }
	void WaitForCompilationComplete(bool bIncludingGPUShaders = false, bool bShowProgress = true) {}
};
