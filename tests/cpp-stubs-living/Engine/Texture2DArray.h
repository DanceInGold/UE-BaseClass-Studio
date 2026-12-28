#pragma once
#include "Engine/Texture2D.h"

class UTexture2DArray : public UTexture
{
public:
	int32 GetSizeX() const { return 0; }
	int32 GetArraySize() const { return 0; }
};
