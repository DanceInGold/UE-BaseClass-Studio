#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LivingMath.h"
#include "BcsLivingRain.generated.h"

class ABcsLivingWorldActor;
class UMaterialInstanceDynamic;
class UNiagaraComponent;
class UStaticMeshComponent;
class UTexture2D;

/** Built-in rain and snow around the camera. Starts and ends as an effect of UBcsLivingAir. A Blueprint can use it as its parent and add e.g. sounds. */
UCLASS(Blueprintable)
class BCSLIVINGWORLD_API ABcsLivingRain : public AActor
{
	GENERATED_BODY()

public:
	ABcsLivingRain();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The rain is over, what is in the air thins out until the actor is removed. */
	UFUNCTION(BlueprintNativeEvent, Category="Rain")
	void OnEffectStop();
	virtual void OnEffectStop_Implementation();

private:
	TWeakObjectPtr<ABcsLivingWorldActor> Living;
	double StoppedAt = -1.0;
	double Fade = 1.0;
	FVector Way = FVector::ZeroVector;
	int32 CoverRow = 0;
	TArray<float> CoverHeights;
	FVector CoverCenter = FVector::ZeroVector;

	// Taken from the living world before every step
	FVector CameraLocation = FVector::ZeroVector;
	FRotator CameraRotation = FRotator::ZeroRotator;
	double SeaLevel = 0.0;
	BcsLiving::FWeather Weather;
	BcsLiving::FSky Sky;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RainMesh;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RainMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CoverTexture;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> NinjaRain;

	void UpdateRain(float DeltaSeconds);
	void UpdateCover();
	void UpdateNinjaRain();
	void StopNinjaRain();
	/** Is the camera below a roof or deck? */
	bool CoverAbove() const;
};
