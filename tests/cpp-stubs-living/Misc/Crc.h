#pragma once
#include "CoreMinimal.h"

struct FCrc
{
	static uint32 StrCrc32(const TCHAR*, uint32 Crc = 0) { return Crc; }
};
