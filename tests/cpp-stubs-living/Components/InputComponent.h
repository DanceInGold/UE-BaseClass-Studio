#pragma once
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
enum EInputEvent { IE_Pressed, IE_Released };
struct FInputKeyBinding { bool bConsumeInput = true; };
class UInputComponent : public UActorComponent
{
public:
	template <typename UserClass> FInputKeyBinding& BindKey(const FKey Key, const EInputEvent KeyEvent, UserClass* Object, void (UserClass::*Func)()) { static FInputKeyBinding B; return B; }
};
