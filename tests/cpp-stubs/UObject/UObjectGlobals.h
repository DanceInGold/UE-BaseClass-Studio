#pragma once
#include "CoreMinimal.h"
#include "UObject/Class.h"

/** In Unreal: sucht ein geladenes Objekt per Pfad, z. B. /Script/Engine.Klasse. */
template <typename T>
T* FindObject(UObject* Outer, const TCHAR* Name, bool bExactClass = false)
{
	return nullptr;
}
