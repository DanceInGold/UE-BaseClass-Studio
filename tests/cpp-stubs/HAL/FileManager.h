#pragma once
#include "Serialization/Archive.h"

class IFileManager
{
public:
	static IFileManager& Get() { static IFileManager Manager; return Manager; }
	void FindFiles(TArray<FString>& FileNames, const TCHAR* Filename, bool Files, bool Directories) {}
	FArchive* CreateFileReader(const TCHAR* Filename, uint32 ReadFlags = 0) { return nullptr; }
};
