#pragma once
#include "CoreMinimal.h"
enum { LOCK_READ_ONLY = 1, LOCK_READ_WRITE = 2 };
struct FByteBulkData { void* Lock(uint32 LockFlags) { return nullptr; } void Unlock() const {} };
struct FTexture2DMipMap { FByteBulkData BulkData; };
struct FTexturePlatformData { TArray<FTexture2DMipMap> Mips; };
class FTextureResource {};
