#pragma once

#include "BcsLivingEffect.h"
#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "BcsLivingAir.generated.h"

class UBcsLivingSea;
class UExponentialHeightFogComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UNiagaraSystem;
class UPostProcessComponent;
class UStaticMeshComponent;
class UVolumetricCloudComponent;

/** Clouds, haze, fog, mist on the water, rain, lightning and the color of the picture. Shows the weather. Switched off, clouds and fog of the level come back. */
UCLASS(ClassGroup=(BCS))
class BCSLIVINGWORLD_API UBcsLivingAir : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	UBcsLivingAir();

	/** How far one sees through haze and fog. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Air", meta=(DisplayName="Sichtweite", ToolTip="Wie weit man durch Dunst, Nebel, Regen und Schnee sieht. Höher heißt klarere Luft.\n\nÄndert sich mit: Dunst am Horizont; Dichte des Nebels; Ab wann man Küste und Schiffe sieht\nBleibt gleich: Wetter, Wolken und Regen selbst; Nebelschwaden dicht am Schiff", ClampMin="0.2", ClampMax="3", UIMin="0.2", UIMax="3"))
	double SightRange = 1.0;

	/** Mist that lies on the water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Air", meta=(DisplayName="Nebel auf dem Wasser", ToolTip="Schwaden, die an ruhigen Morgen, bei Nebel, starkem Regen und Sturm über das Wasser ziehen.\n\nÄndert sich mit: Nur die Schwaden rund 400 m um die Kamera\nBleibt gleich: Sichtweite; Dichter Nebel des Wetters", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double SeaMist = 1.0;

	/** Color grading by weather, region and time of day. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Air", meta=(DisplayName="Farbstimmung", ToolTip="Wie stark Wetter, Landschaft und Tageszeit das Bild einfärben. 0 lässt die Farben der Kamera, wie sie sind.\n\nÄndert sich mit: Farbe, Kontrast und Helligkeit des ganzen Bilds\nBleibt gleich: Licht, Wolken und Nebel in der Szene", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	double GradingStrength = 1.0;

	/** Dense rain of FluidNinja in front of the camera, in addition to the drops that know roofs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Air|Details", meta=(DisplayName="Dichter Regen mit FluidNinja", ToolTip="Zusätzlicher Regen vor der Kamera, wenn FluidNinja LIVE im Projekt liegt.\n\nÄndert sich mit: Wie dicht der Regen im Freien aussieht\nBleibt gleich: Die normalen Tropfen; Unter Dächern und Decks bleibt es trocken", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double NinjaRainAmount = 1.0;

	/** Rain and snow. The actor always stands at the camera. The built-in one can be the parent of a Blueprint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Air|Effects", meta=(DisplayName="Regen und Schnee"))
	FBcsLivingEffect RainEffect;

	/** One stroke of lightning. The actor stands where it strikes the sea, the cloud is 1200 m above. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Air|Effects", meta=(DisplayName="Blitz"))
	FBcsLivingEffect LightningEffect;

	/** Lightning somewhere around the ship. */
	UFUNCTION(BlueprintCallable, Category="Air")
	void Strike();

	/** Lightning at a place of the sea, e.g. for a mission. */
	UFUNCTION(BlueprintCallable, Category="Air")
	void StrikeAt(FVector Location);

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartAir();
	void StopAir();
	void UpdateAir(float DeltaSeconds);
	void ApplyQuality();
	void DrawAirDebug() const;

	/** For what moves the mist, e.g. the ship. */
	UMaterialInstanceDynamic* GetMistMaterial() const { return MistMaterial; }
	/** Rain of FluidNinja LIVE, if the project has it. */
	UNiagaraSystem* GetNinjaDrops() const { return NinjaDrops; }

private:
	struct FOldFog
	{
		float Density = 0.f;
		float Falloff = 0.2f;
		float SecondDensity = 0.f;
		float SecondFalloff = 0.2f;
		float SecondOffset = 0.f;
		FLinearColor Tint = FLinearColor::White;
	};
	FOldFog OldFog;
	FVector2D CloudShift = FVector2D::ZeroVector;
	FVector2D MistShift = FVector2D::ZeroVector;
	double MistWanted = 0.0;
	double FlashStart = -100.0;
	double NextFlash = 0.0;
	FVector FlashLocation = FVector::ZeroVector;
	double LastFog = -1.0;
	double LastHaze = -1.0;
	double LastGlow = -1.0;
	double LookWarmth = 0.0;
	double LookSaturation = 1.0;
	double LookContrast = 1.0;
	FVector LookGain = FVector(1.0, 1.0, 1.0);
	TWeakObjectPtr<AActor> Rain;

	// Taken from the living world before every step
	FVector CameraLocation = FVector::ZeroVector;
	FRotator CameraRotation = FRotator::ZeroRotator;
	double SeaLevel = 0.0;
	int32 LivingQuality = 2;
	BcsLiving::EBiome Biome = BcsLiving::EBiome::Atlantic;
	BcsLiving::FWeather Weather;
	BcsLiving::FSky Sky;
	double SunIntensity = 10.0;
	double TimeSpeed = 40.0;

	UPROPERTY(Transient)
	TObjectPtr<UBcsLivingSea> Sea;
	UPROPERTY(Transient)
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;
	UPROPERTY(Transient)
	TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Grading;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MistMesh;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MistMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> OldCloudMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> NinjaDrops;

	void LookAround();
	void UpdateClouds(float DeltaSeconds);
	void UpdateFog();
	void UpdateMist(float DeltaSeconds);
	void UpdateGrading();
	void UpdateRain();
	void UpdateLightning();
};
