#pragma once
#include "CoreMinimal.h"
#include "UObject_Net.h"
#define DOREPLIFETIME(Class, Prop) ((void)sizeof(&Class::Prop), OutLifetimeProps.Add(FLifetimeProperty()))
