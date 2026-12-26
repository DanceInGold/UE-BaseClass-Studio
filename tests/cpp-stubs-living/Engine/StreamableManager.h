#pragma once
#include "AssetRegistry/AssetData.h"
#include "Templates/SharedPointer.h"
struct FStreamableHandle {};
struct FStreamableManager { TSharedPtr<FStreamableHandle> RequestAsyncLoad(TArray<FSoftObjectPath> TargetsToStream) { return nullptr; } };
