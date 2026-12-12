#pragma once
#include "CoreMinimal.h"

class UCanvas;
class APlayerController;

/** Wie DECLARE_DELEGATE_TwoParams(FDebugDrawDelegate, UCanvas*, APlayerController*) in Unreal, mit Signaturprüfung. */
class FDebugDrawDelegate
{
public:
	template <typename UserClass, typename MemberOwner>
	static FDebugDrawDelegate CreateUObject(UserClass* Object, void (MemberOwner::*Func)(UCanvas*, APlayerController*))
	{
		static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Handler gehört nicht zur Klasse");
		return FDebugDrawDelegate();
	}
};

class UDebugDrawService : public UObject
{
public:
	static FDelegateHandle Register(const TCHAR* Name, const FDebugDrawDelegate& NewDelegate) { return FDelegateHandle(); }
	static void Unregister(FDelegateHandle HandleToRemove) {}
};
