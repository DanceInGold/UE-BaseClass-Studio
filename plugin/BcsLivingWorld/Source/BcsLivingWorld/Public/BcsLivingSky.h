#pragma once

#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "BcsLivingSky.generated.h"

class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMeshComponent;

/** The sky: clock, sun, moon and stars at the place of the ship and the light of all of them. Switched off, the light of the level stays and only the clock runs on. */
UCLASS(ClassGroup=(BCS))
class BCSLIVINGWORLD_API UBcsLivingSky : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	/** Game seconds per real second. 60: a day takes 24 minutes. 1: as long as in reality. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky", meta=(DisplayName="Tempo der Zeit", ToolTip="Wie viel schneller als in Wirklichkeit die Zeit läuft. 1 ist Echtzeit, bei 40 dauert ein Tag 36 Minuten, 0 hält sie an.\n\nÄndert sich mit: Wie schnell Sonne, Mond und Schatten wandern; Wie schnell sich das automatische Wetter ändert; Wolken ziehen etwas schneller\nBleibt gleich: Wellen, Schiffe und Tiere bewegen sich wie immer", ClampMin="0", ClampMax="2000", UIMin="0", UIMax="2000"))
	double TimeSpeed = 40.0;

	/** Hour by the sun at the place of the ship when the game starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky", meta=(DisplayName="Uhrzeit beim Start", ToolTip="Uhrzeit nach der Sonne am Ort des Schiffs, wenn das Spiel startet. 12 ist der höchste Stand der Sonne.\n\nÄndert sich mit: Stand der Sonne, Licht und Farben; Lichter in den Orten am Abend\nBleibt gleich: Datum und Jahreszeit; Wie schnell die Zeit läuft", ClampMin="0", ClampMax="24", UIMin="0", UIMax="24"))
	double StartHour = 9.5;

	/** Light of the moon and of nights without one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky", meta=(DisplayName="Licht in der Nacht", ToolTip="Wie hell Mond und Restlicht sind. Höher sieht man das Schiff nachts besser, 0 ist stockdunkel.\n\nÄndert sich mit: Schiff, Küste und Meer bei Nacht\nBleibt gleich: Tag und Dämmerung; Sterne und der Mond selbst", ClampMin="0", ClampMax="5", UIMin="0", UIMax="5"))
	double NightLight = 1.0;

	/** Day of the year when the game starts. 0: today. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sky|Details", meta=(DisplayName="Tag im Jahr beim Start", ToolTip="1 ist der 1. Januar, 172 der längste Tag im Norden. 0 nimmt das heutige Datum.\n\nÄndert sich mit: Wie hoch die Sonne steigt und wie lang der Tag ist; Temperatur, Schnee und Farbe der Wälder\nBleibt gleich: Uhrzeit beim Start", ClampMin="0", ClampMax="366", UIMin="0", UIMax="366"))
	double StartDay = 0.0;

	UFUNCTION(BlueprintCallable, Category="Sky")
	void SetHour(double Hour);

	UFUNCTION(BlueprintPure, Category="Sky")
	double GetHour() const { return Sky.SolarHour; }

	/** Height of the sun above the horizon in degrees. */
	UFUNCTION(BlueprintPure, Category="Sky")
	double GetSunHeight() const { return Sky.SunHeight; }

	/** Date and hour in seconds since 1970, UTC. For saved games. */
	UFUNCTION(BlueprintPure, Category="Sky|Save")
	double GetUnixTime() const { return UnixTime; }

	UFUNCTION(BlueprintCallable, Category="Sky|Save")
	void SetUnixTime(double NewUnixTime);

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartSky();
	void UpdateTime(float DeltaSeconds);
	void UpdateLights();
	/** Planet of the atmosphere and eye of the sky light follow the ship, dust in the air dims both. */
	void UpdatePlanet();
	/** The ship is somewhere else now, the hour there is another one. */
	void ForgetPlace();
	void DrawSkyDebug() const;

	const BcsLiving::FSky& GetSky() const { return Sky; }
	/** Brightness of the sun of the level at noon. */
	double GetSunIntensity() const { return SunIntensity; }
	/** Direction to the light that glitters on the water: the sun, at night the moon. */
	FVector GetWaterLight() const;

private:
	double UnixTime = 0.0;
	BcsLiving::FSky Sky;
	double SunIntensity = 10.0;
	float OldSunIntensity = 10.f;
	FRotator OldSunRotation = FRotator::ZeroRotator;
	float OldSkyLight = 1.f;
	float OldSkyLightInFog = 1.f;
	float OldDust = 0.004f;

	// Taken from the living world before every step
	FVector CameraLocation = FVector::ZeroVector;
	double SeaLevel = 0.0;
	int32 LivingQuality = 2;
	double ShipLatitude = 0.0;
	double ShipLongitude = 0.0;
	BcsLiving::FWeather Weather;

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(Transient)
	TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(Transient)
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SkyDome;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SkyMaterial;

	void LookAround();
};
