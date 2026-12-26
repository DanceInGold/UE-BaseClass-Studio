#pragma once
#include "Components/PrimitiveComponent.h"
class UWaterBodyComponent : public UPrimitiveComponent { public: virtual float GetWaveReferenceTime() const { return 0.f; } };
