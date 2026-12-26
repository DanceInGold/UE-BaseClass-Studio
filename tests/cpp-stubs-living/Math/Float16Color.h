#pragma once
#include "CoreMinimal.h"
struct FFloat16Color { FFloat16Color() {} FFloat16Color(const FLinearColor&) {} uint16 Values[4] = {}; };
