// The sky as a system: clock, sun, moon, stars and the light of all of them, following date, hour and place
#include "BcsLivingSky.h"

#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "LivingLevelParts.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/DateTime.h"

namespace BcsLivingSkyParts
{
	constexpr double SkyRadius = 400000000.0;

	FVector ToVector(const BcsLiving::FVec3& V)
	{
		return FVector(V.X, V.Y, V.Z);
	}
}

void UBcsLivingSky::LookAround()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	CameraLocation = Living->GetCameraLocation();
	SeaLevel = Living->GetSeaLevel();
	LivingQuality = Living->GetLivingQuality();
	ShipLatitude = Living->GetShipLatitude();
	ShipLongitude = Living->GetShipLongitude();
	Weather = Living->GetWeather();
}

void UBcsLivingSky::StartSky()
{
	ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return;
	}
	LookAround();
	UWorld* World = GetWorld();
	const FDateTime Now = FDateTime::UtcNow();
	FDateTime Day(Now.GetYear(), Now.GetMonth(), Now.GetDay(), 12);
	if (StartDay >= 1.0)
	{
		Day = FDateTime(Now.GetYear(), 1, 1, 12) + FTimespan::FromDays(FMath::FloorToDouble(StartDay) - 1.0);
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
		Sun = NewObject<UDirectionalLightComponent>(GetOwner(), NAME_None, RF_Transient);
		Sun->SetupAttachment(GetOwner()->GetRootComponent());
		Sun->Intensity = 10.f;
		Sun->SetMobility(EComponentMobility::Movable);
		Sun->bAtmosphereSunLight = true;
		Sun->RegisterComponent();
	}
	OldSunIntensity = Sun->Intensity;
	OldSunRotation = Sun->GetComponentRotation();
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

	Moon = NewObject<UDirectionalLightComponent>(GetOwner(), NAME_None, RF_Transient);
	Moon->SetupAttachment(GetOwner()->GetRootComponent());
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->Intensity = 0.f;
	Moon->LightColor = FColor(158, 189, 255);
	Moon->bAtmosphereSunLight = true;
	Moon->AtmosphereSunLightIndex = 1;
	// The moon itself is drawn by the sky
	Moon->AtmosphereSunDiskColorScale = FLinearColor::Black;
	Moon->SetVisibility(false);
	Moon->RegisterComponent();

	Atmosphere = BcsLivingLevel::FindInLevel<USkyAtmosphereComponent>(World);
	if (!Atmosphere)
	{
		Atmosphere = NewObject<USkyAtmosphereComponent>(GetOwner(), NAME_None, RF_Transient);
		Atmosphere->SetupAttachment(GetOwner()->GetRootComponent());
		Atmosphere->RegisterComponent();
	}
	SkyLight = BcsLivingLevel::FindInLevel<USkyLightComponent>(World);
	if (!SkyLight)
	{
		SkyLight = NewObject<USkyLightComponent>(GetOwner(), NAME_None, RF_Transient);
		SkyLight->SetupAttachment(GetOwner()->GetRootComponent());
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
	OldDust = Atmosphere->MieScatteringScale;

	SkyMaterial = Living->MakeMaterial(TEXT("M_LW_Sky"));
	SkyDome = Living->AddMesh(TEXT("SM_LW_Sky"), SkyMaterial);
	if (SkyDome)
	{
		SkyDome->SetWorldScale3D(FVector(BcsLivingSkyParts::SkyRadius / 100.0));
	}
	ApplySwitch();
}

void UBcsLivingSky::ApplySwitch()
{
	const bool bShow = IsSystemOn();
	if (SkyDome)
	{
		SkyDome->SetVisibility(bShow);
	}
	if (bShow)
	{
		return;
	}
	// The light of the level as it was. The clock goes on, weather and animals ask for it
	if (Sun)
	{
		Sun->SetWorldRotation(OldSunRotation);
		Sun->SetIntensity(OldSunIntensity);
	}
	if (SkyLight)
	{
		SkyLight->SetIntensity(OldSkyLight);
		SkyLight->SetVolumetricScatteringIntensity(OldSkyLightInFog);
	}
	if (Atmosphere)
	{
		Atmosphere->SetMieScatteringScale(OldDust);
	}
	if (Moon)
	{
		Moon->SetVisibility(false);
	}
}

void UBcsLivingSky::SetHour(double Hour)
{
	// The date may have jumped since the last picture
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
	const double Miss = FMath::Fmod(Hour - Sky.SolarHour + 36.0, 24.0) - 12.0;
	UnixTime += Miss * 3600.0;
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
}

void UBcsLivingSky::SetUnixTime(double NewUnixTime)
{
	UnixTime = NewUnixTime;
	ForgetPlace();
}

void UBcsLivingSky::ForgetPlace()
{
	LookAround();
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
}

void UBcsLivingSky::UpdateTime(float DeltaSeconds)
{
	LookAround();
	UnixTime += DeltaSeconds * TimeSpeed;
	Sky = BcsLiving::ComputeSky(UnixTime, ShipLatitude, ShipLongitude);
}

FVector UBcsLivingSky::GetWaterLight() const
{
	// At night the moon shines into the water
	const bool bMoon = Moon && Moon->IsVisible() && Sky.SunHeight < -5.0;
	return bMoon ? -Moon->GetForwardVector() : FVector(Sky.Sun.X, Sky.Sun.Y, Sky.Sun.Z);
}

void UBcsLivingSky::UpdateLights()
{
	// Every step of the sun draws all shadows again. In real time that is once in a while, in fast time every picture: larger steps
	// save that, but then the edges of the shadows visibly jump
	const double Same = LivingQuality >= 2 ? 0.9999999975 : 0.99999985;
	const auto Aim = [Same](UDirectionalLightComponent* Light, const BcsLiving::FVec3& Direction)
	{
		const FVector Down = -BcsLivingSkyParts::ToVector(Direction);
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
		const double Strength = SunIntensity * FMath::Max(Moonlight, Least) * Night * NightLight;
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

void UBcsLivingSky::UpdatePlanet()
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
}

TConstArrayView<FBcsLivingSetting> UBcsLivingSky::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::Sky);
}

FString UBcsLivingSky::GetSystemLabel() const
{
	return TEXT("Himmel");
}

double UBcsLivingSky::GetNumber(const FString& Name) const
{
	return Name == TEXT("SunHeight") ? Sky.SunHeight : Super::GetNumber(Name);
}

TArray<FString> UBcsLivingSky::GetSystemLines() const
{
	TArray<FString> Lines;
	const FDateTime Date = FDateTime::FromUnixTimestamp(static_cast<int64>(UnixTime));
	const int32 Minutes = static_cast<int32>(Sky.SolarHour * 60.0);
	Lines.Add(FString::Printf(TEXT("%02d:%02d  %s  Sonne %.0f\u00B0  Mond %.0f %%"), Minutes / 60, Minutes % 60, *Date.ToString(TEXT("%d.%m.%Y")), Sky.SunHeight, Sky.MoonLight * 100.0));
	return Lines;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarSkyDebug(
	TEXT("bcs.Sky.Debug"),
	0,
	TEXT("1 = show the state of the system and its hints on the screen."));

/** Runs an action on this system of the living world whose name contains the last argument. */
static void ForSky(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingSky&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetSkySystem());
}

static FAutoConsoleCommandWithWorldAndArgs SkyEnableCommand(TEXT("bcs.Sky.Enable"), TEXT("Switches only this system: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSky(Args, 1, World, [&Args](UBcsLivingSky& System)
		{
			System.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !System.bSystemOn);
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs SkySetCommand(TEXT("bcs.Sky.Set"), TEXT("Sets a value by its name, without a name lists them all: <Name> <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSky(Args, 2, World, [&Args](UBcsLivingSky& System)
		{
			if (Args.Num() > 1 && !System.SetNumber(Args[0], FCString::Atod(*Args[1])))
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("There is no value %s."), *Args[0]);
			}
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs SkyListCommand(TEXT("bcs.Sky.List"), TEXT("Writes the state of the system, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSky(Args, 0, World, [](UBcsLivingSky& System) { System.LogSystem(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs SkyTimeCommand(TEXT("bcs.Sky.Time"), TEXT("Sets the hour by the sun at the ship: <0-24> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSky(Args, 1, World, [&Args](UBcsLivingSky& System)
		{
			if (Args.Num() > 0)
			{
				System.SetHour(FCString::Atod(*Args[0]));
			}
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs SkySpeedCommand(TEXT("bcs.Sky.Speed"), TEXT("Game seconds per second, 0 stops the time: <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSky(Args, 1, World, [&Args](UBcsLivingSky& System)
		{
			if (Args.Num() > 0)
			{
				System.TimeSpeed = FMath::Clamp(FCString::Atod(*Args[0]), 0.0, 20000.0);
			}
		});
	}));
#endif

void UBcsLivingSky::DrawSkyDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarSkyDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7600;
	for (const TArray<FString>& Lines : { GetSystemLines(), GetHints() })
	{
		for (const FString& Line : Lines)
		{
			GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 215, 255), Line);
		}
	}
#endif
}
