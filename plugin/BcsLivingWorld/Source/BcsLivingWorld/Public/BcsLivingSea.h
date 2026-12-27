#pragma once

#include "BcsLivingSystem.h"
#include "CoreMinimal.h"
#include "LivingMath.h"
#include "BcsLivingSea.generated.h"

class AActor;
class UMaterialInstanceDynamic;
class UPrimitiveComponent;
class UStaticMeshComponent;
class UWaterWavesBase;

/** What somebody else wants of the sea for a while, e.g. a zone of the map. Only what is ticked counts, the rest stays as it is. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsSeaOverride
{
	GENERATED_BODY()

	/** 0 no effect, 1 replaces the value. In between both mix, e.g. at the edge of a zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(ClampMin="0", ClampMax="1"))
	double Weight = 1.0;

	/** The higher one wins. With the same priority the one that came last. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(InlineEditConditionToggle))
	bool bSetWaveScale = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(DisplayName="Wellenhöhe", ToolTip="Macht alle Wellen höher oder flacher. Bei 1 so hoch, wie der Wind sie in Wirklichkeit macht. Wie viel Wind weht, bestimmt weiter das Wetter.\n\nÄndert sich mit: Wie stark dein Schiff schaukelt; Boote am Kai, Delfine und Wal; Die Schaumspur zerreißt bei hohen Wellen schneller\nBleibt gleich: Bug- und Heckwelle (Schiff im Wasser); Wind, Regen und Wolken (Wetter)", ClampMin="0", ClampMax="3", UIMin="0", UIMax="3"))
	double WaveScale = 2.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(InlineEditConditionToggle))
	bool bSetFoamAmount = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(DisplayName="Schaumkronen und Brandung", ToolTip="Wie viel Weiß auf den Wellen und am Strand liegt. Bei 1 so viel, wie der Wind in Wirklichkeit macht.\n\nÄndert sich mit: Nur das Bild des Wassers\nBleibt gleich: Schaum am Rumpf und hinter dem Heck (Schiff im Wasser); Höhe der Wellen und Auftrieb", ClampMin="0", ClampMax="1", UIMin="0", UIMax="1"))
	double FoamAmount = 0.1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(InlineEditConditionToggle))
	bool bSetWind = false;

	/** m/s */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(EditCondition="bSetWind", ClampMin="0", ClampMax="30"))
	double WindSpeed = 8.0;

	/** Where the wind comes from in degrees: 0 north, 90 east. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=(EditCondition="bSetWind", ClampMin="0", ClampMax="360"))
	double WindFrom = 270.0;
};

/** What the sea cannot find again by itself after loading a game. */
USTRUCT(BlueprintType)
struct BCSLIVINGWORLD_API FBcsSeaState
{
	GENERATED_BODY()

	/** Wind that has made the waves so far, m/s. */
	UPROPERTY(BlueprintReadWrite, SaveGame, Category="Sea")
	double WindSpeed = 6.0;

	/** Where it comes from in degrees: 0 north, 90 east. */
	UPROPERTY(BlueprintReadWrite, SaveGame, Category="Sea")
	double WindFrom = 180.0;

	/** Open water upwind in km. */
	UPROPERTY(BlueprintReadWrite, SaveGame, Category="Sea")
	double OpenWater = 200.0;
};

/** The sea: waves by wind and open water, drawn with an own surface. The Water plugin gets the same waves, so ships float on what one sees. */
UCLASS(ClassGroup=(BCS), meta=(DisplayName="Meer"))
class BCSLIVINGWORLD_API UBcsLivingSea : public UBcsLivingSystem
{
	GENERATED_BODY()

public:
	/** All waves larger or smaller, 1 is what the wind makes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=())
	double WaveScale = 2.0;

	/** White caps and surf, 1 is what the wind would make. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea", meta=())
	double FoamAmount = 0.1;

	/** Off: the two values below count, so the sea also runs without the weather. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea|Details", meta=(DisplayName="Wind vom Wetter", ToolTip="An: Der Wind des Wetters macht die Wellen. Aus: Es gelten die zwei Werte darunter, so läuft das Meer auch ohne Wetter.\n\nÄndert sich mit: Höhe und Richtung der Wellen\nBleibt gleich: Wolken, Regen und der Wind für alles andere"))
	bool bWindFromWeather = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea|Details", meta=(DisplayName="Eigener Wind", ToolTip="Windstärke nur für das Meer. 3 ist fast ruhig, 8 eine frische Brise, 25 Sturm.\n\nÄndert sich mit: Höhe und Länge der Wellen; Schaumkronen; Wie rau die kleinen Wellen sind\nBleibt gleich: Wolken, Regen und der Wind für alles andere", ClampMin="0", ClampMax="30", UIMin="0", UIMax="30", EditCondition="!bWindFromWeather"))
	double OwnWindSpeed = 8.0;

	/** Where the wind comes from in degrees: 0 north, 90 east. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sea|Details", meta=(DisplayName="Eigene Windrichtung", ToolTip="Woher der Wind für das Meer kommt: 0 Norden, 90 Osten, 180 Süden, 270 Westen.\n\nÄndert sich mit: Wohin die Wellen laufen; Welche Küste Schutz gibt\nBleibt gleich: Die Dünung, sie kommt von weit her aus eigener Richtung", ClampMin="0", ClampMax="360", UIMin="0", UIMax="360", EditCondition="!bWindFromWeather"))
	double OwnWindFrom = 270.0;

	/** Height of the drawn sea at a place in cm, without the horizontal shift of the crests. */
	UFUNCTION(BlueprintPure, Category="Sea")
	double GetSeaHeight(FVector Location) const;

	/** Mean height of the highest third of all waves in m. */
	UFUNCTION(BlueprintPure, Category="Sea")
	double GetWaveHeight() const { return WaveHeight; }

	/** Sets the sea from outside until ClearSeaOverride, e.g. for a zone. Source is a name of your choice, the same name replaces the earlier one. */
	UFUNCTION(BlueprintCallable, Category="Sea|Override")
	void SetSeaOverride(FName Source, const FBcsSeaOverride& Override);

	UFUNCTION(BlueprintCallable, Category="Sea|Override")
	void ClearSeaOverride(FName Source);

	/** For saved games. */
	UFUNCTION(BlueprintPure, Category="Sea|Save")
	FBcsSeaState GetSeaState() const;

	/** Puts the sea back as it was, without waiting for the wind. */
	UFUNCTION(BlueprintCallable, Category="Sea|Save")
	void SetSeaState(const FBcsSeaState& State);

	/** Compares the drawn waves with what ships float on and writes the difference to the log. */
	UFUNCTION(BlueprintCallable, Category="Sea")
	void LogSeaCheck() const;

	virtual void ApplySwitch() override;
	virtual TConstArrayView<FBcsLivingSetting> GetSettings() const override;
	virtual FString GetSystemLabel() const override;
	virtual TArray<FString> GetSystemLines() const override;
	virtual double GetNumber(const FString& Name) const override;

	// Called by the living world
	void StartSea();
	void StopSea();
	void UpdateSea(float DeltaSeconds);
	void DrawSeaDebug() const;
	/** The ship is somewhere else now, so nothing of the old place counts any more. */
	void ForgetPlace();
	/** The waves have the strength of the wind at once instead of slowly. */
	void SkipRise();

	/** For systems that draw something of their own into the sea. */
	UMaterialInstanceDynamic* GetMaterial() const { return SeaMaterial; }
	bool IsSeaVisible() const { return bSeaVisible; }
	/** The wind the waves have reached so far, m/s, and where it blows to in radians from north to east. */
	double GetSeaWind() const { return SeaWind; }
	double GetSeaWindDirection() const { return SeaWindDirection; }
	/** Open water upwind in km. */
	double GetFetch() const { return Fetch; }

private:
	struct FSeaWave
	{
		FVector2D Vector = FVector2D::ZeroVector;
		double Speed = 0.0;
		double Amplitude = 0.0;
		double Wanted = 0.0;
	};
	struct FNamedOverride
	{
		FName Source;
		FBcsSeaOverride Values;
	};
	TArray<FNamedOverride> Overrides;
	TArray<FSeaWave> SeaWaves;
	double SeaWind = 6.0;
	double SeaWindDirection = 0.0;
	double Fetch = 200.0;
	double NextFetch = 0.0;
	double NextWater = 0.0;
	double NextWaves = 0.0;
	double SeaTime = 0.0;
	double WaveHeight = 0.0;
	FVector GridCenter = FVector::ZeroVector;
	bool bSeaVisible = false;
	/** Color of the water: absorption (1/m) and the share of the light that deep water gives back, slowly followed. */
	FVector Absorption = FVector::ZeroVector;
	FVector DeepColor = FVector::ZeroVector;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SeaMeshes;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SeaMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UWaterWavesBase> SeaWaveAsset;
	UPROPERTY(Transient)
	TObjectPtr<UWaterWavesBase> OldWaves;
	TWeakObjectPtr<AActor> WaterBody;
	TArray<TWeakObjectPtr<UPrimitiveComponent>> HiddenWater;

	/** A value with everything that comes from outside. */
	double Mixed(double Own, bool FBcsSeaOverride::* bSet, double FBcsSeaOverride::* Value) const;
	/** Wind that wants to make waves now: m/s and where it blows to. */
	void FindWind(double& OutSpeed, double& OutDirection) const;
	std::vector<BcsLiving::FWave> MakeWaves(double Scale) const;
	void UpdateFetch();
	void UpdateWaves(bool bNow);
	/** Hides the water surface of the level and gives its ocean our waves. */
	void TakeWater();
	void SetWavesOfWater(UWaterWavesBase* Waves);
	void ShowSea(bool bShow);
};
