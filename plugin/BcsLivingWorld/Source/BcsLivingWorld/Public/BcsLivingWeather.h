#pragma once

#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "BcsLivingWeather.generated.h"

UENUM(BlueprintType)
enum class EBcsLivingWeather : uint8
{
	/** Follows place, season and time. */
	Auto,
	Clear,
	Fair,
	Cloudy,
	Overcast,
	Drizzle,
	Rain,
	Thunder,
	Storm,
	Fog,
	Snow,
	Dust
};

/** The weather around the ship right now, e.g. for gameplay and sounds. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsLivingWeatherState
{
	GENERATED_BODY()

	/** 0 blue sky, 1 closed. */
	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float Clouds = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float Rain = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float Snow = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float Fog = 0.f;

	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float Thunder = 0.f;

	/** m/s */
	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float WindSpeed = 0.f;

	/** Where the wind blows to, length 1. */
	UPROPERTY(BlueprintReadOnly, Category="Weather")
	FVector WindDirection = FVector(1.0, 0.0, 0.0);

	/** Degrees Celsius. */
	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float Temperature = 0.f;

	/** Mean height of the highest third of all waves in m. */
	UPROPERTY(BlueprintReadOnly, Category="Weather")
	float WaveHeight = 0.f;
};

/** Weather that somebody else wants for a while, e.g. a cold or stormy zone of the map. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsWeatherOverride
{
	GENERATED_BODY()

	/** 0 no effect, 1 replaces the weather. In between both mix, e.g. at the edge of a zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(ClampMin="0", ClampMax="1"))
	double Weight = 1.0;

	/** The higher one wins. With the same priority the one that came last. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather")
	EBcsLivingWeather Weather = EBcsLivingWeather::Storm;
};

/** The weather: follows place, season and hour, or is set by hand or by a zone. Switched off it is calm and friendly. */
// Python drops the letters in front, and there EBcsLivingWeather has this name already
UCLASS(ClassGroup=(BCS), meta=(ScriptName="BcsLivingWeatherSystem"))
class BCSLIVINGWORLD_API UBcsLivingWeather : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	/** Auto follows place, season and hour. Everything else stays until it is changed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Weather", meta=(DisplayName="Wetterart", ToolTip="Auto folgt Ort, Jahreszeit und Uhrzeit. Alles andere bleibt, bis es geändert wird."))
	EBcsLivingWeather WeatherMode = EBcsLivingWeather::Auto;

	/** More or fewer clouds than the weather brings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(DisplayName="Mehr oder weniger Wolken", ToolTip="Wird zum Wetter dazugezählt. Unter 0 reißt der Himmel auf, über 0 zieht er sich zu.\n\nÄndert sich mit: Sonne oder Schatten auf Schiff und Meer; Ohne Wolken gibt es auch keinen Regen\nBleibt gleich: Wind und Wellen; Nebel", ClampMin="-1", ClampMax="1", UIMin="-1", UIMax="1"))
	double CloudBias = 0.0;

	/** Rain and snow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(DisplayName="Regen und Schnee", ToolTip="Wie stark es regnet oder schneit, wenn das Wetter es bringt. 0 heißt immer trocken.\n\nÄndert sich mit: Tropfen und Flocken; Sicht; Nasses oder weißes Deck und Land\nBleibt gleich: Ob und wann es regnet; Wolken und Wind", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double RainAmount = 1.0;

	/** Wind of the weather. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(DisplayName="Wind", ToolTip="Macht den Wind des Wetters stärker oder schwächer.\n\nÄndert sich mit: Höhe der Wellen und Schaumkronen (Meer); Schräger Regen, ziehende Wolken, Bäume; Tiere bleiben bei Sturm weg\nBleibt gleich: Richtung des Winds; Wolken und Regen", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double WindAmount = 1.0;

	/** Fog of the weather. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather", meta=(DisplayName="Nebel", ToolTip="Wie dicht der Nebel wird, wenn das Wetter ihn bringt. 0 heißt nie Nebel.\n\nÄndert sich mit: Wie weit man sieht; Nebelschwaden auf dem Wasser\nBleibt gleich: Dunst in der Ferne (Wolken und Luft); Wann es Nebel gibt", ClampMin="0", ClampMax="2", UIMin="0", UIMax="2"))
	double FogAmount = 1.0;

	/** How often lightning strikes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather|Details", meta=(DisplayName="Gewitter", ToolTip="Wie oft es bei Gewitter und Sturm blitzt. 0 heißt nie.\n\nÄndert sich mit: Zahl der Blitze; Farbe des Himmels bei Gewitter\nBleibt gleich: Regen und Wind", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double ThunderAmount = 1.0;

	/** Seconds until new weather has arrived. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Weather|Details", meta=(DisplayName="Dauer eines Wetterwechsels", ToolTip="So lange dauert es, bis neues Wetter da ist.\n\nÄndert sich mit: Wie schnell Wolken, Licht und Regen wechseln\nBleibt gleich: Das Meer folgt langsamer, erst nach etwa 25 Sekunden; Wie das Wetter am Ende aussieht", ClampMin="0.1", ClampMax="120", UIMin="0.1", UIMax="120"))
	double WeatherBlendTime = 7.0;

	UFUNCTION(BlueprintCallable, Category="Weather")
	void SetWeather(EBcsLivingWeather NewWeather);

	UFUNCTION(BlueprintPure, Category="Weather")
	EBcsLivingWeather GetWeatherMode() const { return WeatherMode; }

	UFUNCTION(BlueprintPure, Category="Weather")
	FBcsLivingWeatherState GetWeatherState() const;

	/** Sets the weather from outside until ClearWeatherOverride, e.g. for a zone. Source is a name of your choice, the same name replaces the earlier one. */
	UFUNCTION(BlueprintCallable, Category="Weather|Override")
	void SetWeatherOverride(FName Source, const FBcsWeatherOverride& Override);

	UFUNCTION(BlueprintCallable, Category="Weather|Override")
	void ClearWeatherOverride(FName Source);

	/** The new weather is there at once, e.g. after loading a game. */
	UFUNCTION(BlueprintCallable, Category="Weather")
	void SkipBlend();

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartWeather();
	void UpdateWeather(float DeltaSeconds);
	void ForgetPlace();
	void DrawWeatherDebug() const;

	const BcsLiving::FWeather& GetNow() const { return Weather; }
	/** Puts back what a saved game knew, without blending. */
	void RestoreWeather(EBcsLivingWeather Mode, double NewWetness, double NewSnowCover);
	/** 0 dry, 1 dripping wet. */
	double GetWetness() const { return Wetness; }
	/** 0 none, 1 everything white. */
	double GetSnowCover() const { return SnowCover; }

	struct FWeatherName
	{
		EBcsLivingWeather Weather;
		const TCHAR* Name;
		const TCHAR* Label;
	};
	static TConstArrayView<FWeatherName> GetWeatherNames();

private:
	struct FNamedOverride
	{
		FName Source;
		FBcsWeatherOverride Values;
	};
	TArray<FNamedOverride> Overrides;
	BcsLiving::FWeather Weather;
	BcsLiving::FWeather WeatherTarget;
	/** The same before the values of the system change it. */
	BcsLiving::FWeather WeatherAsIs;
	double NextWeather = 0.0;
	double Wetness = 0.0;
	double SnowCover = 0.0;

	void FindTarget();
};
