#pragma once
#include "Components/SceneComponent.h"
class UMaterialInterface;
class UVolumetricCloudComponent : public USceneComponent
{
public:
	float LayerBottomAltitude = 5.f;
	float LayerHeight = 10.f;
	TObjectPtr<UMaterialInterface> Material;
	uint32 bUsePerSampleAtmosphericLightTransmittance : 1 = 0;
	void SetLayerBottomAltitude(float NewValue) {}
	void SetLayerHeight(float NewValue) {}
	void SetViewSampleCountScale(float NewValue) {}
	void SetShadowViewSampleCountScale(float NewValue) {}
	void SetMaterial(UMaterialInterface* NewValue) {}
};
