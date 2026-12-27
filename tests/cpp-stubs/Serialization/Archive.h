#pragma once
#include "CoreMinimal.h"

class FArchive
{
public:
	virtual ~FArchive() = default;
	virtual void Serialize(void* V, int64 Length) {}
	virtual void Seek(int64 InPos) {}
	virtual int64 TotalSize() { return 0; }
	uint8 ArIsSaveGame : 1 = 0;
	uint8 ArNoDelta : 1 = 0;
	bool IsError() const { return false; }
};
