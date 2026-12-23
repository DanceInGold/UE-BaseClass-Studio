#pragma once
#include "Serialization/Archive.h"

class IFileManager
{
public:
	static IFileManager& Get() { static IFileManager Manager; return Manager; }
	FArchive* CreateFileReader(const TCHAR* Filename, uint32 ReadFlags = 0) { return nullptr; }
};
