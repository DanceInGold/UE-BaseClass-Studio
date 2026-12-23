#pragma once
#include "CoreMinimal.h"

inline const FName NAME_Zlib;

struct FCompression
{
	static bool UncompressMemory(FName FormatName, void* UncompressedBuffer, int32 UncompressedSize, const void* CompressedBuffer, int32 CompressedSize) { return false; }
};
