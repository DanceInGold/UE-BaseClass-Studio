#include "BcsLivingWorldActor.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "BcsLivingAir.h"
#include "BcsLivingAnimals.h"
#include "BcsLivingBowWave.h"
#include "BcsLivingForests.h"
#include "BcsLivingSea.h"
#include "BcsLivingShipWater.h"
#include "BcsLivingTowns.h"
#include "BcsLivingWorldLog.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InputComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/LargeWorldRenderPosition.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

namespace BcsLivingLink
{
	// Parameters of the functions of the world system, in the order in which they are declared there
	struct FToLatLon
	{
		FVector Location = FVector::ZeroVector;
		double Latitude = 0.0;
		double Longitude = 0.0;
	};
	struct FToWorld
	{
		double Latitude = 0.0;
		double Longitude = 0.0;
		FVector ReturnValue = FVector::ZeroVector;
	};
	struct FNearest
	{
		FVector Location = FVector::ZeroVector;
		FVector ReturnValue = FVector::ZeroVector;
	};
	struct FGroundInfo
	{
		FVector Location = FVector::ZeroVector;
		FVector Normal = FVector::ZeroVector;
		float Slope = 0.f;
		float ShoreDistance = 0.f;
		float CliffShare = 0.f;
	};
	struct FGround
	{
		FVector Location = FVector::ZeroVector;
		FGroundInfo OutGround;
		bool bReturnValue = false;
	};
	struct FLand
	{
		FVector Location = FVector::ZeroVector;
		bool bReturnValue = false;
	};
	struct FShip
	{
		AActor* ReturnValue = nullptr;
	};
	struct FMove
	{
		double Latitude = 0.0;
		double Longitude = 0.0;
		bool bReturnValue = false;
	};
	struct FCoast
	{
		FVector OutLocation = FVector::ZeroVector;
		bool bReturnValue = false;
	};
	struct FDeepWater
	{
		FName Source;
		FVector Location = FVector::ZeroVector;
		double Yaw = 0.0;
		double HalfLength = 0.0;
		double HalfWidth = 0.0;
		double Depth = 0.0;
	};
	struct FNoDeepWater
	{
		FName Source;
	};
	struct FWeatherAt
	{
		FVector Location = FVector::ZeroVector;
		TArray<FName> OutZones;
		TArray<FName> OutWeathers;
		TArray<double> OutWeights;
	};
	struct FBuildZones
	{
		FVector Location = FVector::ZeroVector;
		double Range = 0.0;
		TArray<FName> OutZones;
		TArray<FName> OutUses;
		TArray<FVector> OutCenters;
		TArray<double> OutRadii;
	};

	struct FQuayZone
	{
		FName ZoneId;
		double Top = 0.0;
		bool bReturnValue = false;
	};
	struct FPlaceInZone
	{
		FName ZoneId;
		FVector Location = FVector::ZeroVector;
		bool bReturnValue = false;
	};
	struct FZoneName
	{
		FName ZoneId;
		FString ReturnValue;
	};
	struct FZoneArrangement
	{
		FName ZoneId;
		int32 ReturnValue = 0;
	};
	struct FCoastLines
	{
		FVector Location = FVector::ZeroVector;
		TArray<FVector> OutPoints;
		FVector OutCorner = FVector::ZeroVector;
		double OutSize = 0.0;
		bool bReturnValue = false;
	};

	struct FQuayPlaces
	{
		FName Source;
		TArray<FVector> Corners;
		double Top = 0.0;
		bool bReturnValue = false;
	};

	/** The function with this name, if its parameters look as expected. */
	template <typename ParametersType>
	UFunction* FindMatching(const AActor* Actor, const TCHAR* Name)
	{
		UFunction* Function = Actor ? Actor->FindFunction(FName(Name)) : nullptr;
		if (!Function)
		{
			return nullptr;
		}
		const int32 Size = static_cast<int32>(sizeof(ParametersType));
		if (Function->ParmsSize > Size || Function->ParmsSize + 8 <= Size)
		{
			UE_LOG(LogBcsLivingWorld, Warning, TEXT("%s of %s has other parameters than expected (%d instead of %d bytes) and is not used."), Name, *GetNameSafe(Actor), static_cast<int32>(Function->ParmsSize), Size);
			return nullptr;
		}
		return Function;
	}

	template <typename ParametersType>
	bool Call(const FBcsWorldLink& Link, const TWeakObjectPtr<UFunction>& Function, ParametersType& Parameters)
	{
		AActor* Actor = Link.Actor.Get();
		UFunction* Target = Function.Get();
		if (!Actor || !Target)
		{
			return false;
		}
		Actor->ProcessEvent(Target, &Parameters);
		return true;
	}
}

ABcsLivingWorldActor::ABcsLivingWorldActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// After ship and world system have moved
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
#if WITH_EDITORONLY_DATA
	// World Partition keeps it loaded everywhere
	bIsSpatiallyLoaded = false;
#endif
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	SceneRoot->SetMobility(EComponentMobility::Movable);
	Sea = CreateDefaultSubobject<UBcsLivingSea>(TEXT("Sea"));
	ShipWater = CreateDefaultSubobject<UBcsLivingShipWater>(TEXT("ShipWater"));
	BowWave = CreateDefaultSubobject<UBcsLivingBowWave>(TEXT("BowWave"));
	SkySystem = CreateDefaultSubobject<UBcsLivingSky>(TEXT("Sky"));
	WeatherSystem = CreateDefaultSubobject<UBcsLivingWeather>(TEXT("Weather"));
	AirSystem = CreateDefaultSubobject<UBcsLivingAir>(TEXT("Air"));
	TownSystem = CreateDefaultSubobject<UBcsLivingTowns>(TEXT("Towns"));
	ForestSystem = CreateDefaultSubobject<UBcsLivingForests>(TEXT("Forests"));
	AnimalSystem = CreateDefaultSubobject<UBcsLivingAnimals>(TEXT("Animals"));
}

bool ABcsLivingWorldActor::IsWorldSystem(const AActor* Actor)
{
	return Actor && Actor->FindFunction(FName(TEXT("WorldToLatLon"))) && Actor->FindFunction(FName(TEXT("GetGroundAt")));
}

bool ABcsLivingWorldActor::IsOcean(const AActor* Actor)
{
	for (const UClass* Class = Actor ? Actor->GetClass() : nullptr; Class; Class = Class->GetSuperClass())
	{
		if (Class->GetFName() == FName(TEXT("WaterBodyOcean")))
		{
			return true;
		}
	}
	return false;
}

TArray<UBcsLivingSystem*> ABcsLivingWorldActor::GetSystems() const
{
	return { SkySystem.Get(), WeatherSystem.Get(), AirSystem.Get(), Sea.Get(), ShipWater.Get(), BowWave.Get(), TownSystem.Get(), ForestSystem.Get(), AnimalSystem.Get() };
}

FBcsShipView ABcsLivingWorldActor::GetShipView() const
{
	FBcsShipView View;
	View.Ship = Ship;
	View.Location = ShipLocation;
	View.Velocity = ShipVelocity;
	View.HalfLength = ShipHalfLength;
	View.HalfWidth = ShipHalfWidth;
	return View;
}

FVector ABcsLivingWorldActor::GetMaterialOrigin() const
{
	constexpr double MaterialGrid = 102400.0;
	return FVector(
		FMath::FloorToDouble(CameraLocation.X / MaterialGrid) * MaterialGrid,
		FMath::FloorToDouble(CameraLocation.Y / MaterialGrid) * MaterialGrid,
		SeaLevel);
}

void ABcsLivingWorldActor::SetMaterialOrigin(UMaterialInstanceDynamic& Material, const FVector& Origin)
{
	// In the tiles of the engine, a plain vector would be off by a meter far away from the origin
	const double Size = FLargeWorldRenderScalar::GetTileSize();
	const FVector Tile(FMath::RoundToDouble(Origin.X / Size), FMath::RoundToDouble(Origin.Y / Size), 0.0);
	Material.SetVectorParameterValue(TEXT("OriginTile"), FLinearColor(Tile));
	Material.SetVectorParameterValue(TEXT("OriginRest"), FLinearColor(Origin - Tile * Size));
	Material.SetDoubleVectorParameterValue(TEXT("Origin"), FVector4(Origin.X, Origin.Y, Origin.Z, 0.0));
}

double ABcsLivingWorldActor::GetSeaHeight(FVector Location) const
{
	return Sea->GetSeaHeight(Location);
}

ABcsLivingWorldActor* ABcsLivingWorldActor::Find(const UWorld* World)
{
	if (World)
	{
		for (TActorIterator<ABcsLivingWorldActor> It(const_cast<UWorld*>(World)); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

void ABcsLivingWorldActor::PostLoad()
{
	Super::PostLoad();
	const ABcsLivingWorldActor* Fresh = GetDefault<ABcsLivingWorldActor>();
	if (!Sea || !ShipWater || !SkySystem || !WeatherSystem || !AirSystem || !TownSystem || !ForestSystem || !AnimalSystem || this == Fresh)
	{
		return;
	}
	for (UBcsLivingSystem* System : GetSystems())
	{
		System->ConditionalPostLoad();
	}
	// Only what somebody has changed. Afterwards the old place is empty, so the next loading does not overwrite newer values
	bool bMoved = false;
	const auto Move = [&bMoved](auto& Old, const auto& Usual, auto& New)
	{
		if (Old != Usual)
		{
			New = Old;
			Old = Usual;
			bMoved = true;
		}
	};
	const auto MoveKm = [&bMoved](double& Old, double Usual, double& New)
	{
		if (Old != Usual)
		{
			New = Old / 100000.0;
			Old = Usual;
			bMoved = true;
		}
	};
	Move(bReplaceOcean_DEPRECATED, Fresh->bReplaceOcean_DEPRECATED, Sea->bSystemOn);
	Move(WaveScale_DEPRECATED, Fresh->WaveScale_DEPRECATED, Sea->WaveScale);
	Move(FoamAmount_DEPRECATED, Fresh->FoamAmount_DEPRECATED, Sea->FoamAmount);
	Move(WakeStrength_DEPRECATED, Fresh->WakeStrength_DEPRECATED, ShipWater->WakeStrength);
	Move(WakeDepth_DEPRECATED, Fresh->WakeDepth_DEPRECATED, ShipWater->WakeDepth);
	Move(ShipFoam_DEPRECATED, Fresh->ShipFoam_DEPRECATED, ShipWater->ShipFoam);
	Move(TrailFoam_DEPRECATED, Fresh->TrailFoam_DEPRECATED, ShipWater->TrailFoam);
	Move(TrailTime_DEPRECATED, Fresh->TrailTime_DEPRECATED, ShipWater->TrailTime);
	Move(FoamTearing_DEPRECATED, Fresh->FoamTearing_DEPRECATED, ShipWater->FoamTearing);
	Move(bUseFluidNinja_DEPRECATED, Fresh->bUseFluidNinja_DEPRECATED, ShipWater->bUseFluidNinja);
	Move(SimulationStrength_DEPRECATED, Fresh->SimulationStrength_DEPRECATED, ShipWater->SimulationStrength);
	Move(SimulationSize_DEPRECATED, Fresh->SimulationSize_DEPRECATED, ShipWater->SimulationSize);
	Move(SimulationResolution_DEPRECATED, Fresh->SimulationResolution_DEPRECATED, ShipWater->SimulationResolution);
	Move(TimeSpeed_DEPRECATED, Fresh->TimeSpeed_DEPRECATED, SkySystem->TimeSpeed);
	Move(StartHour_DEPRECATED, Fresh->StartHour_DEPRECATED, SkySystem->StartHour);
	Move(StartDay_DEPRECATED, Fresh->StartDay_DEPRECATED, SkySystem->StartDay);
	Move(WeatherBlendTime_DEPRECATED, Fresh->WeatherBlendTime_DEPRECATED, WeatherSystem->WeatherBlendTime);
	Move(GradingStrength_DEPRECATED, Fresh->GradingStrength_DEPRECATED, AirSystem->GradingStrength);
	Move(SeaMist_DEPRECATED, Fresh->SeaMist_DEPRECATED, AirSystem->SeaMist);
	Move(NinjaRainAmount_DEPRECATED, Fresh->NinjaRainAmount_DEPRECATED, AirSystem->NinjaRainAmount);
	MoveKm(ForestRadius_DEPRECATED, Fresh->ForestRadius_DEPRECATED, ForestSystem->ForestRange);
	MoveKm(TownRadius_DEPRECATED, Fresh->TownRadius_DEPRECATED, TownSystem->TownRange);
	Move(PlantDensity_DEPRECATED, Fresh->PlantDensity_DEPRECATED, ForestSystem->PlantDensity);
	Move(bAnimalsVisit_DEPRECATED, Fresh->bAnimalsVisit_DEPRECATED, AnimalSystem->bAnimalsVisit);
	Move(SplashEffect_DEPRECATED, Fresh->SplashEffect_DEPRECATED, AnimalSystem->SplashEffect.EffectActor);
	Move(SplashEffectLifeSpan_DEPRECATED, Fresh->SplashEffectLifeSpan_DEPRECATED, AnimalSystem->SplashEffect.EffectActorLifeSpan);
	if (bMoved)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("%s: values of older versions now stand at the components of the systems (Sky, Weather, Air, Sea, ShipWater, Towns, Forests, Animals). Save the level or blueprint once to keep them there."), *GetName());
	}
}

void ABcsLivingWorldActor::BeginPlay()
{
	Super::BeginPlay();
	SetActorTransform(FTransform::Identity);
	FindWorldSystem();
	UpdateView(0.f);
	if (!LoadMaterial(TEXT("M_LW_Foliage")))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("Models and materials are missing. Restart the editor or use Tools > Lebendige Welt neu aufbauen."));
	}
	UseRenderSettings(true);
	SkySystem->StartSky();
	WeatherSystem->StartWeather();
	AirSystem->StartAir();
	Sea->StartSea();
	TownSystem->StartTowns();
	ForestSystem->StartForests();
	AnimalSystem->StartAnimals();
	ShipWater->StartShipWater();
	PreloadModels();
	LogLivingWorld();
}

void ABcsLivingWorldActor::BindMenuKey()
{
#if !UE_BUILD_SHIPPING
	// Late, because the player may not be there yet when the level starts
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (bMenuKeyBound || !Player)
	{
		return;
	}
	bMenuKeyBound = true;
	EnableInput(Player);
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &ABcsLivingWorldActor::ToggleMenu).bConsumeInput = false;
	}
#endif
}

void ABcsLivingWorldActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Menu.IsValid())
	{
		ToggleMenu();
	}
	ModelsLoading.Reset();
	UseRenderSettings(false);
	BowWave->StopBowWave();
	ShipWater->StopShipWater();
	AirSystem->StopAir();
	Sea->StopSea();
	ClearZones();
	ClearSolids();
	TownSystem->ClearTowns();
	ForestSystem->ClearForests();
	AnimalSystem->ClearAnimals();
	Super::EndPlay(EndPlayReason);
}

void ABcsLivingWorldActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Link.Actor.IsValid() && GetWorld()->GetTimeSeconds() > NextLinkSearch)
	{
		NextLinkSearch = GetWorld()->GetTimeSeconds() + 2.0;
		FindWorldSystem();
	}
	UpdateView(DeltaSeconds);
	BindMenuKey();
	if (!bLivingEnabled)
	{
		return;
	}
#if UE_BUILD_SHIPPING
	const auto Part = [](const TCHAR*, auto&& Work) { Work(); };
#else
	int32 Index = 0;
	const auto Part = [this, &Index](const TCHAR* Name, auto&& Work)
	{
		const double Start = FPlatformTime::Seconds();
		Work();
		const double Time = FPlatformTime::Seconds() - Start;
		if (!Costs.IsValidIndex(Index))
		{
			Costs.Add(FPartCost());
		}
		FPartCost& Cost = Costs[Index++];
		Cost.Name = Name;
		Cost.Sum += Time;
		Cost.Most = FMath::Max(Cost.Most, Time);
	};
	++CostFrames;
#endif
	const bool bSky = SkySystem->IsSystemOn();
	Part(TEXT("Time"), [&]() { SkySystem->UpdateTime(DeltaSeconds); });
	Part(TEXT("Zones"), [&]() { UpdateZones(); });
	Part(TEXT("Weather"), [&]() { WeatherSystem->UpdateWeather(DeltaSeconds); });
	Part(TEXT("Lights"), [&]()
	{
		if (bSky)
		{
			SkySystem->UpdateLights();
			SkySystem->UpdatePlanet();
		}
	});
	UpdateReflection();
	const bool bAir = AirSystem->IsSystemOn();
	Part(TEXT("Air"), [&]() { if (bAir) { AirSystem->UpdateAir(DeltaSeconds); } });
	Part(TEXT("Hull"), [&]() { ShipWater->LookAtShip(); ShipWater->UpdateHull(); });
	Part(TEXT("Sea"), [&]()
	{
		Sea->UpdateSea(DeltaSeconds);
		ShipWater->DrawHullInSea();
	});
	const bool bShipWater = ShipWater->IsSystemOn();
	Part(TEXT("Wake"), [&]() { if (bShipWater) { ShipWater->UpdateWake(DeltaSeconds); } });
	Part(TEXT("Ninja"), [&]() { if (bShipWater) { ShipWater->UpdateNinja(); } });
	Part(TEXT("ShipFoam"), [&]() { if (bShipWater) { ShipWater->UpdateShipFoam(DeltaSeconds); } });
	Part(TEXT("BowWave"), [&]() { BowWave->UpdateBowWave(DeltaSeconds); });
	if (UMaterialInstanceDynamic* Mist = AirSystem->GetMistMaterial())
	{
		// The same water moves the mist above it
		ShipWater->DrawFlow(*Mist);
	}
	const bool bForests = ForestSystem->IsSystemOn();
	const bool bTowns = TownSystem->IsSystemOn();
	const bool bAnimals = AnimalSystem->IsSystemOn();
	Part(TEXT("Forests"), [&]() { if (bForests) { ForestSystem->UpdateForests(); ForestSystem->UpdateSeason(); } });
	Part(TEXT("Towns"), [&]() { if (bTowns) { TownSystem->UpdateTowns(); TownSystem->UpdateLights(); } });
	Part(TEXT("Boats"), [&]() { if (bTowns) { TownSystem->UpdateBoats(DeltaSeconds); } });
	Part(TEXT("Animals"), [&]() { if (bAnimals) { AnimalSystem->UpdateAnimals(DeltaSeconds); } });
	Part(TEXT("Solids"), [&]() { UpdateSolids(); });
	DrawLivingDebug();
	SkySystem->DrawSkyDebug();
	WeatherSystem->DrawWeatherDebug();
	AirSystem->DrawAirDebug();
	Sea->DrawSeaDebug();
	ShipWater->DrawShipWaterDebug();
	BowWave->DrawBowWaveDebug();
	TownSystem->DrawTownsDebug();
	ForestSystem->DrawForestsDebug();
	AnimalSystem->DrawAnimalsDebug();
	UpdateShots();
}

void ABcsLivingWorldActor::FindWorldSystem()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsWorldSystem(Actor))
		{
			continue;
		}
		Link.Actor = Actor;
		Link.ToLatLon = BcsLivingLink::FindMatching<BcsLivingLink::FToLatLon>(Actor, TEXT("WorldToLatLon"));
		Link.ToWorld = BcsLivingLink::FindMatching<BcsLivingLink::FToWorld>(Actor, TEXT("LatLonToWorld"));
		Link.Nearest = BcsLivingLink::FindMatching<BcsLivingLink::FNearest>(Actor, TEXT("GetNearestLocation"));
		Link.Ground = BcsLivingLink::FindMatching<BcsLivingLink::FGround>(Actor, TEXT("GetGroundAt"));
		Link.Land = BcsLivingLink::FindMatching<BcsLivingLink::FLand>(Actor, TEXT("IsLandAt"));
		Link.Ship = BcsLivingLink::FindMatching<BcsLivingLink::FShip>(Actor, TEXT("GetShip"));
		Link.Move = BcsLivingLink::FindMatching<BcsLivingLink::FMove>(Actor, TEXT("MoveShipTo"));
		Link.Coast = BcsLivingLink::FindMatching<BcsLivingLink::FCoast>(Actor, TEXT("FindNearestCoast"));
		Link.DeepWater = BcsLivingLink::FindMatching<BcsLivingLink::FDeepWater>(Actor, TEXT("SetDeepWater"));
		Link.NoDeepWater = BcsLivingLink::FindMatching<BcsLivingLink::FNoDeepWater>(Actor, TEXT("RemoveDeepWater"));
		Link.WeatherAt = BcsLivingLink::FindMatching<BcsLivingLink::FWeatherAt>(Actor, TEXT("GetWeatherAt"));
		Link.BuildZones = BcsLivingLink::FindMatching<BcsLivingLink::FBuildZones>(Actor, TEXT("GetBuildZones"));
		Link.QuayZone = BcsLivingLink::FindMatching<BcsLivingLink::FQuayZone>(Actor, TEXT("SetQuayZone"));
		Link.PlaceInZone = BcsLivingLink::FindMatching<BcsLivingLink::FPlaceInZone>(Actor, TEXT("IsPlaceInZone"));
		Link.ZoneName = BcsLivingLink::FindMatching<BcsLivingLink::FZoneName>(Actor, TEXT("GetZoneName"));
		Link.ZoneArrangement = BcsLivingLink::FindMatching<BcsLivingLink::FZoneArrangement>(Actor, TEXT("GetZoneArrangement"));
		Link.CoastLines = BcsLivingLink::FindMatching<BcsLivingLink::FCoastLines>(Actor, TEXT("GetCoastLines"));
		Link.QuayPlaces = BcsLivingLink::FindMatching<BcsLivingLink::FQuayPlaces>(Actor, TEXT("SetQuayPlaces"));
		if (const FDoubleProperty* Level = FindFProperty<FDoubleProperty>(Actor->GetClass(), TEXT("SeaLevel")))
		{
			SeaLevel = Level->GetPropertyValue_InContainer(Actor);
		}
		else if (const FFloatProperty* LevelFloat = FindFProperty<FFloatProperty>(Actor->GetClass(), TEXT("SeaLevel")))
		{
			SeaLevel = LevelFloat->GetPropertyValue_InContainer(Actor);
		}
		FVector East = FVector::ZeroVector;
		FVector West = FVector::ZeroVector;
		if (ToWorld(0.0, 90.0, East) && ToWorld(0.0, -90.0, West))
		{
			WorldWidth = (East.Y - West.Y) * 2.0;
		}
		return;
	}
	// Without a world system the level is one place, the sea lies where the water body is
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (IsOcean(*It))
		{
			SeaLevel = It->GetActorLocation().Z;
			return;
		}
	}
}

AActor* ABcsLivingWorldActor::FindVessel(APawn* Pawn) const
{
	// On foot the ship is what the player stands on or is attached to, up to the actor that carries everything
	const auto Carrier = [](AActor* Actor) -> AActor*
	{
		while (Actor && Actor->GetAttachParentActor())
		{
			Actor = Actor->GetAttachParentActor();
		}
		const USceneComponent* Root = Actor ? Actor->GetRootComponent() : nullptr;
		if (!Root || Root->Mobility != EComponentMobility::Movable)
		{
			return nullptr;
		}
		const FVector Half = Actor->GetComponentsBoundingBox(true).GetExtent();
		const double Size = FMath::Max(Half.X, Half.Y);
		return Size > 300.0 && Size < 40000.0 ? Actor : nullptr;
	};
	if (!Pawn)
	{
		return Ship.Get();
	}
	AActor* Found = Pawn->GetAttachParentActor() ? Carrier(Pawn) : nullptr;
	if (const ACharacter* Walker = Cast<ACharacter>(Pawn); Walker && !Found)
	{
		const UCharacterMovementComponent* Movement = Walker->GetCharacterMovement();
		Found = Movement ? Carrier(Movement->CurrentFloor.HitResult.GetActor()) : nullptr;
	}
	if (Found)
	{
		return Found;
	}
	// In the air for a moment, or with a drone: the ship from before is still the ship
	AActor* Before = Ship.Get();
	return Before && FVector::DistSquared(Before->GetActorLocation(), Pawn->GetActorLocation()) < FMath::Square(200000.0) ? Before : Pawn;
}

void ABcsLivingWorldActor::UpdateView(float DeltaSeconds)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (Player && Player->PlayerCameraManager)
	{
		CameraLocation = Player->PlayerCameraManager->GetCameraLocation();
		CameraRotation = Player->PlayerCameraManager->GetCameraRotation();
	}
	AActor* Found = AskForShip();
	if (!Found && Player)
	{
		Found = FindVessel(Player->GetPawn());
	}
	const FVector Before = ShipLocation;
	const bool bSame = Found && Found == Ship.Get();
	Ship = Found;
	ShipLocation = Found ? Found->GetActorLocation() : CameraLocation;
	if (bSame && DeltaSeconds > 0.0001f)
	{
		const FVector Velocity = (ShipLocation - Before) / DeltaSeconds;
		if (Velocity.SizeSquared() < FMath::Square(20000.0))
		{
			// When the picture stops for a moment, the ship often stands still in that long frame and catches up in the next, so no single frame counts much
			ShipVelocity = FMath::Lerp(ShipVelocity, Velocity, FMath::Min(DeltaSeconds, 1.f / 30.f) * 3.0);
		}
		else if (FVector::DistSquared(ShipLocation, Before) > FMath::Square(5000.0))
		{
			// A jump over the map is no speed. A shorter one is only the ship catching up, it sails on as before
			ShipVelocity = FVector::ZeroVector;
		}
	}
	if (Found && (!bSame || GetWorld()->GetTimeSeconds() >= NextShipSize))
	{
		NextShipSize = GetWorld()->GetTimeSeconds() + 2.0;
		const FBox Bounds = Found->CalculateComponentsBoundingBoxInLocalSpace(false);
		if (Bounds.IsValid)
		{
			ShipHalfLength = FMath::Clamp(Bounds.GetExtent().X, 150.0, 25000.0);
			ShipHalfWidth = FMath::Clamp(Bounds.GetExtent().Y, 60.0, 5000.0);
			// A ship that falls or sinks says nothing about its draft
			const double Draft = SeaLevel - ShipLocation.Z - Bounds.Min.Z;
			if (Draft > 0.0 && Draft < Bounds.GetSize().Z * 0.6 && FMath::Abs(ShipVelocity.Z) < 200.0)
			{
				ShipDraft = bSame && ShipDraft > 0.0 ? FMath::Lerp(ShipDraft, Draft, 0.2) : Draft;
			}
		}
	}
	if (!ToLatLon(ShipLocation, ShipLatitude, ShipLongitude))
	{
		ShipLatitude = DefaultLatitude;
		ShipLongitude = DefaultLongitude;
	}
	Biome = BcsLiving::BiomeAt(ShipLatitude, ShipLongitude);
}

bool ABcsLivingWorldActor::ToLatLon(const FVector& Location, double& OutLatitude, double& OutLongitude) const
{
	BcsLivingLink::FToLatLon Parameters;
	Parameters.Location = Location;
	if (!BcsLivingLink::Call(Link, Link.ToLatLon, Parameters))
	{
		return false;
	}
	OutLatitude = Parameters.Latitude;
	OutLongitude = Parameters.Longitude;
	return true;
}

bool ABcsLivingWorldActor::ToWorld(double Latitude, double Longitude, FVector& OutLocation) const
{
	BcsLivingLink::FToWorld Parameters;
	Parameters.Latitude = Latitude;
	Parameters.Longitude = Longitude;
	if (!BcsLivingLink::Call(Link, Link.ToWorld, Parameters))
	{
		return false;
	}
	OutLocation = Parameters.ReturnValue;
	return true;
}

FVector ABcsLivingWorldActor::ToNearest(const FVector& Location) const
{
	BcsLivingLink::FNearest Parameters;
	Parameters.Location = Location;
	return BcsLivingLink::Call(Link, Link.Nearest, Parameters) ? Parameters.ReturnValue : Location;
}

bool ABcsLivingWorldActor::IsLand(const FVector& Location) const
{
	BcsLivingLink::FLand Parameters;
	Parameters.Location = Location;
	return BcsLivingLink::Call(Link, Link.Land, Parameters) && Parameters.bReturnValue;
}

bool ABcsLivingWorldActor::ReadGround(const FVector& Location, double& OutHeight, double& OutShore) const
{
	BcsLivingLink::FGround Parameters;
	Parameters.Location = Location;
	if (!BcsLivingLink::Call(Link, Link.Ground, Parameters) || !Parameters.bReturnValue)
	{
		return false;
	}
	OutHeight = Parameters.OutGround.Location.Z - SeaLevel;
	OutShore = Parameters.OutGround.ShoreDistance;
	return true;
}

bool ABcsLivingWorldActor::FindCoast(FVector& OutLocation) const
{
	BcsLivingLink::FCoast Parameters;
	if (!BcsLivingLink::Call(Link, Link.Coast, Parameters) || !Parameters.bReturnValue)
	{
		return false;
	}
	OutLocation = Parameters.OutLocation;
	return true;
}

void ABcsLivingWorldActor::SetDeepWater(FName Source, const FVector& Location, double Yaw, double HalfLength, double HalfWidth, double Depth) const
{
	BcsLivingLink::FDeepWater Parameters;
	Parameters.Source = Source;
	Parameters.Location = Location;
	Parameters.Yaw = Yaw;
	Parameters.HalfLength = HalfLength;
	Parameters.HalfWidth = HalfWidth;
	Parameters.Depth = Depth;
	BcsLivingLink::Call(Link, Link.DeepWater, Parameters);
}

void ABcsLivingWorldActor::RemoveDeepWater(FName Source) const
{
	BcsLivingLink::FNoDeepWater Parameters;
	Parameters.Source = Source;
	BcsLivingLink::Call(Link, Link.NoDeepWater, Parameters);
}

bool ABcsLivingWorldActor::ReadWeatherZones(const FVector& Location, TArray<FName>& OutZones, TArray<FName>& OutWeathers, TArray<double>& OutWeights) const
{
	BcsLivingLink::FWeatherAt Parameters;
	Parameters.Location = Location;
	if (!BcsLivingLink::Call(Link, Link.WeatherAt, Parameters))
	{
		return false;
	}
	OutZones = MoveTemp(Parameters.OutZones);
	OutWeathers = MoveTemp(Parameters.OutWeathers);
	OutWeights = MoveTemp(Parameters.OutWeights);
	return true;
}

bool ABcsLivingWorldActor::ReadBuildZones(const FVector& Location, double Range, TArray<FName>& OutZones, TArray<FName>& OutUses, TArray<FVector>& OutCenters, TArray<double>& OutRadii) const
{
	BcsLivingLink::FBuildZones Parameters;
	Parameters.Location = Location;
	Parameters.Range = Range;
	if (!BcsLivingLink::Call(Link, Link.BuildZones, Parameters))
	{
		return false;
	}
	OutZones = MoveTemp(Parameters.OutZones);
	OutUses = MoveTemp(Parameters.OutUses);
	OutCenters = MoveTemp(Parameters.OutCenters);
	OutRadii = MoveTemp(Parameters.OutRadii);
	return true;
}

bool ABcsLivingWorldActor::SetQuayZone(FName Zone, double Top) const
{
	const FBcsBuiltZone* Built = BuiltZones.Find(Zone);
	if (Built && Built->bFound)
	{
		return SetFoundQuay(Zone, Top);
	}
	BcsLivingLink::FQuayZone Parameters;
	Parameters.ZoneId = Zone;
	Parameters.Top = Top;
	return BcsLivingLink::Call(Link, Link.QuayZone, Parameters) && Parameters.bReturnValue;
}

bool ABcsLivingWorldActor::SetQuayPlaces(FName Source, const TArray<FVector>& Corners, double Top) const
{
	BcsLivingLink::FQuayPlaces Parameters;
	Parameters.Source = Source;
	Parameters.Corners = Corners;
	Parameters.Top = Top;
	return BcsLivingLink::Call(Link, Link.QuayPlaces, Parameters) && Parameters.bReturnValue;
}

bool ABcsLivingWorldActor::IsPlaceInZone(FName Zone, const FVector& Location) const
{
	if (const TOptional<bool> Found = IsPlaceInFound(Zone, Location); Found.IsSet())
	{
		return Found.GetValue();
	}
	BcsLivingLink::FPlaceInZone Parameters;
	Parameters.ZoneId = Zone;
	Parameters.Location = Location;
	return BcsLivingLink::Call(Link, Link.PlaceInZone, Parameters) && Parameters.bReturnValue;
}

FString ABcsLivingWorldActor::GetZoneName(FName Zone) const
{
	if (FoundZones.Contains(Zone))
	{
		return GetFoundName(Zone);
	}
	BcsLivingLink::FZoneName Parameters;
	Parameters.ZoneId = Zone;
	return BcsLivingLink::Call(Link, Link.ZoneName, Parameters) ? Parameters.ReturnValue : FString();
}

int32 ABcsLivingWorldActor::GetZoneArrangement(FName Zone) const
{
	if (const int32* Own = Arrangements.Find(Zone))
	{
		return *Own;
	}
	// An older world system knows no numbers
	BcsLivingLink::FZoneArrangement Parameters;
	Parameters.ZoneId = Zone;
	return BcsLivingLink::Call(Link, Link.ZoneArrangement, Parameters) ? Parameters.ReturnValue : 0;
}

bool ABcsLivingWorldActor::ReadCoastLines(const FVector& Location, TArray<FVector>& OutPoints, FVector& OutCorner, double& OutSize) const
{
	BcsLivingLink::FCoastLines Parameters;
	Parameters.Location = Location;
	if (!BcsLivingLink::Call(Link, Link.CoastLines, Parameters))
	{
		OutSize = 0.0;
		return false;
	}
	OutPoints = MoveTemp(Parameters.OutPoints);
	OutCorner = Parameters.OutCorner;
	OutSize = Parameters.OutSize;
	return Parameters.bReturnValue;
}

AActor* ABcsLivingWorldActor::AskForShip() const
{
	BcsLivingLink::FShip Parameters;
	return BcsLivingLink::Call(Link, Link.Ship, Parameters) ? Parameters.ReturnValue : nullptr;
}

// Called by name from the main menu of UE BaseClass Studio, so the names and parameters stay here

FString ABcsLivingWorldActor::GetSaveState() const
{
	const FBcsSeaState State = Sea->GetSeaState();
	return FString::Printf(TEXT("%.1f,%d,%.2f,%.1f,%.2f,%.3f,%.3f"), SkySystem->GetUnixTime(), static_cast<int32>(WeatherSystem->GetWeatherMode()), State.WindSpeed, State.WindFrom, State.OpenWater, WeatherSystem->GetWetness(), WeatherSystem->GetSnowCover());
}

void ABcsLivingWorldActor::RestoreSaveState(const FString& SavedState)
{
	TArray<FString> Values;
	SavedState.ParseIntoArray(Values, TEXT(","));
	if (Values.Num() != 7)
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("The saved weather cannot be read and is not used."));
		return;
	}
	// The ship was just put to its saved place
	UpdateView(0.f);
	SkySystem->SetUnixTime(FCString::Atod(*Values[0]));
	WeatherSystem->RestoreWeather(static_cast<EBcsLivingWeather>(FCString::Atoi(*Values[1])), FCString::Atod(*Values[5]), FCString::Atod(*Values[6]));
	FBcsSeaState State;
	State.WindSpeed = FCString::Atod(*Values[2]);
	State.WindFrom = FCString::Atod(*Values[3]);
	State.OpenWater = FCString::Atod(*Values[4]);
	Sea->SetSeaState(State);
}

bool ABcsLivingWorldActor::FindBerth(FVector Near, double Heading, double Range, double HalfLength, double HalfWidth, FVector& OutLocation, double& OutYaw) const
{
	const bool bTown = TownSystem->FindBerth(Near, Heading, Range, HalfLength, HalfWidth, OutLocation, OutYaw);
	return FindDockBerth(Near, Heading, bTown ? FVector::Dist2D(OutLocation, Near) : Range, HalfLength, HalfWidth, OutLocation, OutYaw) || bTown;
}

void ABcsLivingWorldActor::PreloadModels()
{
	// A model that is only read when a new town or a flock needs it stops the game for a moment
	TArray<FAssetData> Found;
	IAssetRegistry::GetChecked().GetAssetsByPath(FName(TEXT("/BcsLivingWorld/Generated/Meshes")), Found);
	TArray<FSoftObjectPath> Paths;
	for (const FAssetData& Asset : Found)
	{
		Paths.Add(Asset.GetSoftObjectPath());
	}
	if (Paths.Num() > 0)
	{
		ModelsLoading = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
	}
}

UStaticMesh* ABcsLivingWorldActor::LoadMesh(const FString& Name)
{
	if (const TObjectPtr<UObject>* Known = LoadedAssets.Find(Name))
	{
		return Cast<UStaticMesh>(Known->Get());
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/BcsLivingWorld/Generated/Meshes/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Mesh && !MissingAssets.Contains(Name))
	{
		MissingAssets.Add(Name);
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("Model %s is missing."), *Name);
	}
	LoadedAssets.Add(Name, Mesh);
	return Mesh;
}

UMaterialInterface* ABcsLivingWorldActor::LoadMaterial(const FString& Name)
{
	if (const TObjectPtr<UObject>* Known = LoadedAssets.Find(Name))
	{
		return Cast<UMaterialInterface>(Known->Get());
	}
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/BcsLivingWorld/Generated/Materials/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Material && !MissingAssets.Contains(Name))
	{
		MissingAssets.Add(Name);
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("Material %s is missing."), *Name);
	}
	LoadedAssets.Add(Name, Material);
	return Material;
}

UMaterialInstanceDynamic* ABcsLivingWorldActor::MakeMaterial(const FString& Name)
{
	UMaterialInterface* Material = LoadMaterial(Name);
	return Material ? UMaterialInstanceDynamic::Create(Material, this) : nullptr;
}

/** Built-in surfaces of own modules: light in the windows, rain and snow come through this material. Everything else keeps its own one. */
static void SetUsualMaterial(UStaticMeshComponent* Component, UMaterialInterface* Material, const UStaticMesh* OwnMesh)
{
	if (!OwnMesh)
	{
		Component->SetMaterial(0, Material);
		return;
	}
	const UMaterialInterface* Usual = Material->GetMaterial();
	for (int32 Index = 0; Index < OwnMesh->GetStaticMaterials().Num(); ++Index)
	{
		if (Usual && OwnMesh->GetMaterial(Index) == Usual)
		{
			Component->SetMaterial(Index, Material);
		}
	}
}

UStaticMeshComponent* ABcsLivingWorldActor::AddMesh(const FString& MeshName, UMaterialInterface* Material, bool bSolid, AActor* On, UStaticMesh* OwnMesh)
{
	UStaticMesh* Mesh = OwnMesh ? OwnMesh : LoadMesh(MeshName);
	if (!Mesh || !Material)
	{
		return nullptr;
	}
	AActor* Holder = On ? On : this;
	UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(Holder, NAME_None, RF_Transient);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetupAttachment(Holder->GetRootComponent());
	Component->SetStaticMesh(Mesh);
	SetUsualMaterial(Component, Material, OwnMesh);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->SetCastShadow(false);
	Component->bReceivesDecals = false;
	if (!bSolid)
	{
		// Sea, sky and rain follow the camera. If Lumen or ray tracing knew them, every step would light up the ship again
		Component->bAffectDynamicIndirectLighting = false;
		Component->bAffectDistanceFieldLighting = false;
		Component->bVisibleInRayTracing = false;
	}
	Component->RegisterComponent();
	return Component;
}

UInstancedStaticMeshComponent* ABcsLivingWorldActor::AddInstances(const FString& MeshName, UMaterialInterface* Material, const FVector& Location, const TArray<FTransform>& Transforms, const TArray<float>* Data, int32 DataCount, AActor* On, UStaticMesh* OwnMesh)
{
	UStaticMesh* Mesh = OwnMesh ? OwnMesh : LoadMesh(MeshName);
	if (!Mesh || !Material || Transforms.Num() == 0)
	{
		return nullptr;
	}
	AActor* Holder = On ? On : this;
	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(Holder, NAME_None, RF_Transient);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetupAttachment(Holder->GetRootComponent());
	Component->SetWorldLocation(Location);
	Component->SetStaticMesh(Mesh);
	SetUsualMaterial(Component, Material, OwnMesh);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	Component->bReceivesDecals = false;
	Component->NumCustomDataFloats = DataCount;
	Component->AddInstances(Transforms, false);
	if (Data && DataCount > 0 && Data->Num() == Transforms.Num() * DataCount)
	{
		Component->PerInstanceSMCustomData = *Data;
	}
	return Component;
}

void ABcsLivingWorldActor::Strike()
{
	AirSystem->Strike();
}

void ABcsLivingWorldActor::SetLivingWorldEnabled(bool bEnable)
{
	if (bLivingEnabled == bEnable)
	{
		return;
	}
	bLivingEnabled = bEnable;
	UseRenderSettings(bEnable);
	for (UBcsLivingSystem* System : GetSystems())
	{
		System->ApplySwitch();
	}
}

void ABcsLivingWorldActor::RebuildLand()
{
	TownSystem->ClearTowns();
	ForestSystem->ClearForests();
}

void ABcsLivingWorldActor::CallBirds()
{
	AnimalSystem->CallBirds();
}

void ABcsLivingWorldActor::CallDolphins()
{
	AnimalSystem->CallDolphins();
}

void ABcsLivingWorldActor::CallWhale(bool bWithBreach)
{
	AnimalSystem->CallWhale(bWithBreach);
}

void ABcsLivingWorldActor::DrawWeatherOn(UMaterialInstanceDynamic& Material) const
{
	const BcsLiving::FWeather& Weather = GetWeather();
	const double Night = 1.0 - BcsLiving::Smooth(-6.0, 1.5, GetSky().SunHeight + (Weather.Clouds > 0.8 ? -2.0 : 0.0));
	Material.SetVectorParameterValue(TEXT("WindDirection"), FLinearColor(static_cast<float>(FMath::Cos(Weather.WindDirection)), static_cast<float>(FMath::Sin(Weather.WindDirection)), static_cast<float>(Weather.Wind), 0.f));
	Material.SetScalarParameterValue(TEXT("Wetness"), static_cast<float>(WeatherSystem->GetWetness()));
	Material.SetScalarParameterValue(TEXT("SnowCover"), static_cast<float>(WeatherSystem->GetSnowCover()));
	Material.SetScalarParameterValue(TEXT("Night"), static_cast<float>(Night));
	Material.SetScalarParameterValue(TEXT("SunLight"), static_cast<float>(SkySystem->GetSunIntensity()));
}

void ABcsLivingWorldActor::UseRenderSettings(bool bUse)
{
	struct FSetting
	{
		const TCHAR* Name;
		int32 Value;
		bool bAtLeast;
	};
	static const FSetting Settings[] = {
		// The engine lines the shadows of the clouds up with the origin of the world. While the sun moves, they jump by a kilometer in nearly
		// every picture for a ship thousands of kilometers away from there, and the whole ship flickers between light and shade
		{ TEXT("r.VolumetricCloud.ShadowMap.SnapToPixelGrid"), 0, false },
		// From high above every pixel of the sea asks for a shadow. When the pool for them runs over, shadows go missing for a moment
		{ TEXT("r.Shadow.Virtual.MaxPhysicalPages"), 4096, true },
	};
	if (!bUse)
	{
		for (const TPair<FString, int32>& Old : OldRenderSettings)
		{
			if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Old.Key))
			{
				Variable->SetWithCurrentPriority(Old.Value);
			}
		}
		OldRenderSettings.Reset();
		bDarkReflection = false;
		return;
	}
	for (const FSetting& Setting : Settings)
	{
		IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Setting.Name);
		const int32 Before = Variable ? Variable->GetInt() : Setting.Value;
		if (Before == Setting.Value || (Setting.bAtLeast && Before > Setting.Value) || OldRenderSettings.Contains(Setting.Name))
		{
			continue;
		}
		OldRenderSettings.Add(Setting.Name, Before);
		Variable->SetWithCurrentPriority(Setting.Value);
	}
}

void ABcsLivingWorldActor::UpdateReflection()
{
	// Without sun Lumen shows the reflections of the clouds as large blocks on the sea at the horizon. Then only what is on the screen is reflected.
	// By day Lumen is better, it also knows the part of the hull that is outside of the picture
	const bool bDark = GetSky().SunHeight < (bDarkReflection ? 1.0 : 0.5);
	if (bDark == bDarkReflection)
	{
		return;
	}
	bDarkReflection = bDark;
	const FString Name(TEXT("r.Water.SingleLayer.Reflection"));
	IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(*Name);
	if (Variable && bDark && Variable->GetInt() == 1)
	{
		OldRenderSettings.Add(Name, 1);
		Variable->SetWithCurrentPriority(3);
	}
	else if (const int32* Old = OldRenderSettings.Find(Name); Variable && !bDark && Old)
	{
		Variable->SetWithCurrentPriority(*Old);
		OldRenderSettings.Remove(Name);
	}
}

void ABcsLivingWorldActor::SetLivingQuality(int32 Quality)
{
	LivingQuality = FMath::Clamp(Quality, 0, 3);
	AirSystem->ApplyQuality();
	// Fewer plants and not as far on weaker machines, see the factors there. The own values stay
	ForestSystem->Replant();
}
