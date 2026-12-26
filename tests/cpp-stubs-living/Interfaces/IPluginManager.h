#pragma once
#include "CoreMinimal.h"
class IPlugin { public: virtual ~IPlugin() = default; virtual const FString& GetBaseDir() const = 0; };
class IPluginManager { public: static IPluginManager& Get(); TSharedPtr<IPlugin> FindPlugin(const FString& Name) { return TSharedPtr<IPlugin>(); } };
