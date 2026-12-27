#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BcsLivingSplash.generated.h"

class ABcsLivingWorldActor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/** Built-in splash of an animal, an effect of UBcsLivingAnimals. A Blueprint can use it as its parent and add e.g. a sound. */
UCLASS(Blueprintable)
class BCSLIVINGWORLD_API ABcsLivingSplash : public AActor
{
	GENERATED_BODY()

public:
	ABcsLivingSplash();

	virtual void Tick(float DeltaSeconds) override;

	/** Times the size of the model, seconds until it is gone. Breath: the cloud of a whale that drifts with the wind, otherwise water that falls back. */
	void StartSplash(double InSize, double InHeight, double InDuration, bool bInBreath);

	/** For Blueprints that look different: the breath of a whale or the splash of a jump. */
	UPROPERTY(BlueprintReadOnly, Category="Splash")
	bool bBreath = false;

private:
	double Size = 1.0;
	double Height = 1.0;
	double Duration = 1.0;
	double Age = 0.0;
	TWeakObjectPtr<ABcsLivingWorldActor> Living;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> SplashMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SplashMaterial;

	void ShowAge();
};
