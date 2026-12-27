#pragma once
#include "Serialization/Archive.h"
class FMemoryWriter : public FArchive
{
public:
	FMemoryWriter(TArray<uint8>& InBytes, bool bIsPersistent = false) {}
};
