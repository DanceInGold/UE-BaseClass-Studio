#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BcsLivingBolt.generated.h"

class ABcsLivingWorldActor;
class UMaterialInstanceDynamic;
class UPointLightComponent;

/** Built-in stroke of lightning, an effect of UBcsLivingAir. A Blueprint can use it as its parent and add e.g. thunder. */
UCLASS(Blueprintable)
class BCSLIVINGWORLD_API ABcsLivingBolt : public AActor
{
	GENERATED_BODY()

public:
	ABcsLivingBolt();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category="Lightning")
	TObjectPtr<UPointLightComponent> FlashLight;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BoltMaterial;

	TWeakObjectPtr<ABcsLivingWorldActor> Living;
	double Age = 0.0;

	void ShowPulse(double Time);
};
