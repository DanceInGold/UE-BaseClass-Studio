#pragma once

#include "Async/Future.h"
#include "BcsLivingShipWater.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/SharedPointer.h"
#include "TownPlanner.h"
#include "UObject/ObjectKey.h"
#include "BcsLivingWorldActor.generated.h"

class SWidget;
class UBcsLivingBowWave;
class UBcsLivingSea;
class UBcsLivingSystem;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPostProcessComponent;
class UProceduralMeshComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
class UVolumetricCloudComponent;
struct FStreamableHandle;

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

/** Functions of the world system of the project. Found by name, so the plugin works without its class. */
struct FBcsWorldLink
{
	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<UFunction> ToLatLon;
	TWeakObjectPtr<UFunction> ToWorld;
	TWeakObjectPtr<UFunction> Nearest;
	TWeakObjectPtr<UFunction> Ground;
	TWeakObjectPtr<UFunction> Land;
	TWeakObjectPtr<UFunction> Ship;
	TWeakObjectPtr<UFunction> Move;
	TWeakObjectPtr<UFunction> Coast;
};

/** Plants on one piece of land of the world system. */
struct FBcsForestPatch
{
	TWeakObjectPtr<UProceduralMeshComponent> Source;
	FVector Corner = FVector::ZeroVector;
	/** -1 as long as nothing stands there. */
	int32 Tier = -1;
	int32 WantedTier = -1;
	int32 Revision = 0;
	bool bGrass = false;
	/** When the land disappeared. */
	double GoneSince = -1.0;
	int32 PlantCount = 0;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	TFuture<TSharedPtr<BcsLiving::FScatterResult>> Work;
	bool bWorking = false;
};

/** A place of the settlement list. */
struct FBcsSettlement
{
	FString Name;
	double Latitude = 0.0;
	double Longitude = 0.0;
	double Population = 0.0;
	int32 Style = 0;
	bool bPort = false;
};

/** A town while it is being built and afterwards. */
struct FBcsTown
{
	enum class EStage : uint8
	{
		FindShore,
		Sample,
		Plan,
		Spawn,
		Done,
		Failed
	};
	FString Name;
	uint64 Key = 0;
	FVector Center = FVector::ZeroVector;
	BcsLiving::FTownInput Input;
	EStage Stage = EStage::FindShore;
	int32 Cursor = 0;
	double RetryAt = 0.0;
	TSharedPtr<BcsLiving::FGroundGrid> Grid;
	TFuture<TSharedPtr<BcsLiving::FTownPlan>> Work;
	TSharedPtr<BcsLiving::FTownPlan> Result;
	/** Transforms and custom data by mesh, on their way into the level. */
	TArray<TArray<FTransform>> Transforms;
	TArray<TArray<float>> Data;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> OldMeshes;
	/** Ground heights at some places, to notice when finer land arrives. */
	TArray<FVector> Checks;
	double NextCheck = 0.0;
};

/** A boat that rides the waves. */
struct FBcsBoat
{
	TWeakObjectPtr<UStaticMeshComponent> Mesh;
	uint64 Town = 0;
	FVector Location = FVector::ZeroVector;
	double Yaw = 0.0;
	double HalfLength = 500.0;
	double HalfWidth = 180.0;
};

struct FBcsBird
{
	double Radius = 3000.0;
	double Height = 2000.0;
	double Speed = 0.3;
	double Phase = 0.0;
	double Wobble = 0.0;
	double Scale = 1.0;
	int32 Side = 1;
};

struct FBcsFlock
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
	TArray<FBcsBird> Birds;
	double Age = 0.0;
	double Until = 0.0;
	double WingTime = 1.0;
	double Glide = 0.5;
};

struct FBcsSeaAnimal
{
	/** Relative to the group: along its course and across. */
	FVector2D Offset = FVector2D::ZeroVector;
	double Phase = 0.0;
	double Scale = 1.0;
	double LastHeight = 0.0;
};

/** A family of dolphins or a whale. */
struct FBcsPod
{
	TWeakObjectPtr<UInstancedStaticMeshComponent> Mesh;
	TArray<FBcsSeaAnimal> Animals;
	bool bWhale = false;
	bool bBreach = false;
	FVector Location = FVector::ZeroVector;
	double Yaw = 0.0;
	double Speed = 400.0;
	double Age = 0.0;
	double Duration = 90.0;
	int32 Blows = 0;
};

struct FBcsSplash
{
	FVector Location = FVector::ZeroVector;
	double Start = 0.0;
	double Duration = 1.0;
	double Size = 1.0;
	double Height = 1.0;
	double Kind = 0.0;
};

/**
 * Day and night, weather, sea, forests, towns and animals around the ship. This actor is the ground all systems stand on: place, time, ship,
 * camera, coast, quality and models. The systems are components on it, see UBcsLivingSystem. The sea, the ship in the water and the bow wave already are, the others are still
 * parts of this class with a .cpp of their own. Starts by itself, see UBcsLivingWorldSubsystem.
 */
UCLASS()
class BCSLIVINGWORLD_API ABcsLivingWorldActor : public AActor
{
	GENERATED_BODY()

public:
	ABcsLivingWorldActor();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostLoad() override;

	static bool IsWorldSystem(const AActor* Actor);
	static bool IsOcean(const AActor* Actor);

	// Time

	/** Game seconds per real second. 60: a day takes 24 minutes. 1: as long as in reality. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time", meta=(ClampMin="0"))
	double TimeSpeed = 40.0;

	/** Hour by the sun at the place of the ship when the game starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time", meta=(ClampMin="0", ClampMax="24"))
	double StartHour = 9.5;

	/** Day of the year when the game starts. 0: today. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time", meta=(ClampMin="0", ClampMax="366"))
	int32 StartDay = 0;

	UFUNCTION(BlueprintCallable, Category="Living World|Time")
	void SetHour(double Hour);

	UFUNCTION(BlueprintPure, Category="Living World|Time")
	double GetHour() const { return Sky.SolarHour; }

	/** Height of the sun above the horizon in degrees. */
	UFUNCTION(BlueprintPure, Category="Living World|Time")
	double GetSunHeight() const { return Sky.SunHeight; }

	/** Where it is used without a world system. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time")
	double DefaultLatitude = 53.9;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time")
	double DefaultLongitude = 8.7;

	// Weather

	/** Seconds until new weather has arrived. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Weather", meta=(ClampMin="0.1", Units="s"))
	double WeatherBlendTime = 7.0;

	/** Strength of the color grading by weather, region and time of day. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Weather", meta=(ClampMin="0", ClampMax="1"))
	float GradingStrength = 1.f;

	UFUNCTION(BlueprintCallable, Category="Living World|Weather")
	void SetWeather(EBcsLivingWeather NewWeather);

	UFUNCTION(BlueprintPure, Category="Living World|Weather")
	EBcsLivingWeather GetWeatherMode() const { return WeatherMode; }

	UFUNCTION(BlueprintPure, Category="Living World|Weather")
	FBcsLivingWeatherState GetWeatherState() const;

	/** Time, weather and sea as one text for a saved game. The main menu of UE BaseClass Studio calls it by name. */
	UFUNCTION(BlueprintPure, Category="Living World|Save")
	FString GetSaveState() const;

	/** Puts them back at once, without blending. The ship has to be at its place already, the weather depends on it. */
	UFUNCTION(BlueprintCallable, Category="Living World|Save")
	void RestoreSaveState(const FString& SavedState);

	/** Place for a ship of this size at the quay of the nearest port town, for the middle of the hull. Heading and OutYaw in degrees, lengths in cm. */
	UFUNCTION(BlueprintCallable, Category="Living World|Save")
	bool FindBerth(FVector Near, double Heading, double Range, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const;

	/** Lightning with thunder-light near the ship. */
	UFUNCTION(BlueprintCallable, Category="Living World|Weather")
	void Strike();

	/** Mist that lies on the water: in the morning, in fog and in heavy rain. 0 switches it off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Weather", meta=(ClampMin="0", ClampMax="3"))
	float SeaMist = 1.f;

	// Sea

	/** Waves, white caps and the surface of the sea with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Sea")
	UBcsLivingSea* GetSea() const { return Sea; }

	/** Waves, foam and current of the own ship with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Ship Water")
	UBcsLivingShipWater* GetShipWater() const { return ShipWater; }

	/** Sheet of water, foam and spray at the bow with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Bow Wave")
	UBcsLivingBowWave* GetBowWave() const { return BowWave; }

	/** Height of the drawn sea at a place in cm, without the horizontal shift of the crests. */
	UFUNCTION(BlueprintPure, Category="Living World|Sea")
	double GetSeaHeight(FVector Location) const;

	// FluidNinja LIVE

	/** Dense rain of FluidNinja in front of the camera, in addition to the drops that know roofs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|FluidNinja", meta=(ClampMin="0", ClampMax="2"))
	float NinjaRainAmount = 1.f;

	// Land

	/** Trees stand this far around the ship. Beyond about a third of it, one model stands for a whole grove. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Land", meta=(ClampMin="50000", Units="cm"))
	double ForestRadius = 1000000.0;

	/** Towns are built when they are this near. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Land", meta=(ClampMin="50000", Units="cm"))
	double TownRadius = 900000.0;

	/** 0.25 thin to 2 very dense. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Land", meta=(ClampMin="0.25", ClampMax="2"))
	double PlantDensity = 1.0;

	UFUNCTION(BlueprintCallable, Category="Living World|Land")
	void RebuildLand();

	// Animals

	/** Off: animals come only by command. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Animals")
	bool bAnimalsVisit = true;

	/** Optional blueprint actor for the blow and the splashes, instead of the built-in ones. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Animals")
	TSubclassOf<AActor> SplashEffect;

	/** Seconds until the splash actor is removed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Animals", meta=(ClampMin="0.1", Units="s"))
	float SplashEffectLifeSpan = 6.f;

	UFUNCTION(BlueprintCallable, Category="Living World|Animals")
	void CallBirds();

	UFUNCTION(BlueprintCallable, Category="Living World|Animals")
	void CallDolphins();

	UFUNCTION(BlueprintCallable, Category="Living World|Animals")
	void CallWhale(bool bWithBreach = false);

	// Tests

	/** Switches everything on or off, e.g. to compare frame times. */
	UFUNCTION(BlueprintCallable, Category="Living World")
	void SetLivingWorldEnabled(bool bEnable);

	UFUNCTION(BlueprintPure, Category="Living World")
	bool IsLivingWorldEnabled() const { return bLivingEnabled; }

	/** 0 low, 1 medium, 2 high, 3 very high: plants, clouds and rain. */
	UFUNCTION(BlueprintCallable, Category="Living World")
	void SetLivingQuality(int32 Quality);

	/** Moves the ship to a place from the list of the test panel. */
	UFUNCTION(BlueprintCallable, Category="Living World")
	bool GoToRegion(const FString& Name);

	/** Writes time, weather, sea, forests, towns and animals to the log. */
	UFUNCTION(BlueprintCallable, Category="Living World")
	void LogLivingWorld() const;

	struct FRegion
	{
		const TCHAR* Name;
		const TCHAR* Label;
		double Latitude;
		double Longitude;
	};
	static TConstArrayView<FRegion> GetRegions();
	static ABcsLivingWorldActor* Find(const UWorld* World);
	/** The lines of the test panel. */
	TArray<FString> GetStatusLines() const;
	void ToggleMenu();
	/** Writes what every part of the tick has cost since the last time. */
	void LogCost();

	// The ground for the systems

	/** All systems that are components of their own already. */
	TArray<UBcsLivingSystem*> GetSystems() const;
	const FVector& GetShipLocation() const { return ShipLocation; }
	const FVector& GetCameraLocation() const { return CameraLocation; }
	/** The ship with everything a system needs to know about it. */
	FBcsShipView GetShipView() const;
	/** 0 low to 3 very high. */
	int32 GetLivingQuality() const { return LivingQuality; }
	double GetSeaLevel() const { return SeaLevel; }
	double GetShipLatitude() const { return ShipLatitude; }
	double GetShipLongitude() const { return ShipLongitude; }
	double GetUnixTime() const { return UnixTime; }
	BcsLiving::EBiome GetBiome() const { return Biome; }
	const BcsLiving::FWeather& GetWeather() const { return Weather; }
	/** Direction to the light that glitters on the water: the sun, at night the moon. */
	FVector GetWaterLight() const;
	bool IsLand(const FVector& Location) const;
	/** Height above the sea in cm and distance to the shore in cm. */
	bool ReadGround(const FVector& Location, double& OutHeight, double& OutShore) const;
	/** Where the materials count from: near the camera, on a grid that floats hold exactly. */
	FVector GetMaterialOrigin() const;
	static void SetMaterialOrigin(UMaterialInstanceDynamic& Material, const FVector& Origin);
	UStaticMesh* LoadMesh(const FString& Name);
	UMaterialInterface* LoadMaterial(const FString& Name);
	UMaterialInstanceDynamic* MakeMaterial(const FString& Name);
	/** bSolid: a thing with light and shadow of its own, not a helper that follows the camera. */
	UStaticMeshComponent* AddMesh(const FString& MeshName, UMaterialInterface* Material, bool bSolid = false);

private:
	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingSea> Sea;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingShipWater> ShipWater;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingBowWave> BowWave;

	// Where the values of the sea and of the ship in the water were before they became systems of their own. Levels and blueprints from then still have them, PostLoad hands them on
	UPROPERTY()
	bool bReplaceOcean_DEPRECATED = true;
	UPROPERTY()
	double WaveScale_DEPRECATED = 1.0;
	UPROPERTY()
	float FoamAmount_DEPRECATED = 0.1f;
	UPROPERTY()
	float WakeStrength_DEPRECATED = 1.f;
	UPROPERTY()
	float WakeDepth_DEPRECATED = 1.f;
	UPROPERTY()
	float ShipFoam_DEPRECATED = 0.1f;
	UPROPERTY()
	float TrailFoam_DEPRECATED = 2.f;
	UPROPERTY()
	float TrailTime_DEPRECATED = 80.f;
	UPROPERTY()
	float FoamTearing_DEPRECATED = 1.f;
	UPROPERTY()
	bool bUseFluidNinja_DEPRECATED = true;
	UPROPERTY()
	float SimulationStrength_DEPRECATED = 1.f;
	UPROPERTY()
	double SimulationSize_DEPRECATED = 0.0;
	UPROPERTY()
	int32 SimulationResolution_DEPRECATED = 0;

	// Shared, BcsLivingWorldActor.cpp
	FBcsWorldLink Link;
	FVector ShipLocation = FVector::ZeroVector;
	FVector ShipVelocity = FVector::ZeroVector;
	FVector CameraLocation = FVector::ZeroVector;
	FRotator CameraRotation = FRotator::ZeroRotator;
	TWeakObjectPtr<AActor> Ship;
	double SeaLevel = 0.0;
	double WorldWidth = 0.0;
	double ShipLatitude = 0.0;
	double ShipLongitude = 0.0;
	bool bLivingEnabled = true;
	int32 LivingQuality = 2;
	TMap<FString, int32> OldRenderSettings;
	double NextLinkSearch = 0.0;
	double ShipHalfLength = 1500.0;
	double ShipHalfWidth = 400.0;
	double NextShipSize = 0.0;
	BcsLiving::EBiome Biome = BcsLiving::EBiome::Atlantic;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UObject>> LoadedAssets;

	/** Assets that are not there, reported once. */
	TSet<FString> MissingAssets;
	/** Reads all models in the background while the level starts and keeps them. */
	TSharedPtr<FStreamableHandle> ModelsLoading;
	void PreloadModels();

	void FindWorldSystem();
	/** Console variables of the engine that this world needs. They get their old values back when the level ends. */
	void UseRenderSettings(bool bUse);
	bool bDarkReflection = false;
	void UpdateReflection();
	/** Pictures for bcs.LivingWorld.Shots, LivingShots.cpp. */
	void UpdateShots();
	void UpdateView(float DeltaSeconds);
	bool ToLatLon(const FVector& Location, double& OutLatitude, double& OutLongitude) const;
	bool ToWorld(double Latitude, double Longitude, FVector& OutLocation) const;
	FVector ToNearest(const FVector& Location) const;
	bool FindCoast(FVector& OutLocation) const;
	AActor* AskForShip() const;
	/** The ship below the player, if the world system names none. */
	AActor* FindVessel(APawn* Pawn) const;
	UInstancedStaticMeshComponent* AddInstances(const FString& MeshName, UMaterialInterface* Material, const FVector& Location, const TArray<FTransform>& Transforms, const TArray<float>* Data, int32 DataCount);

	// Sky and weather, LivingSky.cpp
	double UnixTime = 0.0;
	BcsLiving::FSky Sky;
	BcsLiving::FWeather Weather;
	BcsLiving::FWeather WeatherTarget;
	EBcsLivingWeather WeatherMode = EBcsLivingWeather::Auto;
	double NextWeather = 0.0;
	double Wetness = 0.0;
	double SnowCover = 0.0;
	FVector2D CloudShift = FVector2D::ZeroVector;
	double FlashStart = -100.0;
	double NextFlash = 0.0;
	FVector FlashLocation = FVector::ZeroVector;
	double SunIntensity = 10.0;
	double LastFog = -1.0;
	double LastHaze = -1.0;
	double LastGlow = 0.0;
	float OldSkyLightInFog = 1.f;
	int32 CoverRow = 0;
	TArray<float> CoverHeights;
	FVector CoverCenter = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(Transient)
	TObjectPtr<UDirectionalLightComponent> Moon;
	UPROPERTY(Transient)
	TObjectPtr<USkyLightComponent> SkyLight;
	float OldSkyLight = 1.f;
	UPROPERTY(Transient)
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(Transient)
	TObjectPtr<UExponentialHeightFogComponent> HeightFog;
	UPROPERTY(Transient)
	TObjectPtr<UVolumetricCloudComponent> Clouds;
	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Grading;
	UPROPERTY(Transient)
	TObjectPtr<UPointLightComponent> FlashLight;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> SkyDome;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> MistMesh;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MistMaterial;
	FVector2D MistShift = FVector2D::ZeroVector;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RainMesh;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Bolts;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SkyMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RainMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BoltMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> CoverTexture;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> OldCloudMaterial;

	void StartSky();
	void UpdateTime(float DeltaSeconds);
	void UpdateWeather(float DeltaSeconds);
	void UpdateLights();
	void UpdateClouds(float DeltaSeconds);
	void UpdateFog();
	void UpdateMist(float DeltaSeconds);
	void UpdateGrading();
	void UpdateRain(float DeltaSeconds);
	void UpdateCover();
	void UpdateLightning();
	void ShowSky(bool bShow);

	// Dense rain of FluidNinja LIVE, LivingNinjaRain.cpp
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> NinjaRain;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> NinjaDrops;

	void LoadNinjaRain();
	void StopNinjaRain();
	void UpdateNinjaRain();
	/** Is the camera below a roof or deck? */
	bool CoverAbove() const;

	// Forests and towns, LivingLand.cpp
	TMap<TObjectKey<UProceduralMeshComponent>, FBcsForestPatch> Forests;
	TArray<FBcsSettlement> Settlements;
	TArray<TSharedPtr<FBcsTown>> Towns;
	TArray<FBcsBoat> Boats;
	double NextForest = 0.0;
	double NextTowns = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PlantMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BuildingMaterial;

	void StartLand();
	void LoadSettlements();
	void UpdateForests();
	void StartForest(FBcsForestPatch& Patch, UProceduralMeshComponent* Source, int32 Tier, bool bGrass);
	bool FinishForest(FBcsForestPatch& Patch);
	void UpdateTowns();
	void CollectTowns();
	void StepTown(FBcsTown& Town);
	bool FindTownShore(const FVector& Start, FVector& OutShore) const;
	void SpawnTown(FBcsTown& Town);
	void RemoveTown(FBcsTown& Town);
	void UpdateBoats(float DeltaSeconds);
	void UpdateLandMaterials();
	void ClearLand();

	// Animals, LivingAnimals.cpp
	TArray<FBcsFlock> Flocks;
	TArray<FBcsPod> Pods;
	TArray<FBcsSplash> Splashes;
	double NextBirds = 12.0;
	double NextPod = 45.0;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AnimalMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> SplashMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> SplashMesh;

	void StartAnimals();
	void UpdateAnimals(float DeltaSeconds);
	void UpdateFlocks(float DeltaSeconds);
	void UpdatePods(float DeltaSeconds);
	void UpdateSplashes();
	void AddFlock(const FString& MeshName, int32 Count, double WingTime, double Glide, double Low, double High, double Wide);
	void AddSplash(const FVector& Location, double Size, double Height, double Duration, double Kind);
	bool FindOpenWater(double Distance, FVector& OutLocation) const;
	void ClearAnimals();

	// Test panel, LivingDebug.cpp
	/** What one part of the tick has cost since the last bcs.LivingWorld.Cost. */
	struct FPartCost
	{
		const TCHAR* Name = nullptr;
		double Sum = 0.0;
		double Most = 0.0;
	};
	TArray<FPartCost> Costs;
	int32 CostFrames = 0;
	TSharedPtr<SWidget> Menu;
	bool bMenuKeyBound = false;
	void BindMenuKey();
	void DrawLivingDebug() const;
};
