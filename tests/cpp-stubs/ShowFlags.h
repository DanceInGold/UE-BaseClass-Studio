#pragma once
#include "CoreMinimal.h"

/** Wie in Unreal: was eine Ansicht oder Szenenaufnahme rendert. Nur die Schalter, die der generierte Code setzt. */
struct FEngineShowFlags
{
	void SetMotionBlur(bool) {}
	void SetEyeAdaptation(bool) {}
	void SetDynamicShadows(bool) {}
	void SetFog(bool) {}
	void SetVolumetricFog(bool) {}
	void SetParticles(bool) {}
	void SetAmbientOcclusion(bool) {}
	void SetBloom(bool) {}
	void SetLumenGlobalIllumination(bool) {}
	void SetLumenReflections(bool) {}
	void SetScreenSpaceReflections(bool) {}
};
