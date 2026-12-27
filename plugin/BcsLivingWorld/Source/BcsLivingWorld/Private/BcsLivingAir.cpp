// Clouds and air as a system: clouds, haze and fog, mist on the water, color of the picture. It also starts the actors for rain and lightning, see BcsLivingRain.h and BcsLivingBolt.h
#include "BcsLivingAir.h"

#include "BcsLivingBolt.h"
#include "BcsLivingRain.h"
#include "BcsLivingSea.h"
#include "BcsLivingSky.h"
#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "LivingLevelParts.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraSystem.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"

namespace BcsLivingAirParts
{
	/** The mist on the water and the volumetric fog end here, cm. */
	constexpr double MistReach = 40000.0;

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

UBcsLivingAir::UBcsLivingAir()
{
	RainEffect.EffectActor = ABcsLivingRain::StaticClass();
	LightningEffect.EffectActor = ABcsLivingBolt::StaticClass();
	LightningEffect.EffectActorLifeSpan = 0.7f;
	LightningEffect.EffectLingerTime = 0.f;
}

void UBcsLivingAir::LookAround()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	CameraLocation = Living->GetCameraLocation();
	CameraRotation = Living->GetCameraRotation();
	SeaLevel = Living->GetSeaLevel();
	LivingQuality = Living->GetLivingQuality();
	Biome = Living->GetBiome();
	Weather = Living->GetWeather();
	Sky = Living->GetSky();
	SunIntensity = Living->GetSkySystem()->GetSunIntensity();
	TimeSpeed = Living->GetSkySystem()->TimeSpeed;
	Sea = Living->GetSea();
}

void UBcsLivingAir::StartAir()
{
	ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return;
	}
	UWorld* World = GetWorld();
	LookAround();
	const BcsLivingAirParts::FLook Look = BcsLivingAirParts::LookOf(Biome);
	LookWarmth = Look.Warmth;
	LookSaturation = Look.Saturation;
	LookContrast = Look.Contrast;
	LookGain = Look.Gain;

	HeightFog = BcsLivingLevel::FindInLevel<UExponentialHeightFogComponent>(World);
	if (!HeightFog)
	{
		HeightFog = NewObject<UExponentialHeightFogComponent>(GetOwner(), NAME_None, RF_Transient);
		HeightFog->SetupAttachment(GetOwner()->GetRootComponent());
		HeightFog->RegisterComponent();
	}
	OldFog.Density = HeightFog->FogDensity;
	OldFog.Falloff = HeightFog->FogHeightFalloff;
	OldFog.SecondDensity = HeightFog->SecondFogData.FogDensity;
	OldFog.SecondFalloff = HeightFog->SecondFogData.FogHeightFalloff;
	OldFog.SecondOffset = HeightFog->SecondFogData.FogHeightOffset;
	OldFog.Tint = HeightFog->SkyAtmosphereAmbientContributionColorScale;
	HeightFog->SetWorldLocation(FVector(HeightFog->GetComponentLocation().X, HeightFog->GetComponentLocation().Y, SeaLevel));
	HeightFog->bEnableVolumetricFog = LivingQuality > 0;
	HeightFog->VolumetricFogDistance = static_cast<float>(BcsLivingAirParts::MistReach);
	// The atmosphere gives the fog its color, a fixed one would glow at night. UpdateFog adds the little that is left without a moon
	BcsLivingAirParts::SetColor(HeightFog, TEXT("FogInscatteringLuminance"), FLinearColor::Black);
	BcsLivingAirParts::SetColor(HeightFog, TEXT("DirectionalInscatteringLuminance"), FLinearColor::Black);
	HeightFog->MarkRenderStateDirty();

	CloudMaterial = Living->MakeMaterial(TEXT("M_LW_Cloud"));
	Clouds = BcsLivingLevel::FindInLevel<UVolumetricCloudComponent>(World);
	if (!Clouds && CloudMaterial)
	{
		Clouds = NewObject<UVolumetricCloudComponent>(GetOwner(), NAME_None, RF_Transient);
		Clouds->SetupAttachment(GetOwner()->GetRootComponent());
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

	Grading = NewObject<UPostProcessComponent>(GetOwner(), NAME_None, RF_Transient);
	Grading->SetupAttachment(GetOwner()->GetRootComponent());
	Grading->bUnbound = true;
	Grading->Priority = 1.f;
	Grading->RegisterComponent();

	MistMaterial = Living->MakeMaterial(TEXT("M_LW_Mist"));
	MistMesh = Living->AddMesh(TEXT("SM_LW_Mist"), MistMaterial);
	if (MistMesh)
	{
		MistMesh->SetVisibility(false);
	}

	NinjaDrops = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/FluidNinjaLive/OutputNiagara/PassiveDecorSystems/NS_PASSIVE_Rain_Translucent.NS_PASSIVE_Rain_Translucent"), nullptr, LOAD_NoWarn | LOAD_Quiet);
#if WITH_EDITORONLY_DATA
	// The editor would compile it when it starts, in the middle of the game
	if (NinjaDrops && NinjaDrops->RequestCompile(false))
	{
		NinjaDrops->WaitForCompilationComplete(true, false);
	}
#endif
	ApplySwitch();
}

void UBcsLivingAir::StopAir()
{
	BcsLivingEffects::Stop(Rain.Get(), 0.f);
	Rain = nullptr;
}

void UBcsLivingAir::ApplySwitch()
{
	const bool bShow = IsSystemOn();
	if (Clouds && CloudMaterial)
	{
		Clouds->SetMaterial(bShow ? static_cast<UMaterialInterface*>(CloudMaterial) : OldCloudMaterial.Get());
	}
	if (Grading)
	{
		Grading->bEnabled = bShow;
	}
	if (bShow)
	{
		// Draws the fog again, whatever it was before
		LastFog = LastHaze = LastGlow = -1.0;
		return;
	}
	if (MistMesh)
	{
		MistMesh->SetVisibility(false);
	}
	if (HeightFog)
	{
		HeightFog->FogDensity = OldFog.Density;
		HeightFog->FogHeightFalloff = OldFog.Falloff;
		HeightFog->SecondFogData.FogDensity = OldFog.SecondDensity;
		HeightFog->SecondFogData.FogHeightFalloff = OldFog.SecondFalloff;
		HeightFog->SecondFogData.FogHeightOffset = OldFog.SecondOffset;
		HeightFog->SkyAtmosphereAmbientContributionColorScale = OldFog.Tint;
		HeightFog->MarkRenderStateDirty();
	}
	StopAir();
}

void UBcsLivingAir::ApplyQuality()
{
	LivingQuality = GetLivingWorld()->GetLivingQuality();
	if (Clouds)
	{
		// The clouds are the most expensive part of the picture
		const float Samples[] = { 0.45f, 0.7f, 1.f, 1.6f };
		Clouds->SetViewSampleCountScale(Samples[LivingQuality]);
		Clouds->SetShadowViewSampleCountScale(Samples[LivingQuality]);
	}
	if (HeightFog)
	{
		// The lowest level does without the fog that has a shape, that is the mist over the water
		HeightFog->SetVolumetricFog(LivingQuality > 0);
	}
}

void UBcsLivingAir::UpdateAir(float DeltaSeconds)
{
	LookAround();
	UpdateClouds(DeltaSeconds);
	UpdateFog();
	UpdateMist(DeltaSeconds);
	UpdateGrading();
	UpdateLightning();
	UpdateRain();
}

void UBcsLivingAir::UpdateClouds(float DeltaSeconds)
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
	const FVector Origin = GetLivingWorld()->GetMaterialOrigin();
	const auto Offset = [&](double Tile, double Factor, double Z)
	{
		return FLinearColor(
			static_cast<float>(BcsLiving::Wrap(Origin.X - CloudShift.X * Factor, Tile) / Tile),
			static_cast<float>(BcsLiving::Wrap(Origin.Y - CloudShift.Y * Factor, Tile) / Tile),
			static_cast<float>(Z), static_cast<float>(1.0 / Tile));
	};
	ABcsLivingWorldActor::SetMaterialOrigin(*CloudMaterial, Origin);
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

void UBcsLivingAir::UpdateFog()
{
	if (!HeightFog)
	{
		return;
	}
	// How far one can see in km, first through the wide haze, then through fog that lies on the water
	const double HazeSight = SightRange * FMath::Min3(BcsLiving::Mix(75.0, 14.0, Weather.Haze), 60.0 / (1.0 + 7.0 * Weather.Rain), 60.0 / (1.0 + 30.0 * Weather.Snow));
	const double Morning = Sky.SunHeight > -4.0 && Sky.SunHeight < 12.0 ? 0.045 : 0.0;
	const double FogAmount = FMath::Max(Weather.Fog, Morning * (1.0 - BcsLiving::Smooth(4.0, 9.0, Weather.Wind)));
	const double FogSight = SightRange * 0.17 / FMath::Max(FogAmount * FogAmount, 0.0001);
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
		BcsLivingAirParts::SetColor(HeightFog, TEXT("FogInscatteringLuminance"), FLinearColor(0.34f, 0.48f, 0.72f) * static_cast<float>(Glow));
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

void UBcsLivingAir::UpdateMist(float DeltaSeconds)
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
	MistWanted = Low * FMath::Max3(0.8 * Weather.Fog, 0.9 * Morning * Calm, Spray);
	const double Amount = SeaMist * MistWanted;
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
	const double Reach = BcsLivingAirParts::MistReach;
	const double Rise = BcsLiving::Mix(420.0, 900.0, FMath::Max(Weather.Fog, BcsLiving::Smooth(10.0, 24.0, Weather.Wind)));
	MistMesh->SetWorldLocation(FVector(CameraLocation.X, CameraLocation.Y, SeaLevel - 300.0));
	MistMesh->SetWorldScale3D(FVector(Reach / 50.0, Reach / 50.0, (Rise * 5.0 + 300.0) / 100.0));
	const FVector Origin = GetLivingWorld()->GetMaterialOrigin();
	ABcsLivingWorldActor::SetMaterialOrigin(*MistMaterial, Origin);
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

void UBcsLivingAir::UpdateGrading()
{
	if (!Grading)
	{
		return;
	}
	const BcsLivingAirParts::FLook Wanted = BcsLivingAirParts::LookOf(Biome);
	const double T = FMath::Min(1.0, GetWorld()->GetDeltaSeconds() * 0.4);
	LookWarmth = BcsLiving::Mix(LookWarmth, Wanted.Warmth, T);
	LookSaturation = BcsLiving::Mix(LookSaturation, Wanted.Saturation, T);
	LookContrast = BcsLiving::Mix(LookContrast, Wanted.Contrast, T);
	LookGain = FMath::Lerp(LookGain, Wanted.Gain, T);

	const double Gray = BcsLiving::Smooth(0.55, 1.0, Weather.Clouds);
	const double Rough = BcsLiving::Smooth(12.0, 24.0, Weather.Wind) * Gray;
	const double Night = 1.0 - BcsLiving::Smooth(-10.0, -1.0, Sky.SunHeight);
	const double Golden = BcsLiving::Smooth(-6.0, 1.0, Sky.SunHeight) * (1.0 - BcsLiving::Smooth(4.0, 16.0, Sky.SunHeight)) * (1.0 - 0.7 * Gray);
	const double Dust = BcsLiving::Smooth(0.5, 1.0, Weather.Haze) * (1.0 - Gray);
	// With the sun just below the horizon the atmosphere of the engine turns more purple than a real one
	const double Dusk = BcsLiving::Smooth(-10.0, -4.0, Sky.SunHeight) * (1.0 - BcsLiving::Smooth(-1.0, 3.0, Sky.SunHeight));

	FPostProcessSettings& S = Grading->Settings;
	S.bOverride_WhiteTemp = true;
	S.WhiteTemp = static_cast<float>(6500.0 + LookWarmth * (1.0 - 0.6 * Night) - 260.0 * Gray - 200.0 * Rough - 520.0 * Night + 160.0 * Golden + 500.0 * Dust + 400.0 * Weather.Thunder * (1.0 - Night));
	S.bOverride_ColorSaturation = true;
	const double Saturation = LookSaturation * (1.0 - 0.2 * Gray) * (1.0 - 0.3 * Rough) * (1.0 - 0.15 * Weather.Thunder) * (1.0 - 0.2 * Night) * (1.0 - 0.25 * Dusk) * (1.0 - 0.14 * Weather.Fog) * (1.0 + 0.03 * Golden);
	S.ColorSaturation = FVector4(1.0, 1.0, 1.0, Saturation);
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.0, 1.0, 1.0, LookContrast * (1.0 + 0.05 * Rough) * (1.0 - 0.05 * Weather.Fog));
	S.bOverride_ColorGain = true;
	const FVector Storm = FMath::Lerp(LookGain, FVector(0.96, 1.0, 1.01), Rough);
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
	Grading->BlendWeight = static_cast<float>(GradingStrength);
}

void UBcsLivingAir::UpdateRain()
{
	const bool bWanted = FMath::Max(Weather.Rain, Weather.Snow) > 0.02;
	if (!bWanted)
	{
		// What falls already falls on for the linger time
		BcsLivingEffects::Stop(Rain.Get(), RainEffect.EffectLingerTime);
		Rain = nullptr;
		return;
	}
	if (!Rain.IsValid())
	{
		Rain = BcsLivingEffects::Spawn(GetWorld(), RainEffect, FTransform(CameraLocation), GetOwner());
	}
	if (Rain.IsValid())
	{
		// Rain is only there where somebody looks
		Rain->SetActorLocation(CameraLocation);
	}
}

void UBcsLivingAir::Strike()
{
	const double Angle = FMath::FRand() * UE_DOUBLE_TWO_PI;
	const double Distance = FMath::FRandRange(250000.0, 1100000.0);
	StrikeAt(FVector(CameraLocation.X + FMath::Cos(Angle) * Distance, CameraLocation.Y + FMath::Sin(Angle) * Distance, SeaLevel));
}

void UBcsLivingAir::StrikeAt(FVector Location)
{
	if (!IsSystemOn())
	{
		return;
	}
	// The cloud above lights up as well
	FlashLocation = FVector(Location.X, Location.Y, SeaLevel + 120000.0);
	FlashStart = GetWorld()->GetTimeSeconds();
	BcsLivingEffects::Spawn(GetWorld(), LightningEffect, FTransform(FRotator(0.0, FMath::FRand() * 360.0, 0.0), Location), GetOwner());
}

void UBcsLivingAir::UpdateLightning()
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
}

TConstArrayView<FBcsLivingSetting> UBcsLivingAir::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::Air);
}

FString UBcsLivingAir::GetSystemLabel() const
{
	return TEXT("Wolken und Luft");
}

double UBcsLivingAir::GetNumber(const FString& Name) const
{
	if (Name == TEXT("Mist"))
	{
		return MistWanted;
	}
	if (Name == TEXT("NinjaRain"))
	{
		return NinjaDrops && LivingQuality > 0 ? 1.0 : 0.0;
	}
	return Super::GetNumber(Name);
}

TArray<FString> UBcsLivingAir::GetSystemLines() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Wolken %s, Nebel %s, Regen %s"), CloudMaterial ? TEXT("an") : TEXT("fehlen"), MistMesh && MistMesh->IsVisible() ? TEXT("auf dem Wasser") : TEXT("keiner auf dem Wasser"), Rain.IsValid() ? *Rain->GetName() : TEXT("keiner")));
	return Lines;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarAirDebug(
	TEXT("bcs.Air.Debug"),
	0,
	TEXT("1 = show the state of the system and its hints on the screen."));

/** Runs an action on this system of the living world whose name contains the last argument. */
static void ForAir(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingAir&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetAirSystem());
}

static FAutoConsoleCommandWithWorldAndArgs AirEnableCommand(TEXT("bcs.Air.Enable"), TEXT("Switches only this system: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForAir(Args, 1, World, [&Args](UBcsLivingAir& System)
		{
			System.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !System.bSystemOn);
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs AirSetCommand(TEXT("bcs.Air.Set"), TEXT("Sets a value by its name, without a name lists them all: <Name> <number> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForAir(Args, 2, World, [&Args](UBcsLivingAir& System)
		{
			if (Args.Num() > 1 && !System.SetNumber(Args[0], FCString::Atod(*Args[1])))
			{
				UE_LOG(LogBcsLivingWorld, Warning, TEXT("There is no value %s."), *Args[0]);
			}
			System.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs AirListCommand(TEXT("bcs.Air.List"), TEXT("Writes the state of the system, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForAir(Args, 0, World, [](UBcsLivingAir& System) { System.LogSystem(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs AirLightningCommand(TEXT("bcs.Air.Lightning"), TEXT("Lightning near the ship. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForAir(Args, 0, World, [](UBcsLivingAir& System)
		{
			System.Strike();
		});
	}));
#endif

void UBcsLivingAir::DrawAirDebug() const
{
#if !UE_BUILD_SHIPPING
	if (CVarAirDebug.GetValueOnGameThread() == 0 || !GEngine)
	{
		return;
	}
	int32 Key = 7640;
	for (const TArray<FString>& Lines : { GetSystemLines(), GetHints() })
	{
		for (const FString& Line : Lines)
		{
			GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(150, 215, 255), Line);
		}
	}
#endif
}
