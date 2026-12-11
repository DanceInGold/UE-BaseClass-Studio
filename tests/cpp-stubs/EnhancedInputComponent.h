#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputActionValue.h"
class UInputAction;
enum class ETriggerEvent : uint8 { None, Triggered, Started, Ongoing, Canceled, Completed };
class UInputComponent : public UActorComponent {};
class UEnhancedInputComponent : public UInputComponent
{
public:
	static UClass* StaticClass() { return nullptr; }
	template <typename UserClass, typename MemberOwner>
	void BindAction(const UInputAction* Action, ETriggerEvent TriggerEvent, UserClass* Object, void (MemberOwner::*Func)(const FInputActionValue&))
	{
		static_assert(std::is_base_of_v<MemberOwner, UserClass>, "Handler gehört nicht zur Klasse");
	}
};
