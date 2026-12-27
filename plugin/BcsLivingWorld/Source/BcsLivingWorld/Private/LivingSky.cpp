// Sun, moon, stars, clouds, fog, color grading, rain and lightning
#include "BcsLivingWorldActor.h"

#include "BcsLivingSea.h"
#include "BcsLivingWorldLog.h"
#include "CollisionQueryParams.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/SkyLight.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"
#include "Misc/LargeWorldRenderPosition.h"
#include "TextureResource.h"
#include "UObject/UnrealType.h"

namespace BcsLivingSky
{
	constexpr double SkyRadius = 400000000.0;
	/** The mist on the water and the volumetric fog end here, cm. */
	constexpr double MistReach = 40000.0;
	constexpr double MaterialGrid = 102400.0;
	constexpr int32 CoverCells = 24;
	constexpr double CoverCell = 150.0;
	constexpr float OpenSky = -100000.f;

	template <typename ComponentType>
	ComponentType* FindInLevel(UWorld* World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (ComponentType* Component = It->FindComponentByClass<ComponentType>())
			{
				return Component;
			}
		}
		return nullptr;
	}

	/** Some colors changed their name between engine versions, so they are looked up. */
	void SetColor(UObject* Object, const TCHAR* Name, const FLinearColor& Color)
	{
		if (const FStructProperty* Property = FindFProperty<FStructProperty>(Object->GetClass(), Name))
		{
			if (Property->Struct == TBaseStructure<FLinearColor>::Get())
			{
				*Property->ContainerPtrToValuePtr<FLinearColor>(Object) = Color;
			}
		}
	}

	FVector ToVector(const BcsLiving::FVec3& V)
	{
		return FVector(V.X, V.Y, V.Z);
	}

	/** Look of a region: warmth in Kelvin, saturation, contrast, tint. */
	struct FLook
	{
		double Warmth;
		double Saturation;
		double Contrast;
		FVector Gain;
	};
	FLook LookOf(BcsLiving::EBiome Biome)
	{
		switch (Biome)
		{
		case BcsLiving::EBiome::Polar: return { -420.0, 0.9, 1.02, FVector(0.97, 1.0, 1.04) };
		case BcsLiving::EBiome::Tundra: return { -260.0, 0.92, 1.0, FVector(0.98, 1.0, 1.02) };
		case BcsLiving::EBiome::Boreal: return { -180.0, 0.96, 1.03, FVector(0.98, 1.01, 1.01) };
		case BcsLiving::EBiome::Atlantic: return { -120.0, 0.95, 1.0, FVector(0.99, 1.01, 1.0) };
		case BcsLiving::EBiome::Mediterranean: return { 260.0, 1.07, 1.04, FVector(1.02, 1.0, 0.98) };
		case BcsLiving::EBiome::Desert: return { 480.0, 1.0, 1.02, FVector(1.04, 1.0, 0.94) };
		case BcsLiving::EBiome::Savanna: return { 330.0, 1.04, 1.03, FVector(1.03, 1.0, 0.96) };
		case BcsLiving::EBiome::Rainforest: return { 80.0, 1.1, 1.04, FVector(0.99, 1.02, 0.98) };
		case BcsLiving::EBiome::Atoll: return { 140.0, 1.13, 1.03, FVector(1.0, 1.01, 1.01) };
		case BcsLiving::EBiome::EastAsia: return { 60.0, 1.0, 0.99, FVector(1.01, 1.0, 0.99) };
		case BcsLiving::EBiome::Steppe: return { 160.0, 0.96, 1.01, FVector(1.01, 1.0, 0.98) };
		default: return { 0.0, 1.0, 1.0, FVector(1.0, 1.0, 1.0) };
		}
	}
}

FVector ABcsLivingWorldActor::GetWaterLight() const
{
	// At night the moon shines into the water
	const bool bMoon = Moon && Moon->IsVisible() && Sky.SunHeight < -5.0;
	return bMoon ? -Moon->GetForwardVector() : FVector(Sky.Sun.X, Sky.Sun.Y, Sky.Sun.Z);
}

FVector ABcsLivingWorldActor::GetMaterialOrigin() const
{
	return FVector(
		FMath::FloorToDouble(CameraLocation.X / BcsLivingSky::MaterialGrid) * BcsLivingSky::MaterialGrid,
		FMath::FloorToDouble(CameraLocation.Y / BcsLivingSky::MaterialGrid) * BcsLivingSky::MaterialGrid,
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

void ABcsLivingWorldActor::StartSky()
{
	UWorld* World = GetWorld();
	const FDateTime Now = FDateTime::UtcNow();
	FDateTime Day(Now.GetYear(), Now.GetMonth(), Now.GetDay(), 12);
	if (StartDay > 0)
	{
		Day = FDateTime(Now.GetYear(), 1, 1, 12) + FTimespan::FromDays(StartDay - 1);
	}
	UnixTime = static_cast<double>(Day.ToUnixTimestamp());
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
	SetHour(StartHour);

	// The lights of the level stay in charge, only what is missing is added
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TArray<UDirectionalLightComponent*> Lights;
		It->GetComponents<UDirectionalLightComponent>(Lights);
		for (UDirectionalLightComponent* Light : Lights)
		{
			if (!Sun || (Light->IsUsedAsAtmosphereSunLight() && !Sun->IsUsedAsAtmosphereSunLight()))
			{
				Sun = Light;
			}
		}
	}
	if (!Sun)
	{
		Sun = NewObject<UDirectionalLightComponent>(this, NAME_None, RF_Transient);
		Sun->SetupAttachment(SceneRoot);
		Sun->Intensity = 10.f;
		Sun->SetMobility(EComponentMobility::Movable);
		Sun->bAtmosphereSunLight = true;
		Sun->RegisterComponent();
	}
	SunIntensity = FMath::Max(Sun->Intensity, 1.f);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->bAtmosphereSunLight = true;
	Sun->bCastCloudShadows = true;
	Sun->bCastShadowsOnClouds = false;
	Sun->CloudShadowOnSurfaceStrength = 0.72f;
	Sun->CloudShadowOnAtmosphereStrength = 0.6f;
	// Usually 150 km with dots of 600 m. What lies further away than this disappears in the haze anyway
	Sun->CloudShadowExtent = 60.f;
	Sun->bEnableLightShaftBloom = true;
	Sun->MarkRenderStateDirty();

	Moon = NewObject<UDirectionalLightComponent>(this, NAME_None, RF_Transient);
	Moon->SetupAttachment(SceneRoot);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->Intensity = 0.f;
	Moon->LightColor = FColor(158, 189, 255);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	// The moon itself is drawn by the sky
	Moon->AtmosphereSunDiskColorScale = FLinearColor::Black;
	Moon->SetVisibility(false);
	Moon->RegisterComponent();

	Atmosphere = BcsLivingSky::FindInLevel<USkyAtmosphereComponent>(World);
	if (!Atmosphere)
	{
		Atmosphere = NewObject<USkyAtmosphereComponent>(this, NAME_None, RF_Transient);
		Atmosphere->SetupAttachment(SceneRoot);
		Atmosphere->RegisterComponent();
	}
	SkyLight = BcsLivingSky::FindInLevel<USkyLightComponent>(World);
	if (!SkyLight)
	{
		SkyLight = NewObject<USkyLightComponent>(this, NAME_None, RF_Transient);
		SkyLight->SetupAttachment(SceneRoot);
		SkyLight->SetMobility(EComponentMobility::Movable);
		SkyLight->bRealTimeCapture = true;
		SkyLight->RegisterComponent();
	}
	else if (!SkyLight->bRealTimeCapture)
	{
		// A captured picture would keep the light of the first minute
		SkyLight->SetMobility(EComponentMobility::Movable);
		SkyLight->bRealTimeCapture = true;
		SkyLight->MarkRenderStateDirty();
	}
	OldSkyLight = SkyLight->Intensity;
	OldSkyLightInFog = SkyLight->VolumetricScatteringIntensity;
	HeightFog = BcsLivingSky::FindInLevel<UExponentialHeightFogComponent>(World);
	if (!HeightFog)
	{
		HeightFog = NewObject<UExponentialHeightFogComponent>(this, NAME_None, RF_Transient);
		HeightFog->SetupAttachment(SceneRoot);
		HeightFog->RegisterComponent();
	}
	HeightFog->SetWorldLocation(FVector(HeightFog->GetComponentLocation().X, HeightFog->GetComponentLocation().Y, SeaLevel));
	HeightFog->bEnableVolumetricFog = LivingQuality > 0;
	HeightFog->VolumetricFogDistance = static_cast<float>(BcsLivingSky::MistReach);
	// The atmosphere gives the fog its color, a fixed one would glow at night. UpdateFog adds the little that is left without a moon
	BcsLivingSky::SetColor(HeightFog, TEXT("FogInscatteringLuminance"), FLinearColor::Black);
	BcsLivingSky::SetColor(HeightFog, TEXT("DirectionalInscatteringLuminance"), FLinearColor::Black);
	HeightFog->MarkRenderStateDirty();

	CloudMaterial = MakeMaterial(TEXT("M_LW_Cloud"));
	Clouds = BcsLivingSky::FindInLevel<UVolumetricCloudComponent>(World);
	if (!Clouds && CloudMaterial)
	{
		Clouds = NewObject<UVolumetricCloudComponent>(this, NAME_None, RF_Transient);
		Clouds->SetupAttachment(SceneRoot);
		Clouds->RegisterComponent();
	}
	if (Clouds)
	{
		OldCloudMaterial = Clouds->Material.LoadSynchronous();
		Clouds->bUsePerSampleAtmosphericLightTransmittance = true;
		if (CloudMaterial)
		{
			Clouds->SetMaterial(CloudMaterial);
		}
	}

	Grading = NewObject<UPostProcessComponent>(this, NAME_None, RF_Transient);
	Grading->SetupAttachment(SceneRoot);
	Grading->bUnbound = true;
	Grading->Priority = 1.f;
	Grading->RegisterComponent();

	SkyMaterial = MakeMaterial(TEXT("M_LW_Sky"));
	SkyDome = AddMesh(TEXT("SM_LW_Sky"), SkyMaterial);
	if (SkyDome)
	{
		SkyDome->SetWorldScale3D(FVector(BcsLivingSky::SkyRadius / 100.0));
	}

	MistMaterial = MakeMaterial(TEXT("M_LW_Mist"));
	MistMesh = AddMesh(TEXT("SM_LW_Mist"), MistMaterial);
	if (MistMesh)
	{
		MistMesh->SetVisibility(false);
	}

	RainMaterial = MakeMaterial(TEXT("M_LW_Rain"));
	RainMesh = AddMesh(TEXT("SM_LW_Rain"), RainMaterial);
	if (RainMesh)
	{
		RainMesh->SetBoundsScale(3.f);
		RainMesh->SetVisibility(false);
		CoverHeights.Init(BcsLivingSky::OpenSky, BcsLivingSky::CoverCells * BcsLivingSky::CoverCells);
		CoverTexture = UTexture2D::CreateTransient(BcsLivingSky::CoverCells, BcsLivingSky::CoverCells, PF_R32_FLOAT);
		CoverTexture->SRGB = false;
		CoverTexture->Filter = TF_Nearest;
		CoverTexture->AddressX = TA_Clamp;
		CoverTexture->AddressY = TA_Clamp;
		RainMaterial->SetTextureParameterValue(TEXT("Cover"), CoverTexture);
	}

	BoltMaterial = MakeMaterial(TEXT("M_LW_Bolt"));
	for (const TCHAR* Name : { TEXT("SM_LW_Bolt_A"), TEXT("SM_LW_Bolt_B") })
	{
		if (UStaticMeshComponent* Bolt = AddMesh(Name, BoltMaterial))
		{
			Bolt->SetVisibility(false);
			Bolts.Add(Bolt);
		}
	}
	FlashLight = NewObject<UPointLightComponent>(this, NAME_None, RF_Transient);
	FlashLight->SetupAttachment(SceneRoot);
	FlashLight->SetMobility(EComponentMobility::Movable);
	FlashLight->IntensityUnits = ELightUnits::Candelas;
	FlashLight->AttenuationRadius = 1600000.f;
	FlashLight->LightColor = FColor(190, 205, 255);
	FlashLight->CastShadows = false;
	FlashLight->SetVisibility(false);
	FlashLight->RegisterComponent();

	Weather = BcsLiving::ComputeWeather(UnixTime, ShipLatitude, ShipLongitude, Sky.SolarHour);
	WeatherTarget = Weather;
}

void ABcsLivingWorldActor::ShowSky(bool bShow)
{
	if (SkyDome)
	{
		SkyDome->SetVisibility(bShow);
	}
	if (Clouds && CloudMaterial)
	{
		Clouds->SetMaterial(bShow ? static_cast<UMaterialInterface*>(CloudMaterial) : OldCloudMaterial.Get());
	}
	if (SkyLight && !bShow)
	{
		SkyLight->SetIntensity(OldSkyLight);
		SkyLight->SetVolumetricScatteringIntensity(OldSkyLightInFog);
	}
	if (Grading)
	{
		Grading->bEnabled = bShow;
	}
	if (MistMesh && !bShow)
	{
		MistMesh->SetVisibility(false);
	}
	if (RainMesh && !bShow)
	{
		RainMesh->SetVisibility(false);
	}
	if (Moon && !bShow)
	{
		Moon->SetVisibility(false);
	}
}

void ABcsLivingWorldActor::SetHour(double Hour)
{
	// The date may have jumped since the last picture
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
	const double Miss = FMath::Fmod(Hour - Sky.SolarHour + 36.0, 24.0) - 12.0;
	UnixTime += Miss * 3600.0;
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
}

void ABcsLivingWorldActor::UpdateTime(float DeltaSeconds)
{
	UnixTime += DeltaSeconds * TimeSpeed;
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
}

void ABcsLivingWorldActor::SetWeather(EBcsLivingWeather NewWeather)
{
	WeatherMode = NewWeather;
	NextWeather = 0.0;
}

FBcsLivingWeatherState ABcsLivingWorldActor::GetWeatherState() const
{
	FBcsLivingWeatherState State;
	State.Clouds = static_cast<float>(Weather.Clouds);
	State.Rain = static_cast<float>(Weather.Rain);
	State.Snow = static_cast<float>(Weather.Snow);
	State.Fog = static_cast<float>(Weather.Fog);
	State.Thunder = static_cast<float>(Weather.Thunder);
	State.WindSpeed = static_cast<float>(Weather.Wind);
	State.WindDirection = FVector(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection), 0.0);
	State.Temperature = static_cast<float>(Weather.Temperature);
	State.WaveHeight = static_cast<float>(Sea->GetWaveHeight());
	return State;
}

FString ABcsLivingWorldActor::GetSaveState() const
{
	const FBcsSeaState State = Sea ? Sea->GetSeaState() : FBcsSeaState();
	return FString::Printf(TEXT("%.1f,%d,%.2f,%.1f,%.2f,%.3f,%.3f"), UnixTime, static_cast<int32>(WeatherMode), State.WindSpeed, State.WindFrom, State.OpenWater, Wetness, SnowCover);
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
	UnixTime = FCString::Atod(*Values[0]);
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
	SetWeather(static_cast<EBcsLivingWeather>(FCString::Atoi(*Values[1])));
	UpdateWeather(0.f);
	Weather = WeatherTarget;
	if (Sea)
	{
		FBcsSeaState State;
		State.WindSpeed = FCString::Atod(*Values[2]);
		State.WindFrom = FCString::Atod(*Values[3]);
		State.OpenWater = FCString::Atod(*Values[4]);
		Sea->SetSeaState(State);
	}
	Wetness = FMath::Clamp(FCString::Atod(*Values[5]), 0.0, 1.0);
	SnowCover = FMath::Clamp(FCString::Atod(*Values[6]), 0.0, 1.0);
}

void ABcsLivingWorldActor::UpdateWeather(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextWeather)
	{
		NextWeather = Now + 1.0;
		WeatherTarget = BcsLiving::ComputeWeather(UnixTime, ShipLatitude, ShipLongitude, Sky.SolarHour);
		if (WeatherMode != EBcsLivingWeather::Auto)
		{
			WeatherTarget = BcsLiving::PresetWeather(static_cast<BcsLiving::EWeatherPreset>(WeatherMode), WeatherTarget);
		}
	}
	Weather = BcsLiving::MixWeather(Weather, WeatherTarget, 1.0 - FMath::Exp(-DeltaSeconds / FMath::Max(WeatherBlendTime * 0.4, 0.05)));
	Wetness = FMath::Clamp(Wetness + DeltaSeconds * (Weather.Rain > 0.05 ? 0.06 * Weather.Rain : -0.008), 0.0, 1.0);
	SnowCover = FMath::Clamp(SnowCover + DeltaSeconds * (Weather.Snow > 0.05 ? 0.03 * Weather.Snow : Weather.Temperature > 1.0 ? -0.02 : 0.0), 0.0, 1.0);
}

void ABcsLivingWorldActor::UpdateLights()
{
	// Every step of the sun draws all shadows again. In real time that is once in a while, in fast time every picture: larger steps
	// save that, but then the edges of the shadows visibly jump
	const double Same = LivingQuality >= 2 ? 0.9999999975 : 0.99999985;
	const auto Aim = [Same](UDirectionalLightComponent* Light, const BcsLiving::FVec3& Direction)
	{
		const FVector Down = -BcsLivingSky::ToVector(Direction);
		if ((Light->GetForwardVector() | Down) < Same)
		{
			Light->SetWorldRotation(Down.Rotation());
		}
	};
	if (Sun)
	{
		Aim(Sun, Sky.Sun);
		const double Strength = SunIntensity * BcsLiving::Smooth(-14.0, -8.0, Sky.SunHeight);
		if (!FMath::IsNearlyEqual(static_cast<double>(Sun->Intensity), Strength, 0.01))
		{
			Sun->SetIntensity(static_cast<float>(Strength));
		}
		// Under single clouds the ship would be a black shape in front of a bright sea, so they let much light through. Below a closed cover
		// there is no sun at all
		const double Shade = BcsLiving::Mix(0.72, 0.97, BcsLiving::Smooth(0.7, 0.95, Weather.Clouds));
		if (FMath::Abs(Sun->CloudShadowOnSurfaceStrength - Shade) > 0.02)
		{
			Sun->CloudShadowOnSurfaceStrength = static_cast<float>(Shade);
			Sun->MarkRenderStateDirty();
		}
	}
	if (SkyLight)
	{
		// The light that a cloud cover, the air and the sea throw back and forth is missing in the engine. Without it every side that the sun does
		// not reach is nearly black
		// With the sun gone, the sky is all there is, and ship and sea would be black shapes in front of it
		const double Late = 1.0 + 1.3 * (1.0 - BcsLiving::Smooth(-5.0, 2.0, Sky.SunHeight));
		const double Fill = OldSkyLight * BcsLiving::Mix(1.35, 1.6, BcsLiving::Smooth(0.5, 0.95, Weather.Clouds)) * Late;
		if (FMath::Abs(SkyLight->Intensity - Fill) > 0.03 * OldSkyLight)
		{
			SkyLight->SetIntensity(static_cast<float>(Fill));
			// Fog has enough of it already
			SkyLight->SetVolumetricScatteringIntensity(static_cast<float>(OldSkyLightInFog / Late));
		}
	}
	if (Moon)
	{
		const double Night = 1.0 - BcsLiving::Smooth(-12.0, -5.0, Sky.SunHeight);
		const double Moonlight = 0.011 * FMath::Pow(Sky.MoonLight, 1.6) * BcsLiving::Smooth(-1.0, 8.0, Sky.MoonHeight);
		// Nights without a moon are pitch black, so that one could not play. A trace of light from high above keeps shapes visible.
		// Not more than the sky gives, or ship and coast would glow in front of a black sea
		const double Least = 0.0055 * (1.0 - BcsLiving::Smooth(-14.0, -5.0, Sky.SunHeight));
		const double Strength = SunIntensity * FMath::Max(Moonlight, Least) * Night;
		const bool bVisible = Strength > SunIntensity * 0.0001;
		if (Moon->IsVisible() != bVisible)
		{
			Moon->SetVisibility(bVisible);
		}
		if (bVisible)
		{
			// Without a moon this light is only for the ship. The air and the clouds would glow in it
			Moon->SetAtmosphereSunLight(Moonlight > Least);
			const float InFog = Moonlight > Least ? 1.f : 0.15f;
			if (!FMath::IsNearlyEqual(Moon->VolumetricScatteringIntensity, InFog))
			{
				Moon->SetVolumetricScatteringIntensity(InFog);
			}
			Aim(Moon, Moonlight > Least ? Sky.Moon : BcsLiving::FVec3{ 0.35, 0.45, 0.82 });
			if (FMath::Abs(Moon->Intensity - Strength) > Strength * 0.02)
			{
				Moon->SetIntensity(static_cast<float>(Strength));
			}
		}
	}
	if (SkyDome && SkyMaterial)
	{
		SkyDome->SetWorldLocation(FVector(CameraLocation.X, CameraLocation.Y, SeaLevel));
		const auto Set = [this](const TCHAR* Name, const BcsLiving::FVec3& V, double W)
		{
			SkyMaterial->SetVectorParameterValue(Name, FLinearColor(static_cast<float>(V.X), static_cast<float>(V.Y), static_cast<float>(V.Z), static_cast<float>(W)));
		};
		Set(TEXT("StarNorth"), Sky.StarNorth, 0.0);
		Set(TEXT("StarEast"), Sky.StarEast, 0.0);
		Set(TEXT("StarUp"), Sky.StarUp, 0.0);
		Set(TEXT("SunDirection"), Sky.Sun, 0.0);
		Set(TEXT("MoonDirection"), Sky.Moon, Sky.MoonLight);
		SkyMaterial->SetScalarParameterValue(TEXT("Night"), static_cast<float>(1.0 - BcsLiving::Smooth(-15.0, -5.0, Sky.SunHeight)));
		SkyMaterial->SetScalarParameterValue(TEXT("SunLight"), static_cast<float>(SunIntensity));
		SkyMaterial->SetScalarParameterValue(TEXT("Clear"), static_cast<float>(1.0 - FMath::Max(Weather.Fog, 0.6 * Weather.Haze)));
	}
}

void ABcsLivingWorldActor::UpdateClouds(float DeltaSeconds)
{
	const FVector2D Wind(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection));
	// Faster time, faster clouds, but not so fast that they race
	CloudShift += Wind * (Weather.Wind * 1.6 + 4.0) * 100.0 * DeltaSeconds * FMath::Clamp(FMath::Sqrt(FMath::Max(TimeSpeed, 0.0)), 1.0, 2.5);
	if (!Clouds || !CloudMaterial)
	{
		return;
	}
	const float Bottom = static_cast<float>(BcsLiving::Mix(1.5, 0.75, FMath::Max(Weather.Rain, Weather.Snow)));
	const float Height = static_cast<float>(BcsLiving::Mix(2.6, 9.0, BcsLiving::Smooth(0.35, 1.0, Weather.Kind)));
	if (FMath::Abs(Clouds->LayerBottomAltitude - Bottom) > 0.02f)
	{
		Clouds->SetLayerBottomAltitude(Bottom);
	}
	if (FMath::Abs(Clouds->LayerHeight - Height) > 0.05f)
	{
		Clouds->SetLayerHeight(Height);
	}
	const FVector Origin = GetMaterialOrigin();
	const auto Offset = [&](double Tile, double Factor, double Z)
	{
		return FLinearColor(
			static_cast<float>(BcsLiving::Wrap(Origin.X - CloudShift.X * Factor, Tile) / Tile),
			static_cast<float>(BcsLiving::Wrap(Origin.Y - CloudShift.Y * Factor, Tile) / Tile),
			static_cast<float>(Z), static_cast<float>(1.0 / Tile));
	};
	SetMaterialOrigin(*CloudMaterial, Origin);
	CloudMaterial->SetVectorParameterValue(TEXT("ShapeOffset"), Offset(820000.0, 1.0, 0.0));
	CloudMaterial->SetVectorParameterValue(TEXT("DetailOffset"), Offset(118000.0, 1.25, BcsLiving::Wrap(GetWorld()->GetTimeSeconds() * 0.004, 1.0)));
	const FLinearColor MapPlace = Offset(6400000.0, 0.85, 0.0);
	CloudMaterial->SetVectorParameterValue(TEXT("MapOffset"), MapPlace);
	if (Sea->GetMaterial())
	{
		// The sea looks up itself which clouds stand in front of the sun
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("MapOffset"), MapPlace);
		Sea->GetMaterial()->SetVectorParameterValue(TEXT("CloudSky"), FLinearColor(static_cast<float>(Weather.Clouds), (Bottom + Height * 0.25f) * 100000.f, static_cast<float>(BcsLiving::Mix(0.8, 0.96, BcsLiving::Smooth(0.7, 0.95, Weather.Clouds))), 0.f));
	}
	CloudMaterial->SetVectorParameterValue(TEXT("CloudState"), FLinearColor(static_cast<float>(Weather.Clouds), static_cast<float>(Weather.Kind), static_cast<float>(FMath::Max(Weather.Rain, Weather.Snow)), static_cast<float>(Weather.Thunder)));
	const double Flash = FMath::Exp(-FMath::Max(0.0, GetWorld()->GetTimeSeconds() - FlashStart) * 7.0);
	const FVector Place = FlashLocation - Origin;
	CloudMaterial->SetVectorParameterValue(TEXT("Flash"), FLinearColor(static_cast<float>(Place.X), static_cast<float>(Place.Y), static_cast<float>(Place.Z), static_cast<float>(Flash > 0.01 ? Flash : 0.0)));
}

void ABcsLivingWorldActor::UpdateFog()
{
	// The planet of the atmosphere and the eye of the sky light have to be where the ship is. Usually the world system moves them
	const FVector Below(CameraLocation.X, CameraLocation.Y, SeaLevel);
	if (Atmosphere && Atmosphere->TransformMode != ESkyAtmosphereTransformMode::PlanetCenterAtComponentTransform)
	{
		const bool bFixed = Atmosphere->TransformMode == ESkyAtmosphereTransformMode::PlanetTopAtAbsoluteWorldOrigin;
		if (FVector::DistSquared2D(bFixed ? FVector::ZeroVector : Atmosphere->GetComponentLocation(), Below) > FMath::Square(5000000.0))
		{
			Atmosphere->SetMobility(EComponentMobility::Movable);
			Atmosphere->TransformMode = ESkyAtmosphereTransformMode::PlanetTopAtComponentTransform;
			Atmosphere->SetWorldLocation(Below);
			Atmosphere->MarkRenderStateDirty();
		}
	}
	if (SkyLight && FVector::DistSquared2D(SkyLight->GetComponentLocation(), Below) > FMath::Square(5000000.0))
	{
		SkyLight->SetWorldLocation(Below + FVector(0.0, 0.0, 5000.0));
		SkyLight->MarkRenderStateDirty();
	}
	if (Atmosphere)
	{
		const float Dust = static_cast<float>(BcsLiving::Mix(0.003, 0.03, Weather.Haze * Weather.Haze));
		if (FMath::Abs(Atmosphere->MieScatteringScale - Dust) > 0.0005f)
		{
			Atmosphere->SetMieScatteringScale(Dust);
		}
	}
	if (!HeightFog)
	{
		return;
	}
	// How far one can see in km, first through the wide haze, then through fog that lies on the water
	const double HazeSight = FMath::Min3(BcsLiving::Mix(75.0, 14.0, Weather.Haze), 60.0 / (1.0 + 7.0 * Weather.Rain), 60.0 / (1.0 + 30.0 * Weather.Snow));
	const double Morning = Sky.SunHeight > -4.0 && Sky.SunHeight < 12.0 ? 0.045 : 0.0;
	const double FogAmount = FMath::Max(Weather.Fog, Morning * (1.0 - BcsLiving::Smooth(4.0, 9.0, Weather.Wind)));
	const double FogSight = 0.17 / FMath::Max(FogAmount * FogAmount, 0.0001);
	const auto ToDensity = [](double Kilometers) { return 3.9 / (Kilometers * 100000.0) * 1000.0; };
	const double Haze = ToDensity(HazeSight);
	const double Fog = FogAmount > 0.01 ? ToDensity(FogSight) : 0.0;
	// The engine lights the fog with the air of a clear sky. Below a closed cover it would glow blue and hide the clouds
	const double Gray = BcsLiving::Smooth(0.6, 0.95, Weather.Clouds);
	const double Dim = BcsLiving::Mix(0.85, 0.25, FMath::Max(Weather.Thunder, BcsLiving::Smooth(0.3, 1.0, Weather.Rain)));
	const FLinearColor Tint = FMath::Lerp(FLinearColor::White, FLinearColor(1.5f, 1.0f, 0.6f) * static_cast<float>(Dim), static_cast<float>(Gray));
	// The same faint glow of the air as in the sky, so that the horizon is no black wall in a night without a moon
	// The blue hour belongs to the sky material, the fog only follows it
	const double Blue = BcsLiving::Smooth(-15.0, -8.0, Sky.SunHeight) * (1.0 - BcsLiving::Smooth(-6.0, -2.0, Sky.SunHeight));
	const double Glow = SunIntensity * (0.0002 * (1.0 - BcsLiving::Smooth(-15.0, -6.0, Sky.SunHeight)) + 0.001 * Blue) * (1.0 - 0.4 * Gray) * (1.0 - 0.6 * Weather.Fog);
	if (FMath::Abs(Glow - LastGlow) > 0.00001 * SunIntensity)
	{
		LastGlow = Glow;
		BcsLivingSky::SetColor(HeightFog, TEXT("FogInscatteringLuminance"), FLinearColor(0.34f, 0.48f, 0.72f) * static_cast<float>(Glow));
		HeightFog->MarkRenderStateDirty();
	}
	if (FMath::Abs(Haze - LastHaze) > LastHaze * 0.02 || FMath::Abs(Fog - LastFog) > FMath::Max(LastFog * 0.02, 0.00001) || !Tint.Equals(HeightFog->SkyAtmosphereAmbientContributionColorScale, 0.015f))
	{
		HeightFog->SkyAtmosphereAmbientContributionColorScale = Tint;
		LastHaze = Haze;
		LastFog = Fog;
		HeightFog->FogDensity = static_cast<float>(Fog);
		HeightFog->FogHeightFalloff = static_cast<float>(BcsLiving::Mix(0.5, 0.13, FogAmount));
		HeightFog->SecondFogData.FogDensity = static_cast<float>(Haze);
		HeightFog->SecondFogData.FogHeightFalloff = 0.011f;
		HeightFog->SecondFogData.FogHeightOffset = 0.f;
		HeightFog->MarkRenderStateDirty();
	}
}

void ABcsLivingWorldActor::UpdateMist(float DeltaSeconds)
{
	if (!MistMesh || !MistMaterial)
	{
		return;
	}
	// Cool calm mornings, fog that has settled, and spray that heavy rain and storm beat out of the sea
	const double Calm = 1.0 - BcsLiving::Smooth(3.0, 8.0, Weather.Wind);
	const double Morning = BcsLiving::Smooth(-8.0, -1.0, Sky.SunHeight) * (1.0 - BcsLiving::Smooth(6.0, 16.0, Sky.SunHeight)) * (Sky.SolarHour < 12.0 ? 1.0 : 0.35);
	const double Spray = FMath::Max(0.45 * BcsLiving::Smooth(0.35, 1.0, Weather.Rain), 0.6 * BcsLiving::Smooth(15.0, 24.0, Weather.Wind));
	// The mist only reaches as far as the volume around the camera. From high above one would see that patch travel along
	const double Low = 1.0 - BcsLiving::Smooth(3500.0, 12000.0, CameraLocation.Z - SeaLevel);
	const double Amount = SeaMist * Low * FMath::Max3(0.8 * Weather.Fog, 0.9 * Morning * Calm, Spray);
	const bool bVisible = Sea->IsSeaVisible() && Amount > 0.02 && CameraLocation.Z > SeaLevel - 100.0;
	if (MistMesh->IsVisible() != bVisible)
	{
		MistMesh->SetVisibility(bVisible);
	}
	if (!bVisible)
	{
		return;
	}
	const FVector2D Wind(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection));
	MistShift += Wind * (Weather.Wind * 45.0 + 15.0) * DeltaSeconds;
	const double Reach = BcsLivingSky::MistReach;
	const double Rise = BcsLiving::Mix(420.0, 900.0, FMath::Max(Weather.Fog, BcsLiving::Smooth(10.0, 24.0, Weather.Wind)));
	MistMesh->SetWorldLocation(FVector(CameraLocation.X, CameraLocation.Y, SeaLevel - 300.0));
	MistMesh->SetWorldScale3D(FVector(Reach / 50.0, Reach / 50.0, (Rise * 5.0 + 300.0) / 100.0));
	const FVector Origin = GetMaterialOrigin();
	SetMaterialOrigin(*MistMaterial, Origin);
	// The pattern repeats after 40 m, the wide banks after about 190 m. 100 of the small ones are 21 of the wide ones
	const double Tile = 4000.0;
	const double Loop = Tile * 100.0;
	MistMaterial->SetVectorParameterValue(TEXT("MistPlace"), FLinearColor(
		static_cast<float>(BcsLiving::Wrap(Origin.X - MistShift.X, Loop) / Tile), static_cast<float>(BcsLiving::Wrap(Origin.Y - MistShift.Y, Loop) / Tile),
		static_cast<float>(BcsLiving::Wrap(GetWorld()->GetTimeSeconds() * 0.02, 10.0)), static_cast<float>(1.0 / Tile)));
	const double Tile2 = 6470.0;
	const double Turn = 0.64;
	const FVector2D Place(Origin.X - MistShift.X, Origin.Y - MistShift.Y);
	MistMaterial->SetVectorParameterValue(TEXT("MistPlace2"), FLinearColor(
		static_cast<float>(BcsLiving::Wrap(Place.X * FMath::Cos(Turn) + Place.Y * FMath::Sin(Turn), Tile2 * 100.0) / Tile2), static_cast<float>(BcsLiving::Wrap(Place.Y * FMath::Cos(Turn) - Place.X * FMath::Sin(Turn), Tile2 * 100.0) / Tile2),
		static_cast<float>(1.0 / Tile2), static_cast<float>(Turn)));
	MistMaterial->SetVectorParameterValue(TEXT("MistEye"), FLinearColor(CameraLocation - Origin));
	MistMaterial->SetVectorParameterValue(TEXT("MistState"), FLinearColor(static_cast<float>(0.05 * Amount), static_cast<float>(Rise), static_cast<float>(BcsLiving::Mix(0.75, 0.35, Weather.Fog)), static_cast<float>(Reach)));
}

void ABcsLivingWorldActor::UpdateGrading()
{
	if (!Grading)
	{
		return;
	}
	static BcsLivingSky::FLook Look = BcsLivingSky::LookOf(Biome);
	const BcsLivingSky::FLook Wanted = BcsLivingSky::LookOf(Biome);
	const double T = FMath::Min(1.0, GetWorld()->GetDeltaSeconds() * 0.4);
	Look.Warmth = BcsLiving::Mix(Look.Warmth, Wanted.Warmth, T);
	Look.Saturation = BcsLiving::Mix(Look.Saturation, Wanted.Saturation, T);
	Look.Contrast = BcsLiving::Mix(Look.Contrast, Wanted.Contrast, T);
	Look.Gain = FMath::Lerp(Look.Gain, Wanted.Gain, T);

	const double Gray = BcsLiving::Smooth(0.55, 1.0, Weather.Clouds);
	const double Rough = BcsLiving::Smooth(12.0, 24.0, Weather.Wind) * Gray;
	const double Night = 1.0 - BcsLiving::Smooth(-10.0, -1.0, Sky.SunHeight);
	const double Golden = BcsLiving::Smooth(-6.0, 1.0, Sky.SunHeight) * (1.0 - BcsLiving::Smooth(4.0, 16.0, Sky.SunHeight)) * (1.0 - 0.7 * Gray);
	const double Dust = BcsLiving::Smooth(0.5, 1.0, Weather.Haze) * (1.0 - Gray);
	// With the sun just below the horizon the atmosphere of the engine turns more purple than a real one
	const double Dusk = BcsLiving::Smooth(-10.0, -4.0, Sky.SunHeight) * (1.0 - BcsLiving::Smooth(-1.0, 3.0, Sky.SunHeight));

	FPostProcessSettings& S = Grading->Settings;
	S.bOverride_WhiteTemp = true;
	S.WhiteTemp = static_cast<float>(6500.0 + Look.Warmth * (1.0 - 0.6 * Night) - 260.0 * Gray - 200.0 * Rough - 520.0 * Night + 160.0 * Golden + 500.0 * Dust + 400.0 * Weather.Thunder * (1.0 - Night));
	S.bOverride_ColorSaturation = true;
	const double Saturation = Look.Saturation * (1.0 - 0.2 * Gray) * (1.0 - 0.3 * Rough) * (1.0 - 0.15 * Weather.Thunder) * (1.0 - 0.2 * Night) * (1.0 - 0.25 * Dusk) * (1.0 - 0.14 * Weather.Fog) * (1.0 + 0.03 * Golden);
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, Saturation);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.0, 1.0, 1.0, Look.Contrast * (1.0 + 0.05 * Rough) * (1.0 - 0.05 * Weather.Fog));
	S.bOverride_ColorGain = true;
	const FVector Storm = FMath::Lerp(Look.Gain, FVector(0.96, 1.0, 1.01), Rough);
	S.ColorGain = FVector4(Storm.X * (1.0 - 0.04 * Dusk), Storm.Y * (1.0 + 0.03 * Dusk), Storm.Z * (1.0 - 0.03 * Dusk), 1.0);
	S.bOverride_ColorSaturationShadows = true;
	S.ColorSaturationShadows = FVector4(1.0, 1.0, 1.0, 1.0 - 0.1 * Gray);
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = static_cast<float>(0.3 + 0.15 * Rough);
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = static_cast<float>(0.6 + 0.35 * Weather.Fog + 0.25 * Night);
	// Darker than the camera would like it, otherwise every night looks like a gray day. From high above the picture is full of dark water,
	// there the camera would let the decks burn out
	const double Down = BcsLiving::Smooth(18.0, 60.0, -CameraRotation.Pitch) * BcsLiving::Smooth(1500.0, 6000.0, CameraLocation.Z - SeaLevel);
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = static_cast<float>(1.0 - 1.2 * Night - 0.15 * Gray - 0.75 * Rough - 0.25 * Golden - 1.0 * Down * (1.0 - Night) - 0.6 * Weather.Fog * Night - 0.3 * Weather.Thunder * (1.0 - Night));
	// Bright decks and the dark side of the ship keep their shapes
	// The eye gets used to the dark a little faster than in the engine, or a cut to another camera would stay black for seconds
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = static_cast<float>(1.0 + 1.5 * Night);
	S.bOverride_LocalExposureHighlightContrastScale = true;
	S.LocalExposureHighlightContrastScale = 0.7f;
	S.bOverride_LocalExposureShadowContrastScale = true;
	S.LocalExposureShadowContrastScale = 0.7f;
	Grading->BlendWeight = GradingStrength;
}

void ABcsLivingWorldActor::UpdateRain(float DeltaSeconds)
{
	if (!RainMesh || !RainMaterial)
	{
		return;
	}
	const double Amount = FMath::Max(Weather.Rain, Weather.Snow);
	const bool bVisible = Amount > 0.02;
	if (RainMesh->IsVisible() != bVisible)
	{
		RainMesh->SetVisibility(bVisible);
	}
	if (!bVisible)
	{
		return;
	}
	RainMesh->SetWorldLocation(CameraLocation);
	UpdateCover();
	const double SnowPart = Weather.Snow / FMath::Max(Weather.Rain + Weather.Snow, 0.001);
	const FVector Origin = GetMaterialOrigin();
	const FVector Wind(FMath::Cos(Weather.WindDirection), FMath::Sin(Weather.WindDirection), 0.0);
	const double Fall = BcsLiving::Mix(900.0, 130.0, SnowPart);
	const FVector Velocity = Wind * Weather.Wind * 100.0 * BcsLiving::Mix(0.55, 0.8, SnowPart) + FVector(0.0, 0.0, -Fall);
	// The box repeats every 20 m, only the rest of the way counts
	static FVector Way = FVector::ZeroVector;
	Way += Velocity * DeltaSeconds;
	Way = FVector(BcsLiving::Wrap(Way.X, 2000.0), BcsLiving::Wrap(Way.Y, 2000.0), BcsLiving::Wrap(Way.Z, 2000.0));
	// The drops hang around the camera, but every single one stays where it is in the world
	const FVector Shift(BcsLiving::Wrap(Way.X - CameraLocation.X, 2000.0), BcsLiving::Wrap(Way.Y - CameraLocation.Y, 2000.0), BcsLiving::Wrap(Way.Z - CameraLocation.Z, 2000.0));
	RainMaterial->SetVectorParameterValue(TEXT("RainWay"), FLinearColor(Shift));
	RainMaterial->SetVectorParameterValue(TEXT("RainCamera"), FLinearColor(CameraLocation - Origin));
	RainMaterial->SetVectorParameterValue(TEXT("RainVelocity"), FLinearColor(Velocity));
	RainMaterial->SetVectorParameterValue(TEXT("RainState"), FLinearColor(static_cast<float>(Amount), static_cast<float>(SnowPart), static_cast<float>(BcsLiving::Smooth(-10.0, 4.0, Sky.SunHeight)), static_cast<float>(GetWorld()->GetTimeSeconds())));
}

void ABcsLivingWorldActor::UpdateCover()
{
	// Looks from above where a roof or deck keeps the rain off, in the space of the ship so that it sails along
	const FTransform Space = Ship.IsValid() ? FTransform(FRotator(0.0, Ship->GetActorRotation().Yaw, 0.0), Ship->GetActorLocation()) : FTransform(FVector(0.0, 0.0, SeaLevel));
	constexpr int32 Cells = BcsLivingSky::CoverCells;
	constexpr double Cell = BcsLivingSky::CoverCell;
	if (CoverRow == 0)
	{
		const FVector Local = Space.InverseTransformPosition(CameraLocation);
		CoverCenter = FVector(FMath::RoundToDouble(Local.X / Cell) * Cell, FMath::RoundToDouble(Local.Y / Cell) * Cell, 0.0);
	}
	FCollisionQueryParams Query(FName(TEXT("BcsLivingRain")), false, this);
	if (const AActor* Pawn = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr)
	{
		if (Pawn != Ship.Get())
		{
			Query.AddIgnoredActor(Pawn);
		}
	}
	for (int32 Step = 0; Step < 3; ++Step, ++CoverRow)
	{
		for (int32 Column = 0; Column < Cells; ++Column)
		{
			const FVector Local = CoverCenter + FVector((Column + 0.5 - Cells * 0.5) * Cell, (CoverRow + 0.5 - Cells * 0.5) * Cell, 0.0);
			const FVector Place = Space.TransformPosition(Local);
			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, FVector(Place.X, Place.Y, CameraLocation.Z + 4000.0), FVector(Place.X, Place.Y, CameraLocation.Z - 1500.0), ECC_Visibility, Query);
			CoverHeights[CoverRow * Cells + Column] = bHit ? static_cast<float>(Hit.ImpactPoint.Z - Space.GetLocation().Z) : BcsLivingSky::OpenSky;
		}
	}
	if (CoverRow >= Cells)
	{
		CoverRow = 0;
		if (CoverTexture && CoverTexture->GetPlatformData() && CoverTexture->GetPlatformData()->Mips.Num() > 0)
		{
			FTexture2DMipMap& Mip = CoverTexture->GetPlatformData()->Mips[0];
			if (void* Target = Mip.BulkData.Lock(LOCK_READ_WRITE))
			{
				FMemory::Memcpy(Target, CoverHeights.GetData(), CoverHeights.Num() * sizeof(float));
			}
			Mip.BulkData.Unlock();
			CoverTexture->UpdateResource();
		}
		RainMaterial->SetVectorParameterValue(TEXT("CoverGrid"), FLinearColor(static_cast<float>(CoverCenter.X), static_cast<float>(CoverCenter.Y), static_cast<float>(1.0 / (Cells * Cell)), 1.f));
	}
	const FVector Rest = Space.GetLocation() - GetMaterialOrigin();
	const double Yaw = FMath::DegreesToRadians(Space.Rotator().Yaw);
	RainMaterial->SetVectorParameterValue(TEXT("CoverSpace"), FLinearColor(static_cast<float>(Rest.X), static_cast<float>(Rest.Y), static_cast<float>(FMath::Cos(Yaw)), static_cast<float>(FMath::Sin(Yaw))));
	RainMaterial->SetScalarParameterValue(TEXT("CoverHeight"), static_cast<float>(Rest.Z));
}

void ABcsLivingWorldActor::Strike()
{
	const double Angle = FMath::FRand() * UE_DOUBLE_TWO_PI;
	const double Distance = FMath::FRandRange(250000.0, 1100000.0);
	FlashLocation = FVector(CameraLocation.X + FMath::Cos(Angle) * Distance, CameraLocation.Y + FMath::Sin(Angle) * Distance, SeaLevel + 120000.0);
	FlashStart = GetWorld()->GetTimeSeconds();
	for (int32 Index = 0; Index < Bolts.Num(); ++Index)
	{
		if (Bolts[Index])
		{
			Bolts[Index]->SetWorldLocationAndRotation(FVector(FlashLocation.X, FlashLocation.Y, SeaLevel), FRotator(0.0, FMath::FRand() * 360.0, 0.0));
			Bolts[Index]->ComponentTags.Reset();
		}
	}
	if (Bolts.Num() > 0)
	{
		Bolts[FMath::RandRange(0, Bolts.Num() - 1)]->ComponentTags.Add(TEXT("Lit"));
	}
}

void ABcsLivingWorldActor::UpdateLightning()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Weather.Thunder > 0.08 && Now >= NextFlash)
	{
		if (NextFlash > 0.0)
		{
			Strike();
		}
		NextFlash = Now + FMath::FRandRange(3.0, 16.0) / FMath::Max(Weather.Thunder, 0.2);
	}
	const double Age = Now - FlashStart;
	const bool bLit = Age < 0.7;
	// Two or three pulses, as real lightning does
	const double Pulse = bLit ? FMath::Exp(-Age * 9.0) + 0.8 * FMath::Exp(-FMath::Abs(Age - 0.16) * 30.0) + 0.5 * FMath::Exp(-FMath::Abs(Age - 0.33) * 24.0) : 0.0;
	for (UStaticMeshComponent* Bolt : Bolts)
	{
		const bool bShow = bLit && Bolt && Bolt->ComponentHasTag(TEXT("Lit"));
		if (Bolt && Bolt->IsVisible() != bShow)
		{
			Bolt->SetVisibility(bShow);
		}
	}
	if (BoltMaterial && bLit)
	{
		BoltMaterial->SetScalarParameterValue(TEXT("Glow"), static_cast<float>(Pulse * SunIntensity * 60.0));
	}
	if (FlashLight)
	{
		if (FlashLight->IsVisible() != bLit)
		{
			FlashLight->SetVisibility(bLit);
		}
		if (bLit)
		{
			FlashLight->SetWorldLocation(FlashLocation);
			// Brightens a deck at 4 km about as much as a third of the sun
			FlashLight->SetIntensity(static_cast<float>(Pulse * SunIntensity * 5000000.0));
		}
	}
}
