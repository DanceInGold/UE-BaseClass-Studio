#pragma once
#include "CoreMinimal.h"
#include "UObject/Class.h"

/** In Unreal: sucht ein geladenes Objekt per Pfad, z. B. /Script/Engine.Klasse. */
template <typename T>
T* FindObject(UObject* Outer, const TCHAR* Name, bool bExactClass = false)
{
	return nullptr;
}

/** In Unreal: lädt ein Objekt per Pfad, z. B. eine Schrift aus der Engine. */
template <typename T>
T* LoadObject(UObject* Outer, const TCHAR* Name, const TCHAR* Filename = nullptr, uint32 LoadFlags = 0, UObject* Sandbox = nullptr)
{
	return nullptr;
}
