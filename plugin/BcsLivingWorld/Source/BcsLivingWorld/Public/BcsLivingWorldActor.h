#pragma once

#include "Async/Future.h"
#include "BcsLivingShipWater.h"
#include "BcsLivingSky.h"
#include "BcsLivingWeather.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/SharedPointer.h"
#include "TownPlanner.h"
#include "UObject/ObjectKey.h"
#include "BcsLivingWorldActor.generated.h"

class SWidget;
class UBcsLivingAir;
class UBcsLivingSea;
class UBcsLivingSystem;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FStreamableHandle;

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
 * camera, coast, quality and models. The systems are components on it, see UBcsLivingSystem. Land and animals are still parts of this class with a .cpp of
 * their own. Starts by itself, see UBcsLivingWorldSubsystem.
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

	/** Clock, sun, moon and stars with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Time")
	UBcsLivingSky* GetSkySystem() const { return SkySystem; }

	// The most used functions of the systems, also here

	UFUNCTION(BlueprintCallable, Category="Living World|Time")
	void SetHour(double Hour) { SkySystem->SetHour(Hour); }

	UFUNCTION(BlueprintPure, Category="Living World|Time")
	double GetHour() const { return SkySystem->GetHour(); }

	/** Height of the sun above the horizon in degrees. */
	UFUNCTION(BlueprintPure, Category="Living World|Time")
	double GetSunHeight() const { return SkySystem->GetSunHeight(); }

	/** Where it is used without a world system. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time")
	double DefaultLatitude = 53.9;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Time")
	double DefaultLongitude = 8.7;

	// Weather

	/** Kind and strength of the weather with all its settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Weather")
	UBcsLivingWeather* GetWeatherSystem() const { return WeatherSystem; }

	/** Clouds, fog, rain, lightning and color of the picture with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Weather")
	UBcsLivingAir* GetAirSystem() const { return AirSystem; }

	UFUNCTION(BlueprintCallable, Category="Living World|Weather")
	void SetWeather(EBcsLivingWeather NewWeather) { WeatherSystem->SetWeather(NewWeather); }

	UFUNCTION(BlueprintPure, Category="Living World|Weather")
	EBcsLivingWeather GetWeatherMode() const { return WeatherSystem->GetWeatherMode(); }

	UFUNCTION(BlueprintPure, Category="Living World|Weather")
	FBcsLivingWeatherState GetWeatherState() const { return WeatherSystem->GetWeatherState(); }

	/** Lightning with thunder-light near the ship. */
	UFUNCTION(BlueprintCallable, Category="Living World|Weather")
	void Strike();

	// Sea

	/** Waves, white caps and the surface of the sea with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Sea")
	UBcsLivingSea* GetSea() const { return Sea; }

	/** Waves, foam and current of the own ship with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Ship Water")
	UBcsLivingShipWater* GetShipWater() const { return ShipWater; }

	/** Height of the drawn sea at a place in cm, without the horizontal shift of the crests. */
	UFUNCTION(BlueprintPure, Category="Living World|Sea")
	double GetSeaHeight(FVector Location) const;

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
	const FRotator& GetCameraRotation() const { return CameraRotation; }
	/** The ship with everything a system needs to know about it. */
	FBcsShipView GetShipView() const;
	/** 0 low to 3 very high. */
	int32 GetLivingQuality() const { return LivingQuality; }
	double GetSeaLevel() const { return SeaLevel; }
	double GetShipLatitude() const { return ShipLatitude; }
	double GetShipLongitude() const { return ShipLongitude; }
	double GetUnixTime() const { return SkySystem->GetUnixTime(); }
	BcsLiving::EBiome GetBiome() const { return Biome; }
	const BcsLiving::FWeather& GetWeather() const { return WeatherSystem->GetNow(); }
	const BcsLiving::FSky& GetSky() const { return SkySystem->GetSky(); }
	/** Direction to the light that glitters on the water: the sun, at night the moon. */
	FVector GetWaterLight() const { return SkySystem->GetWaterLight(); }
	bool IsLand(const FVector& Location) const;
	/** Height above the sea in cm and distance to the shore in cm. */
	bool ReadGround(const FVector& Location, double& OutHeight, double& OutShore) const;
	/** Where the materials count from: near the camera, on a grid that floats hold exactly. */
	FVector GetMaterialOrigin() const;
	static void SetMaterialOrigin(UMaterialInstanceDynamic& Material, const FVector& Origin);
	UStaticMesh* LoadMesh(const FString& Name);
	UMaterialInterface* LoadMaterial(const FString& Name);
	UMaterialInstanceDynamic* MakeMaterial(const FString& Name);
	/** bSolid: a thing with light and shadow of its own, not a helper that follows the camera. On: the actor that gets it, this one if none is named. */
	UStaticMeshComponent* AddMesh(const FString& MeshName, UMaterialInterface* Material, bool bSolid = false, AActor* On = nullptr);

private:
	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingSea> Sea;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingShipWater> ShipWater;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Sky"))
	TObjectPtr<UBcsLivingSky> SkySystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Weather"))
	TObjectPtr<UBcsLivingWeather> WeatherSystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Air"))
	TObjectPtr<UBcsLivingAir> AirSystem;

	// Where the values were before the systems became components of their own. Levels and blueprints from then still have them, PostLoad hands them on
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
	UPROPERTY()
	double TimeSpeed_DEPRECATED = 40.0;
	UPROPERTY()
	double StartHour_DEPRECATED = 9.5;
	UPROPERTY()
	int32 StartDay_DEPRECATED = 0;
	UPROPERTY()
	double WeatherBlendTime_DEPRECATED = 7.0;
	UPROPERTY()
	float GradingStrength_DEPRECATED = 1.f;
	UPROPERTY()
	float SeaMist_DEPRECATED = 1.f;
	UPROPERTY()
	float NinjaRainAmount_DEPRECATED = 1.f;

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
