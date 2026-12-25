#pragma once
#include "CoreMinimal.h"
#include "Engine/World.h"

class FTimerDelegate
{
public:
	template <typename F>
	static FTimerDelegate CreateWeakLambda(const UObject*, F&& Func)
	{
		static_assert(std::is_invocable_v<F>, "Lambda ohne Parameter erwartet");
		return FTimerDelegate();
	}
};

class FTimerManager
{
public:
	template <typename UserClass, typename MemberOwner>
	void SetTimer(FTimerHandle& Handle, UserClass* Object, void (MemberOwner::*Method)(), float Rate, bool bLoop = false, float FirstDelay = -1.f)
	{
		static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Timer-Methode gehört nicht zur Klasse");
	}
	void SetTimer(FTimerHandle& Handle, const FTimerDelegate& Delegate, float Rate, bool bLoop, float FirstDelay = -1.f) {}
	template <typename UserClass, typename MemberOwner>
	FTimerHandle SetTimerForNextTick(UserClass* Object, void (MemberOwner::*Method)())
	{
		static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Timer-Methode gehört nicht zur Klasse");
		return FTimerHandle();
	}
	void ClearTimer(FTimerHandle& Handle) {}
	bool IsTimerActive(FTimerHandle Handle) const { return false; }
	float GetTimerRemaining(FTimerHandle Handle) const { return -1.f; }
};

inline FTimerManager& UWorld::GetTimerManager() const { static FTimerManager M; return M; }
