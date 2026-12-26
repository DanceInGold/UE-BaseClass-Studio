#pragma once
#include "CoreMinimal.h"
namespace EWorldType { enum Type { None, Game, Editor, PIE }; }
class UWorldSubsystem : public UObject { public: virtual void OnWorldBeginPlay(UWorld& InWorld) {} protected: virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const { return true; } };
