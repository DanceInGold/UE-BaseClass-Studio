#pragma once
#include "CoreMinimal.h"
class APlayerController;
/** In Unreal aus Containers/EnumAsByte.h, das CoreMinimal mitbringt. */
template <typename EnumType>
class TEnumAsByte
{
public:
	TEnumAsByte(EnumType) {}
};
namespace EQuitPreference
{
	enum Type : int { Quit, Background };
}
class UKismetSystemLibrary
{
public:
	static void QuitGame(const UObject* WorldContextObject, APlayerController* SpecificPlayer, TEnumAsByte<EQuitPreference::Type> QuitPreference, bool bIgnorePlatformRestrictions) {}
};
