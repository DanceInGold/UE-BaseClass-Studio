#pragma once

#include "BcsLivingShipWater.h"
#include "BcsLivingSky.h"
#include "BcsLivingWeather.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LivingMath.h"
#include "Templates/SharedPointer.h"
#include "Misc/Optional.h"
#include "Templates/SubclassOf.h"
#include "BcsLivingWorldActor.generated.h"

class SWidget;
class UBcsLivingAir;
class UBcsLivingAnimals;
class UBcsLivingBowWave;
class UBcsLivingForests;
class UBcsLivingSea;
class UBcsLivingSystem;
class UBcsLivingTowns;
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
	TWeakObjectPtr<UFunction> DeepWater;
	TWeakObjectPtr<UFunction> NoDeepWater;
	TWeakObjectPtr<UFunction> WeatherAt;
	TWeakObjectPtr<UFunction> BuildZones;
	TWeakObjectPtr<UFunction> QuayZone;
	TWeakObjectPtr<UFunction> PlaceInZone;
	TWeakObjectPtr<UFunction> ZoneName;
	TWeakObjectPtr<UFunction> ZoneArrangement;
	TWeakObjectPtr<UFunction> CoastLines;
	TWeakObjectPtr<UFunction> QuayPlaces;
};

namespace BcsLiving
{
	struct FTownWalls;
}

/** What stands of a quay and what is still to come, LivingQuays.cpp. */
struct FBcsQuay;
/** Where the harbours of a zone stand, LivingHarbours.cpp. */
struct FBcsHarbours;
/** The quays of one field of the map that were found without a zone, LivingFoundQuays.cpp. */
struct FBcsFoundShore;
struct FBcsTownOrder;

/** A build zone of the world map near the ship and what stands there. */
struct FBcsBuiltZone
{
	FName Use;
	FVector Center = FVector::ZeroVector;
	double Radius = 0.0;
	/** People in a harbour zone. Below 0: as many as fit its radius, 0: only harbours, no town and no houses. */
	double People = -1.0;
	/** The number behind the places of cranes, sheds and containers. */
	int32 Arrangement = 0;
	/** Nobody has drawn this zone, the shore of a town looks like a quay there. */
	bool bFound = false;
	/** Ordered or built. Before that the shore is still looked for. */
	bool bDone = false;
	/** Why nothing stands there, for the log. */
	FString Problem;
	TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Meshes;
	TWeakObjectPtr<UMaterialInstanceDynamic> Material;
	/** Only with the uses Quay and Dock. */
	TSharedPtr<FBcsQuay> Quay;
	/** Only with the use Harbour. */
	TSharedPtr<FBcsHarbours> Harbours;
};

/**
 * Day and night, weather, sea, forests, towns and animals around the ship. This actor is the ground all systems stand on: place, time, ship,
 * camera, coast, quality and models. The systems are components on it, see UBcsLivingSystem. Starts by itself, see UBcsLivingWorldSubsystem.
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

	// Land

	/** Towns, villages, harbours and boats with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Land")
	UBcsLivingTowns* GetTownSystem() const { return TownSystem; }

	/** Trees, bushes and grass with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Land")
	UBcsLivingForests* GetForestSystem() const { return ForestSystem; }

	/** Builds all towns and plants all forests again. */
	UFUNCTION(BlueprintCallable, Category="Living World|Land")
	void RebuildLand();

	// Zones of the world map

	/** Weather zones bring their weather, build zones get a town, a harbour, a dock, a mole or a quay. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Living World|Zones", meta=(DisplayName="Zonen der Weltkarte", ToolTip="Wetterzonen bringen ihr Wetter mit, in Bauzonen entstehen Orte, Häfen, Docks, Molen und Kaimauern. Die Zonen zeichnest du in der Weltkarte der App."))
	bool bUseZones = true;

	/** Quay walls of build zones stand this far around the ship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Living World|Zones", meta=(ClampMin="0.5", ClampMax="10", Units="km", DisplayName="Kaimauern bis", ToolTip="So weit um das Schiff stehen die Mauern der Bauzonen „Kaimauer“. Weniger ist schneller. Das Gelände dahinter ist überall ohne Strand."))
	float QuayRange = 3.f;

	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void SetUseZones(bool bUse);

	/** Straight, low shores in towns become quays with harbours by themselves. Zones of the app come first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Living World|Zones", meta=(DisplayName="Kaimauern in Städten erkennen", ToolTip="Gerade, flache Ufer in Städten werden von selbst zu Kaimauern mit Häfen, zum Beispiel Hafenbecken. Deine eigenen Bauzonen haben Vorrang."))
	bool bFindQuays = true;

	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void SetFindQuays(bool bFind);

	/** Looks for quays in towns once more. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void RebuildFoundQuays();

	/** Writes the quays and harbours that were found in towns around the ship to the log. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void LogFoundQuays() const;

	/** Builds all quay walls again, e.g. after a building kit was changed. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void RebuildQuays();

	/**
	 * Arranges cranes, sheds and containers of a harbour or dock zone anew. The same number always gives the same arrangement, below 0 the one from the app
	 * comes back. In multiplayer call it with the same number on every machine. Lasts until the level ends, the app keeps a number for good.
	 */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void SetZoneArrangement(FName Zone, int32 Arrangement);

	/** Rolls a new arrangement for a harbour or dock zone, without a name for all around the ship. Returns the number, the last one for several zones, -1 if there is none. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	int32 ShuffleZone(FName Zone);

	/** The number behind the arrangement of a zone, from here or from the app. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	int32 GetZoneArrangement(FName Zone) const;

	/** Removes everything the zones brought. If they are on, it comes back a moment later. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void ClearZones();

	/** Writes the weather and build zones around the ship to the log. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void LogZones() const;

	/** Writes where the harbours of a harbour zone stand to the log, of all zones without a name. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void LogHarbours(FName Zone) const;

#if !UE_BUILD_SHIPPING
	/** For bcs.LivingWorld.Shuffle. Number: empty rolls, app takes the one from the app. */
	void ShuffleFromConsole(FName Zone, const FString& Number);
#endif

	// Solid buildings, LivingSolids.cpp

	/** Houses, sheds, cranes, containers and moles stop the character of the player. Ships, shots and view traces pass through them as before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Living World|Zones", meta=(DisplayName="Gebäude halten die Spielfigur auf", ToolTip="Häuser, Hallen, Kräne, Container und Molen sind für die Spielfigur fest. Die Kollision entsteht nur rund um sie. Schiffe und Geschosse gehen wie bisher hindurch."))
	bool bSolidBuildings = true;

	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void SetSolidBuildings(bool bSolid);

	/** Writes how much collision stands around the character to the log. */
	UFUNCTION(BlueprintCallable, Category="Living World|Zones")
	void LogSolids() const;

	/** Component tag of the models that are solid for the character. */
	static const FName SolidTag;

	// Animals

	/** Birds, dolphins and whales with all their settings. */
	UFUNCTION(BlueprintPure, Category="Living World|Animals")
	UBcsLivingAnimals* GetAnimalSystem() const { return AnimalSystem; }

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

	/** All systems, in the order of the test panel. */
	TArray<UBcsLivingSystem*> GetSystems() const;
	const FVector& GetShipLocation() const { return ShipLocation; }
	const FVector& GetCameraLocation() const { return CameraLocation; }
	const FRotator& GetCameraRotation() const { return CameraRotation; }
	/** The ship with everything a system needs to know about it. */
	FBcsShipView GetShipView() const;
	/** 0 low to 3 very high. */
	int32 GetLivingQuality() const { return LivingQuality; }
	double GetSeaLevel() const { return SeaLevel; }
	/** Once around the earth in cm, 0 without a world system. */
	double GetWorldWidth() const { return WorldWidth; }
	/** The actor whose land everything stands on, none if the level has no world system. */
	AActor* GetWorldSystem() const { return Link.Actor.Get(); }
	bool KnowsGround() const { return Link.Actor.IsValid() && Link.Ground.IsValid(); }
	/** False with an older world system, then the bottom of the sea stays as it is. */
	bool CanDig() const { return Link.Actor.IsValid() && Link.DeepWater.IsValid() && Link.NoDeepWater.IsValid(); }
	/** Lowers the bottom of the sea of the world system in a rectangle, see its SetDeepWater. Yaw in degrees, lengths in cm. */
	void SetDeepWater(FName Source, const FVector& Location, double Yaw, double HalfLength, double HalfWidth, double Depth) const;
	void RemoveDeepWater(FName Source) const;
	/** False with an older world system. */
	bool KnowsZones() const { return Link.Actor.IsValid() && Link.WeatherAt.IsValid() && Link.BuildZones.IsValid(); }
	/** The weather zones at a place, the largest first. */
	bool ReadWeatherZones(const FVector& Location, TArray<FName>& OutZones, TArray<FName>& OutWeathers, TArray<double>& OutWeights) const;
	bool ReadBuildZones(const FVector& Location, double Range, TArray<FName>& OutZones, TArray<FName>& OutUses, TArray<FVector>& OutCenters, TArray<double>& OutRadii) const;
	/** False with an older world system, then no quays are built. */
	bool KnowsQuays() const { return KnowsZones() && Link.QuayZone.IsValid() && Link.PlaceInZone.IsValid() && Link.CoastLines.IsValid(); }
	/** False with an older world system, then only zones of the app get quays. */
	bool CanFindQuays() const { return KnowsQuays() && Link.QuayPlaces.IsValid(); }
	/** No beach in this zone, flat ground at Top above the sea. 0: again as the map says. */
	bool SetQuayZone(FName Zone, double Top) const;
	/** The same for areas without a zone, four corners each. Top 0 ends it. */
	bool SetQuayPlaces(FName Source, const TArray<FVector>& Corners, double Top) const;
	bool IsPlaceInZone(FName Zone, const FVector& Location) const;
	FString GetZoneName(FName Zone) const;
	/** The shore in the finest map tile at a place, two points per piece with the land on the left. False while the map loads. OutSize 0: the world system does not know it. */
	bool ReadCoastLines(const FVector& Location, TArray<FVector>& OutPoints, FVector& OutCorner, double& OutSize) const;
	/** The walls of quay zones around a place, up to about 600 m away. False while the map there loads. */
	bool ReadQuayWalls(const FVector& Location, BcsLiving::FTownWalls& Out) const;
	/** How deep the ship reaches into the water in cm, calmed in waves. 0 without a ship. */
	double GetShipDraft() const { return ShipDraft; }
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
	bool ToLatLon(const FVector& Location, double& OutLatitude, double& OutLongitude) const;
	bool ToWorld(double Latitude, double Longitude, FVector& OutLocation) const;
	/** The same place on the side of the world where the ship is. */
	FVector ToNearest(const FVector& Location) const;
	bool FindCoast(FVector& OutLocation) const;
	/** Where the materials count from: near the camera, on a grid that floats hold exactly. */
	FVector GetMaterialOrigin() const;
	static void SetMaterialOrigin(UMaterialInstanceDynamic& Material, const FVector& Origin);
	UStaticMesh* LoadMesh(const FString& Name);
	UMaterialInterface* LoadMaterial(const FString& Name);
	UMaterialInstanceDynamic* MakeMaterial(const FString& Name);
	/** bSolid: a thing with light and shadow of its own, not a helper that follows the camera. On: the actor that gets it, this one if none is named. */
	UStaticMeshComponent* AddMesh(const FString& MeshName, UMaterialInterface* Material, bool bSolid = false, AActor* On = nullptr, UStaticMesh* OwnMesh = nullptr);
	/** Many copies of one model, still to be registered. OwnMesh: stands there instead of the model and keeps its own materials. */
	UInstancedStaticMeshComponent* AddInstances(const FString& MeshName, UMaterialInterface* Material, const FVector& Location, const TArray<FTransform>& Transforms, const TArray<float>* Data, int32 DataCount, AActor* On = nullptr, UStaticMesh* OwnMesh = nullptr);
	/** Wind, wetness, snow, night and sun for the material of something that stands on land. */
	void DrawWeatherOn(UMaterialInstanceDynamic& Material) const;

private:
	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingSea> Sea;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingShipWater> ShipWater;

	UPROPERTY(VisibleAnywhere, Category="Living World")
	TObjectPtr<UBcsLivingBowWave> BowWave;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Sky"))
	TObjectPtr<UBcsLivingSky> SkySystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Weather"))
	TObjectPtr<UBcsLivingWeather> WeatherSystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Air"))
	TObjectPtr<UBcsLivingAir> AirSystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Towns"))
	TObjectPtr<UBcsLivingTowns> TownSystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Forests"))
	TObjectPtr<UBcsLivingForests> ForestSystem;

	UPROPERTY(VisibleAnywhere, Category="Living World", meta=(DisplayName="Animals"))
	TObjectPtr<UBcsLivingAnimals> AnimalSystem;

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
	UPROPERTY()
	double ForestRadius_DEPRECATED = 1000000.0;
	UPROPERTY()
	double TownRadius_DEPRECATED = 900000.0;
	UPROPERTY()
	double PlantDensity_DEPRECATED = 1.0;
	UPROPERTY()
	bool bAnimalsVisit_DEPRECATED = true;
	UPROPERTY()
	TSubclassOf<AActor> SplashEffect_DEPRECATED;
	UPROPERTY()
	float SplashEffectLifeSpan_DEPRECATED = 6.f;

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
	double ShipDraft = 0.0;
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
	AActor* AskForShip() const;
	/** The ship below the player, if the world system names none. */
	AActor* FindVessel(APawn* Pawn) const;

	// Zones of the world map, LivingZones.cpp
	TMap<FName, FBcsBuiltZone> BuiltZones;
	/** Names under which the weather system knows the zones. */
	TArray<FName> WeatherZones;
	double NextZones = 0.0;
	/** Set at runtime, instead of the numbers from the app. */
	TMap<FName, int32> Arrangements;
	static bool IsArranged(FName Use);
	void UpdateZones();
	void UpdateWeatherZones();
	void UpdateBuildZones();
	void FillBuildZone(FName Zone, FBcsBuiltZone& Built);
	void ClearBuildZone(FName Zone);
	/** A place at the shore inside the zone, as near to its middle as possible, and the way out to sea. */
	bool FindZoneShore(const FBcsBuiltZone& Zone, FVector& OutShore, FVector& OutToSea) const;
	void BuildMole(FName Zone, FBcsBuiltZone& Built, const FVector& Shore, const FVector& ToSea);

	FBcsTownOrder MakeTownOrder(FName Zone, const FBcsBuiltZone& Built) const;

	// Several harbours in one zone, LivingHarbours.cpp
	void UpdateHarbours();
	void StepHarbours(FName Zone, FBcsBuiltZone& Built);
	/** Starts looking for places. False: still on it. */
	static bool FindHarbours(FBcsBuiltZone& Built);
	static bool AreHarboursLookedFor(const FBcsBuiltZone& Built);
	/** At least one place is known. */
	static bool HasHarbours(const FBcsBuiltZone& Built);
	/** First: the order for the first harbour with the houses. Places can be ordered again with another arrangement. */
	void OrderHarbours(FName Zone, const FBcsBuiltZone& Built, const FBcsTownOrder& First, bool bKeepFree);
	/** All but the first one, ClearBuildZone takes that away. */
	void ClearHarbours(FName Zone, const FBcsBuiltZone& Built);
	FString DescribeHarbours(const FBcsBuiltZone& Built) const;

	// Quays in towns that nobody has drawn, LivingFoundQuays.cpp
	TMap<FIntPoint, TSharedPtr<FBcsFoundShore>> FoundShores;
	/** The same by the names of the zones they become. */
	TMap<FName, TSharedPtr<FBcsFoundShore>> FoundZones;
	/** Towns that only the list of towns at the water knows, ordered because they have a quay. */
	TSet<FName> FoundTowns;
	/** Places of quays that came or went, the towns there are planned again once the search rests. */
	TArray<FVector> FoundChanges;
	double NextFound = 0.0;
	void UpdateFoundQuays();
	void CollectFoundShores();
	/** Reads and judges one field. True: done. */
	bool StepFoundShore(FBcsFoundShore& Shore, double Until);
	void CutFoundShore(FBcsFoundShore& Shore);
	void UpdateFoundTowns();
	void ClearFoundQuays();
	uint32 HashZonesAt(const FVector& Location) const;
	void AddFoundZones(TArray<FName>& Zones, TArray<FName>& Uses, TArray<FVector>& Centers, TArray<double>& Radii) const;
	/** Whether the place belongs to a zone that was found. Empty: it is not one of them. */
	TOptional<bool> IsPlaceInFound(FName Zone, const FVector& Location) const;
	/** Whether one of the found walls runs here, no matter of which field. */
	bool IsPlaceOnFoundQuay(const FVector& Location) const;
	bool IsInFoundField(FName Zone, const FVector& Location) const;
	/** The towns leave room for the walls, once all of them stand. */
	void RenewFoundTowns();
	bool SetFoundQuay(FName Zone, double Top) const;
	FString GetFoundName(FName Zone) const;

	// Quay walls along the shore of a zone, LivingQuays.cpp
	double NextQuays = 0.0;
	void UpdateQuays();
	void StartQuay(FName Zone, FBcsBuiltZone& Built);
	void UpdateQuay(FName Zone, FBcsBuiltZone& Built);
	void ClearQuay(FName Zone, FBcsBuiltZone& Built);
	/** Builds a dock again in the next steps. The ground and the way out to sea stay. */
	void RenewDock(FBcsBuiltZone& Built);
	FString DescribeQuay(const FBcsBuiltZone& Built) const;
	/** A quay zone that lies on the same shore as this dock. The dock goes on in its style. */
	const FBcsBuiltZone* FindQuayOf(FName Zone, const FBcsBuiltZone& Dock) const;
	/** So far a zone reaches from its middle at most, in cm. Long and narrow ones reach farther than a circle of the same size. */
	static double ReachOf(const FBcsBuiltZone& Zone) { return Zone.Radius * (Zone.bFound ? 2.5 : 6.0); }
	/** Might two zones touch? Long and narrow ones reach farther than a circle of the same size. */
	static bool AreZonesNear(const FBcsBuiltZone& A, const FBcsBuiltZone& B);
	bool FindDockBerth(const FVector& Near, double Heading, double Range, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const;

	// Solid buildings, LivingSolids.cpp
	/** The triangles of one model, empty if the game cannot read them. Then its bounding box takes their place. */
	struct FSolidShape
	{
		TArray<FVector> Points;
		TArray<int32> Triangles;
	};
	TMap<TWeakObjectPtr<UStaticMesh>, TSharedPtr<FSolidShape>> SolidShapes;
	/** The collision around the character and the one before, which stays until the new one has been prepared in the background. */
	TWeakObjectPtr<UProceduralMeshComponent> Solid;
	TWeakObjectPtr<UProceduralMeshComponent> OldSolid;
	FVector SolidCenter = FVector::ZeroVector;
	uint32 SolidState = 0;
	double NextSolids = 0.0;
	int32 SolidTriangles = 0;
	int32 SolidBoxes = 0;
	void UpdateSolids();
	void ClearSolids();
	const FSolidShape& FindSolidShape(UStaticMesh& Mesh);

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
