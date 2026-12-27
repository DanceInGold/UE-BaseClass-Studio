#pragma once

#include "Async/Future.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/SharedPointer.h"
#include "TownPlanner.h"
#include "UObject/ObjectKey.h"
#include "BcsLivingWorldActor.generated.h"

class SWidget;
class UBcsLivingSea;
class UBcsLivingSystem;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UMeshComponent;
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

/** Foam on the water, drawn from one picture into the next. It lies still and follows the ship only in whole cells. */
USTRUCT()
struct FBcsFoamPicture
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Now;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> Next;
	/** Edge of the square in cm. */
	double Side = 0.0;
	FVector2D Center = FVector2D::ZeroVector;
	/** Seconds until all foam is gone. */
	double Left = 0.0;
	bool bEmpty = true;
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
 * camera, coast, quality and models. The systems are components on it, see UBcsLivingSystem. The sea already is one, the others are still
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

	/** Waves of the ship upwards: how high the water piles up at the bow and in the crests behind the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Sea", meta=(ClampMin="0", ClampMax="3"))
	float WakeStrength = 1.f;

	/** Waves of the ship downwards: how deep the water sinks beside the hull, behind the stern and between the crests. 0 it never sinks below its level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Sea", meta=(ClampMin="0", ClampMax="3"))
	float WakeDepth = 1.f;

	/** Height of the drawn sea at a place in cm, without the horizontal shift of the crests. */
	UFUNCTION(BlueprintPure, Category="Living World|Sea")
	double GetSeaHeight(FVector Location) const;

	// FluidNinja LIVE

	/** Uses FluidNinja LIVE if the project has it: water that gives way to the ship, dense rain, mist over the water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|FluidNinja")
	bool bUseFluidNinja = true;

	/** Side of the simulated water around the ship in m, 0 = fits the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|FluidNinja", meta=(ClampMin="0", ClampMax="1000", Units="m"))
	double SimulationSize = 0.0;

	/** Cells along one side, 0 = by quality (512 to 2048). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|FluidNinja", meta=(ClampMin="0", ClampMax="4096"))
	int32 SimulationResolution = 0;

	/** How much of the simulation shows on the sea, 0 switches it off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|FluidNinja", meta=(ClampMin="0", ClampMax="3"))
	float SimulationStrength = 1.f;

	/** Dense rain of FluidNinja in front of the camera, in addition to the drops that know roofs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|FluidNinja", meta=(ClampMin="0", ClampMax="2"))
	float NinjaRainAmount = 1.f;

	// Foam of the ship

	/** Foam beside the hull, thrown aside by the bow and gone after some seconds. 0 switches it off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Ship Foam", meta=(ClampMin="0", ClampMax="2"))
	float ShipFoam = 0.1f;

	/** The white trail behind the stern. 0 switches it off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Ship Foam", meta=(ClampMin="0", ClampMax="2"))
	float TrailFoam = 2.f;

	/** The trail can be seen for this long on calm water, so its length follows from the speed of the ship. In a storm it is about a third less. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Ship Foam", meta=(ClampMin="5", ClampMax="600", Units="s"))
	float TrailTime = 80.f;

	/** How much waves, wind and rain tear the foam apart. 0 as if the sea was always calm, 1 as the weather is, 2 twice as much. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Ship Foam", meta=(ClampMin="0", ClampMax="2"))
	float FoamTearing = 1.f;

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
	/** Strength of the simulation on the sea and, if not negative, how strong its numbers act. */
	void SetSimulation(double Strength, double Slope = -1.0, double Rise = -1.0, double Drag = -1.0);
	/** Amount of the foam at the hull, then if not negative the look of all foam of the ship: width of the rim at the hull in cm, size of the pattern in cm, strength of its threads, how dense foam has to be, contrast, flow. */
	void SetShipFoam(const TArray<double>& Values);
	/** Writes how high the waves of the ship rise and how deep the water sinks, at the hull and behind the stern. */
	void LogWake() const;
	/** Writes how much foam lies to the left and to the right of the ship, and where its trail lies. */
	void LogShipFoam() const;
	/** Reads the pictures of the simulation back and writes their range to the log. */
	void LogNinja() const;
	/** Writes how the hull at the water was found, and draws it for some seconds. */
	void LogHull(bool bDraw) const;
	/** Writes what every part of the tick has cost since the last time. */
	void LogCost();

	// The ground for the systems

	/** All systems that are components of their own already. */
	TArray<UBcsLivingSystem*> GetSystems() const;
	const FVector& GetShipLocation() const { return ShipLocation; }
	const FVector& GetCameraLocation() const { return CameraLocation; }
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

	// Shape of the hull at the water, LivingHull.cpp
	struct FHullPart
	{
		TWeakObjectPtr<UMeshComponent> Mesh;
		/** In the space of the ship, cm. */
		FBox Box;
	};
	TArray<FHullPart> HullParts;
	/** Half widths to the right and to the left in cm, for each place along the ship and each height. */
	TArray<FVector2D> HullWidths;
	TWeakObjectPtr<AActor> HullShip;
	FVector HullScale = FVector::OneVector;
	FBox HullBox = FBox(ForceInit);
	/** What the picture covers in the space of the ship, cm. */
	double HullFrom = 0.0;
	double HullTo = 0.0;
	double HullLow = 0.0;
	/** Ends of the ship at the water and height of the water in the space of the ship, slowly followed. */
	double HullStern = 0.0;
	double HullBow = 0.0;
	double HullWater = 0.0;
	double NextHull = 0.0;
	/** How often the picture got another chance after a worse way. */
	int32 HullTries = 0;
	/** The ship HullSince and HullRest are about. */
	TWeakObjectPtr<AActor> HullSeen;
	double HullSince = 0.0;
	/** Until then the ship still went up or down fast. */
	double HullRest = 0.0;
	/** Next place to measure, -1 when nothing is to do. */
	int32 HullColumn = -1;
	/** 0 picture of a camera, 1 collision, 2 only the size of the ship. */
	int32 HullWay = 0;
	bool bHullReady = false;
	/** When the picture that counts is taken, 0 for the one that only warms up. */
	double HullPhotoAt = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> HullTexture;

	void UpdateHull();
	void MeasureHull(int32 Way);
	/** Distances from a camera below the ship to its hull. Returns the height of the picture. */
	int32 PhotographHull(TArray<FLinearColor>& OutDepths, double& OutLow);
	void ReadHullPhoto();
	void FinishHull();
	FLinearColor HullSpan() const;
	/** Tells the drawn sea where the hull is, so no water shows inside. */
	void DrawHullInSea();

	// Waves of the own ship, LivingWake.cpp
	/** Edge of the simulated square in cm and the ship it was made for. */
	double WakeSide = 0.0;
	double WakeHalfLength = 0.0;
	FVector2D WakeCenter = FVector2D::ZeroVector;
	/** Where the ship was in the last frame. */
	FVector2D WakeShip = FVector2D::ZeroVector;
	double WakeCourse = 0.0;
	bool bWakeEmpty = true;
	bool bNoWakeMaterial = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> WakeMaterial;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> WakeNow;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> WakeNext;

	void StartWake();
	void StopWake();
	void UpdateWake(float DeltaSeconds);

	// Foam of the own ship, LivingFoam.cpp
	UPROPERTY(Transient)
	FBcsFoamPicture SideFoam;
	UPROPERTY(Transient)
	FBcsFoamPicture TrailPicture;
	/** Where the ship was in the last frame, and the size the pictures were made for. */
	FVector2D FoamShip = FVector2D::ZeroVector;
	double FoamHalfLength = 0.0;
	bool bNoFoamMaterial = false;
	/** Look of the foam at the ship, see SetShipFoam. The width at the hull is the one at full speed. */
	double FoamReach = 170.0;
	double LaceTile = 1200.0;
	double LaceStrength = 12.0;
	double LaceDensity = 3.0;
	double LaceContrast = 3.0;
	double LaceFlow = 0.5;

	bool StartFoam(FBcsFoamPicture& Picture, double Side);
	void StopFoam();
	void StepFoam(FBcsFoamPicture& Picture, const BcsLiving::FFoamMaker& Maker, double Back, double Noise, double Time, double Rough);
	/** 0 on calm water to 1 in a storm. */
	double GetFoamTearing() const;
	void UpdateShipFoam(float DeltaSeconds);

	// FluidNinja LIVE, LivingNinja.cpp
	/** How strong the numbers of the simulation act: slope is how much steeper it looks than it is, rise in cm per pressure, drag in cm per speed. */
	double SimulationSlope = 2.0;
	double SimulationRise = 3.0;
	double SimulationDrag = 30.0;
	double NinjaSize = 0.0;
	/** VeloFromBrushMotion as FluidNinja has it now. */
	double NinjaPush = -0.01;
	/** Length of a frame in seconds, smoothed. */
	double NinjaFrame = 1.0 / 60.0;
	double NinjaStart = 0.0;
	TWeakObjectPtr<AActor> NinjaShip;
	FVector NinjaCenter = FVector::ZeroVector;

	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> NinjaSim;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> NinjaRain;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> NinjaFlow;
	UPROPERTY(Transient)
	TObjectPtr<UTextureRenderTarget2D> NinjaPress;

	/** Loaded when the level starts and kept, or the game would stop for a second as soon as the ship needs them. */
	UPROPERTY(Transient)
	TObjectPtr<UClass> NinjaKind;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraSystem> NinjaDrops;
	/** Foam texture of FluidNinja. Without it the own one has to do. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> NinjaLace;

	void LoadNinja();
	void StartNinja();
	void StopNinja();
	void UpdateNinja();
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
