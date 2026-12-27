// The sea: waves by wind and open water, the drawn surface and the coupling to the Water plugin
#include "BcsLivingSea.h"

#include "BcsLivingWorldActor.h"
#include "BcsLivingWorldLog.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/LargeWorldRenderPosition.h"
#include "EngineUtils.h"
#include "GerstnerWaterWaves.h"
#include "HAL/IConsoleManager.h"
#include "LivingSettingTexts.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UnrealType.h"
#include "WaterBodyComponent.h"
#include "WaterWaves.h"

namespace BcsLivingSea
{
	/** The grid jumps in steps, in between it stands still under the camera. */
	constexpr double GridStep = 1600.0;
	/** How far the grid may move away from its component. */
	constexpr double ComponentStep = 200000.0;
	/** Seconds until the pattern of the small waves repeats, see WATER in scripts/living-world/textures.mjs. */
	constexpr double SmallWaveLoop = 8.0;

	/** Color of the water: how fast it swallows red, green and blue (1/m) and which color deep water has, as the share of the light that comes back. */
	struct FWaterColor
	{
		FVector Absorption;
		FVector Deep;
	};
	FWaterColor ColorOf(BcsLiving::EBiome Biome)
	{
		switch (Biome)
		{
		case BcsLiving::EBiome::Atoll: return { FVector(0.34, 0.045, 0.018), FVector(0.012, 0.090, 0.211) };
		case BcsLiving::EBiome::Rainforest: return { FVector(0.36, 0.065, 0.045), FVector(0.015, 0.095, 0.147) };
		case BcsLiving::EBiome::Mediterranean: return { FVector(0.36, 0.055, 0.022), FVector(0.009, 0.058, 0.166) };
		case BcsLiving::EBiome::Desert: return { FVector(0.36, 0.055, 0.035), FVector(0.014, 0.084, 0.154) };
		case BcsLiving::EBiome::Temperate: return { FVector(0.42, 0.13, 0.17), FVector(0.030, 0.083, 0.085) };
		case BcsLiving::EBiome::Atlantic: return { FVector(0.40, 0.09, 0.085), FVector(0.015, 0.065, 0.105) };
		case BcsLiving::EBiome::EastAsia: return { FVector(0.39, 0.09, 0.08), FVector(0.017, 0.071, 0.107) };
		case BcsLiving::EBiome::Boreal: return { FVector(0.42, 0.12, 0.12), FVector(0.013, 0.049, 0.068) };
		case BcsLiving::EBiome::Polar: return { FVector(0.38, 0.07, 0.045), FVector(0.015, 0.071, 0.126) };
		case BcsLiving::EBiome::Tundra: return { FVector(0.40, 0.09, 0.08), FVector(0.014, 0.060, 0.092) };
		default: return { FVector(0.40, 0.09, 0.08), FVector(0.017, 0.069, 0.107) };
		}
	}

	/** From where the wind comes in degrees to where it goes in radians, and back. */
	double ToDirection(double From)
	{
		return BcsLiving::Wrap((From + 180.0) * BcsLiving::DegToRad, BcsLiving::TwoPi);
	}
	double ToFrom(double Direction)
	{
		return BcsLiving::Wrap(Direction / BcsLiving::DegToRad + 180.0, 360.0);
	}

	/**
	 * The Water plugin counts places from the middle of a tile of the engine, 21 km wide, and the drawn sea counts from the origin of the world.
	 * Both only meet when every wave fits into the tile a whole number of times. That changes a wave by less than a percent.
	 */
	FVector2D VectorOf(const BcsLiving::FWave& Shape)
	{
		const double Step = BcsLiving::TwoPi / FLargeWorldRenderScalar::GetTileSize();
		const double Number = BcsLiving::TwoPi / Shape.Length;
		return FVector2D(FMath::RoundToDouble(Shape.DirectionX * Number / Step), FMath::RoundToDouble(Shape.DirectionY * Number / Step)) * Step;
	}

	/**
	 * Hands the waves to the Water plugin, so ships float on exactly the sea that is drawn. Written straight into the list: a generator of
	 * its own would need functions that not every engine version exports.
	 */
	void Fill(UGerstnerWaterWaves& Asset, const std::vector<BcsLiving::FWave>& Shapes)
	{
		TArray<FGerstnerWave>& List = const_cast<TArray<FGerstnerWave>&>(Asset.GetGerstnerWaves());
		List.SetNum(static_cast<int32>(Shapes.size()));
		float Highest = 0.f;
		for (int32 Index = 0; Index < List.Num(); ++Index)
		{
			const BcsLiving::FWave& Shape = Shapes[static_cast<size_t>(Index)];
			FGerstnerWave& Wave = List[Index];
			const FVector2D Vector = VectorOf(Shape);
			const double Number = Vector.Size();
			Wave.Direction = FVector(Vector.X / Number, Vector.Y / Number, 0.0);
			Wave.WaveLength = static_cast<float>(BcsLiving::TwoPi / Number);
			Wave.Amplitude = static_cast<float>(FMath::Max(Shape.Amplitude, 0.01));
			Wave.Steepness = 0.f;
			Wave.WaveVector = Vector;
			Wave.WaveSpeed = static_cast<float>(FMath::Sqrt(Number * 980.0));
			Wave.WKA = static_cast<float>(Number * Shape.Amplitude);
			Wave.Q = 0.f;
			Wave.PhaseOffset = 0.f;
			Highest += Wave.Amplitude;
		}
		if (const FFloatProperty* Property = FindFProperty<FFloatProperty>(UGerstnerWaterWaves::StaticClass(), TEXT("MaxWaveHeight")))
		{
			Property->SetPropertyValue_InContainer(&Asset, Highest);
		}
	}
}

void UBcsLivingSea::StartSea()
{
	ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return;
	}
	const BcsLivingSea::FWaterColor Color = BcsLivingSea::ColorOf(Living->GetBiome());
	Absorption = Color.Absorption;
	DeepColor = Color.Deep;
	FindWind(SeaWind, SeaWindDirection);
	UpdateFetch();
	UpdateWaves(true);
	SeaMaterial = Living->MakeMaterial(TEXT("M_LW_Ocean"));
	if (SeaMaterial && Living->LoadMesh(TEXT("SM_LW_Ocean")))
	{
		for (int32 Index = 0; Index < 8; ++Index)
		{
			if (UStaticMeshComponent* Part = Living->AddMesh(TEXT("SM_LW_Ocean"), SeaMaterial))
			{
				Part->SetWorldRotation(FRotator(0.0, Index * 45.0, 0.0));
				// Room for the way the material moves it
				Part->SetBoundsScale(1.03f);
				Part->SetVisibility(false);
				SeaMeshes.Add(Part);
			}
		}
	}
	ApplySwitch();
}

void UBcsLivingSea::StopSea()
{
	ShowSea(false);
}

void UBcsLivingSea::ApplySwitch()
{
	ShowSea(IsSystemOn());
}

void UBcsLivingSea::ForgetPlace()
{
	NextFetch = NextWaves = 0.0;
}

void UBcsLivingSea::SkipRise()
{
	double Direction = 0.0;
	FindWind(SeaWind, Direction);
}

void UBcsLivingSea::ShowSea(bool bShow)
{
	const bool bWanted = bShow && SeaMeshes.Num() > 0;
	if (bWanted == bSeaVisible)
	{
		return;
	}
	bSeaVisible = bWanted;
	for (UStaticMeshComponent* Part : SeaMeshes)
	{
		if (Part)
		{
			Part->SetVisibility(bWanted);
		}
	}
	if (!bWanted)
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& Hidden : HiddenWater)
		{
			if (Hidden.IsValid())
			{
				Hidden->SetVisibility(true);
			}
		}
		HiddenWater.Reset();
		if (WaterBody.IsValid() && SeaWaveAsset && OldWaves)
		{
			SetWavesOfWater(OldWaves);
		}
		// Taken again when the sea comes back
		WaterBody = nullptr;
		return;
	}
	TakeWater();
	NextWater = GetWorld()->GetTimeSeconds() + 2.0;
	if (!WaterBody.IsValid())
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("No ocean of the Water plugin in this level yet. Until one arrives the sea is drawn, but nothing floats on its waves."));
	}
}

void UBcsLivingSea::TakeWater()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TArray<UPrimitiveComponent*> Parts;
		It->GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* Part : Parts)
		{
			// Only the drawn surface goes, floating, zones and the view below water stay as they are
			if (Part->IsVisible() && Part->GetClass()->GetFName() == FName(TEXT("WaterMeshComponent")))
			{
				Part->SetVisibility(false);
				HiddenWater.Add(Part);
			}
		}
	}
	if (WaterBody.IsValid())
	{
		return;
	}
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (!ABcsLivingWorldActor::IsOcean(*It))
		{
			continue;
		}
		WaterBody = *It;
		const FObjectPropertyBase* Property = FindFProperty<FObjectPropertyBase>(It->GetClass(), TEXT("WaterWaves"));
		OldWaves = Property ? Cast<UWaterWavesBase>(Property->GetObjectPropertyValue_InContainer(*It)) : nullptr;
		SeaWaveAsset = NewObject<UGerstnerWaterWaves>(this);
		UpdateWaves(true);
		SetWavesOfWater(SeaWaveAsset);
		break;
	}
}

void UBcsLivingSea::SetWavesOfWater(UWaterWavesBase* Waves)
{
	AActor* Body = WaterBody.Get();
	UFunction* Function = Body ? Body->FindFunction(FName(TEXT("SetWaterWaves"))) : nullptr;
	struct
	{
		UWaterWavesBase* InWaterWaves;
	} Parameters = { Waves };
	if (!Function || Function->ParmsSize != sizeof(Parameters))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("The ocean does not take waves in this engine version. Ships float on the old waves."));
		return;
	}
	Body->ProcessEvent(Function, &Parameters);
}

void UBcsLivingSea::UpdateFetch()
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	// Three looks into the wind. Behind land the sea is calm, on the open ocean it has room to grow
	double Sum = 0.0;
	double Total = 0.0;
	for (int32 Look = -1; Look <= 1; ++Look)
	{
		const double Angle = SeaWindDirection + UE_DOUBLE_PI + Look * 0.45;
		const FVector Into(FMath::Cos(Angle), FMath::Sin(Angle), 0.0);
		double Free = 0.4;
		for (double Kilometers = 0.4; Kilometers < 400.0; Kilometers *= 1.35)
		{
			Free = Kilometers;
			if (Living->IsLand(Living->GetShipLocation() + Into * Kilometers * 100000.0))
			{
				break;
			}
		}
		const double Weight = Look == 0 ? 2.0 : 1.0;
		Sum += FMath::Loge(Free) * Weight;
		Total += Weight;
	}
	const double Found = FMath::Exp(Sum / Total);
	Fetch = NextFetch > 0.0 ? FMath::Lerp(Fetch, Found, 0.25) : Found;
}

std::vector<BcsLiving::FWave> UBcsLivingSea::MakeWaves(double Scale) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	const BcsLiving::EBiome Biome = Living->GetBiome();
	const double Open = BcsLiving::Smooth(15.0, 220.0, Fetch);
	const double Swell = Open * (Biome == BcsLiving::EBiome::Mediterranean || Biome == BcsLiving::EBiome::Temperate || Biome == BcsLiving::EBiome::Desert ? 0.35 : 1.1);
	// The swell comes from far away and hardly follows the wind here
	const double SwellDirection = BcsLiving::Wrap(1.2 + 2.0 * BcsLiving::Noise(Living->GetShipLatitude() * 0.05, Living->GetShipLongitude() * 0.05, Living->GetUnixTime() / 400000.0, 9), BcsLiving::TwoPi);
	return BcsLiving::ComputeWaves(SeaWind, SeaWindDirection, Fetch, Swell, SwellDirection, Scale);
}

void UBcsLivingSea::UpdateWaves(bool bNow)
{
	const std::vector<BcsLiving::FWave> WaveShapes = MakeWaves(Mixed(WaveScale, &FBcsSeaOverride::bSetWaveScale, &FBcsSeaOverride::WaveScale));
	const TArray<FGerstnerWave>* Computed = nullptr;
	if (UGerstnerWaterWaves* Asset = Cast<UGerstnerWaterWaves>(SeaWaveAsset))
	{
		BcsLivingSea::Fill(*Asset, WaveShapes);
		Computed = &Asset->GetGerstnerWaves();
	}
	const TArray<FSeaWave> Before = MoveTemp(SeaWaves);
	SeaWaves.Reset();
	for (int32 Index = 0; Index < static_cast<int32>(WaveShapes.size()); ++Index)
	{
		const BcsLiving::FWave& Shape = WaveShapes[static_cast<size_t>(Index)];
		FSeaWave Wave;
		Wave.Vector = BcsLivingSea::VectorOf(Shape);
		Wave.Speed = FMath::Sqrt(Wave.Vector.Size() * -GetWorld()->GetGravityZ());
		if (Computed && Computed->Num() == static_cast<int32>(WaveShapes.size()))
		{
			// Exactly the rounded numbers the ships float with
			Wave.Vector = (*Computed)[Index].WaveVector;
			Wave.Speed = (*Computed)[Index].WaveSpeed;
		}
		Wave.Wanted = Shape.Amplitude;
		Wave.Amplitude = bNow ? Shape.Amplitude : 0.0;
		for (const FSeaWave& Old : Before)
		{
			if (!bNow && Old.Vector.Equals(Wave.Vector, 1e-9))
			{
				Wave.Amplitude = Old.Amplitude;
				break;
			}
		}
		SeaWaves.Add(Wave);
	}
	WaveHeight = BcsLiving::HeightOf(WaveShapes);
}

void UBcsLivingSea::UpdateSea(float DeltaSeconds)
{
	ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!Living)
	{
		return;
	}
	ApplySwitch();
	const double Now = GetWorld()->GetTimeSeconds();
	double WindSpeed = 0.0;
	double WindDirection = 0.0;
	FindWind(WindSpeed, WindDirection);
	// The sea needs a moment to rise and to calm down
	const double Lazy = 1.0 - FMath::Exp(-DeltaSeconds / (bWindFromWeather && Living->GetWeatherMode() == EBcsLivingWeather::Auto ? 30.0 : 9.0));
	SeaWind = FMath::Lerp(SeaWind, WindSpeed, Lazy);
	SeaWindDirection = BcsLiving::Wrap(SeaWindDirection + std::remainder(WindDirection - SeaWindDirection, BcsLiving::TwoPi) * Lazy, BcsLiving::TwoPi);
	if (Now >= NextFetch)
	{
		UpdateFetch();
		NextFetch = Now + 2.0;
	}
	if (Now >= NextWaves)
	{
		UpdateWaves(false);
		NextWaves = Now + 0.5;
	}
	if (bSeaVisible && Now >= NextWater)
	{
		// Parts of a large world arrive later, the water of the level among them
		TakeWater();
		NextWater = Now + (Now < 60.0 ? 2.0 : 10.0);
	}
	const double Ease = 1.0 - FMath::Exp(-DeltaSeconds * 5.0);
	for (FSeaWave& Wave : SeaWaves)
	{
		Wave.Amplitude = FMath::Lerp(Wave.Amplitude, Wave.Wanted, Ease);
	}
	SeaTime = Now;
	if (const UWaterBodyComponent* Water = WaterBody.IsValid() ? WaterBody->FindComponentByClass<UWaterBodyComponent>() : nullptr)
	{
		SeaTime = Water->GetWaveReferenceTime();
	}
	if (!bSeaVisible || !SeaMaterial)
	{
		return;
	}

	const BcsLiving::FWeather& Weather = Living->GetWeather();
	const FVector Camera = Living->GetCameraLocation();
	const FVector Center(FMath::RoundToDouble(Camera.X / BcsLivingSea::GridStep) * BcsLivingSea::GridStep, FMath::RoundToDouble(Camera.Y / BcsLivingSea::GridStep) * BcsLivingSea::GridStep, Living->GetSeaLevel());
	// The material moves the grid. The component only follows when the way gets long: every step of it costs a new entry in the scene
	if (FVector::DistSquared2D(Center, GridCenter) > FMath::Square(BcsLivingSea::ComponentStep) || !FMath::IsNearlyEqual(Center.Z, GridCenter.Z))
	{
		GridCenter = Center;
		for (UStaticMeshComponent* Part : SeaMeshes)
		{
			Part->SetWorldLocation(Center);
			// Otherwise the step would look like a very fast sea to the motion blur
			Part->MarkRenderStateDirty();
		}
	}

	const FVector Origin = Living->GetMaterialOrigin();
	ABcsLivingWorldActor::SetMaterialOrigin(*SeaMaterial, Origin);
	SeaMaterial->SetVectorParameterValue(TEXT("GridShift"), FLinearColor(Center - GridCenter));
	SeaMaterial->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(Living->GetWaterLight()));
	SeaMaterial->SetScalarParameterValue(TEXT("FoamAmount"), static_cast<float>(Mixed(FoamAmount, &FBcsSeaOverride::bSetFoamAmount, &FBcsSeaOverride::FoamAmount)));
	double Slope = 0.0;
	for (int32 Index = 0; Index < BcsLiving::WaveSlots; ++Index)
	{
		FLinearColor Value(0.001f, 0.f, 0.f, 0.f);
		if (SeaWaves.IsValidIndex(Index))
		{
			const FSeaWave& Wave = SeaWaves[Index];
			const double Phase = std::remainder(Origin.X * Wave.Vector.X + Origin.Y * Wave.Vector.Y - Wave.Speed * SeaTime, BcsLiving::TwoPi);
			Value = FLinearColor(static_cast<float>(Wave.Vector.X), static_cast<float>(Wave.Vector.Y), static_cast<float>(Wave.Amplitude), static_cast<float>(Phase));
			Slope += Wave.Amplitude * Wave.Vector.Size();
		}
		SeaMaterial->SetVectorParameterValue(FName(TEXT("Wave"), Index + 1), Value);
	}
	// Three layers of small waves: size of the pattern, its place and where it is in its loop
	const double Tiles[] = { 1600.0, 610.0, 5300.0 };
	const double Turns[] = { 0.35, -0.6, 0.05 };
	const double Speeds[] = { 1.0, 1.55, 0.56 };
	const FName LayerNames[] = { TEXT("SmallA"), TEXT("SmallB"), TEXT("SmallC") };
	const FName TurnNames[] = { TEXT("TurnA"), TEXT("TurnB"), TEXT("TurnC") };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const double C = FMath::Cos(Turns[Index]);
		const double S = FMath::Sin(Turns[Index]);
		const double X = Origin.X * C + Origin.Y * S;
		const double Y = -Origin.X * S + Origin.Y * C;
		SeaMaterial->SetVectorParameterValue(LayerNames[Index], FLinearColor(
			static_cast<float>(BcsLiving::Wrap(X, Tiles[Index]) / Tiles[Index]), static_cast<float>(BcsLiving::Wrap(Y, Tiles[Index]) / Tiles[Index]),
			static_cast<float>(1.0 / Tiles[Index]), static_cast<float>(BcsLiving::Wrap(SeaTime * Speeds[Index], BcsLivingSea::SmallWaveLoop) / BcsLivingSea::SmallWaveLoop)));
		SeaMaterial->SetVectorParameterValue(TurnNames[Index], FLinearColor(static_cast<float>(C), static_cast<float>(S), 0.f, 0.f));
	}
	const FVector2D Wind(FMath::Cos(SeaWindDirection), FMath::Sin(SeaWindDirection));
	const double FoamTile = 2400.0;
	const FVector2D Drift = Wind * (SeaWind * 3.0) * SeaTime;
	SeaMaterial->SetVectorParameterValue(TEXT("FoamOffset"), FLinearColor(static_cast<float>(BcsLiving::Wrap(Origin.X - Drift.X, FoamTile * 16.0) / FoamTile), static_cast<float>(BcsLiving::Wrap(Origin.Y - Drift.Y, FoamTile * 16.0) / FoamTile), static_cast<float>(1.0 / FoamTile), 0.f));
	// Crests lean over the more, the steeper the sea is, but never so far that the surface folds
	const double Chop = FMath::Min(1.15, 0.92 / FMath::Max(Slope, 0.05));
	const double Shelter = BcsLiving::Smooth(0.2, 6.0, Fetch);
	SeaMaterial->SetVectorParameterValue(TEXT("SeaState"), FLinearColor(static_cast<float>(SeaWind), static_cast<float>(Chop), static_cast<float>(Weather.Rain), static_cast<float>(BcsLiving::Mix(0.55, 1.0, Shelter))));
	SeaMaterial->SetVectorParameterValue(TEXT("WindDirection"), FLinearColor(static_cast<float>(Wind.X), static_cast<float>(Wind.Y), static_cast<float>(SeaTime), 0.f));

	const BcsLiving::EBiome Biome = Living->GetBiome();
	BcsLivingSea::FWaterColor Wanted = BcsLivingSea::ColorOf(Biome);
	// The regions have the color of their coasts. Far out nothing floats in the water any more, there it is deep blue
	const bool bWarm = Biome != BcsLiving::EBiome::Boreal && Biome != BcsLiving::EBiome::Polar && Biome != BcsLiving::EBiome::Tundra && Biome != BcsLiving::EBiome::Temperate;
	const double Offshore = 0.85 * BcsLiving::Smooth(25.0, 220.0, Fetch);
	Wanted.Deep = FMath::Lerp(Wanted.Deep, bWarm ? FVector(0.008, 0.042, 0.105) : FVector(0.009, 0.046, 0.076), Offshore);
	Wanted.Absorption = FMath::Lerp(Wanted.Absorption, FVector(0.36, 0.06, 0.03), Offshore);
	const double T = FMath::Min(1.0, DeltaSeconds * 0.3);
	Absorption = FMath::Lerp(Absorption, Wanted.Absorption, T);
	DeepColor = FMath::Lerp(DeepColor, Wanted.Deep, T);
	SeaMaterial->SetVectorParameterValue(TEXT("Absorption"), FLinearColor(Absorption));
	// Under a closed cloud cover the sea turns grey, in a storm it is as dark as lead
	const double Dull = 0.75 * BcsLiving::Smooth(0.6, 0.95, Weather.Clouds);
	const FVector Grey = FVector(0.72, 1.06, 1.22) * ((DeepColor.X + DeepColor.Y + DeepColor.Z) * 0.25);
	const FVector Deep = FMath::Lerp(DeepColor, Grey, Dull) * BcsLiving::Mix(1.0, 0.7, BcsLiving::Smooth(0.5, 1.0, Weather.Rain));
	// Deep water shows scattering / (scattering + absorption), so this is the scattering that gives exactly this color
	const auto Scatter = [](double Share, double Absorb) { return static_cast<float>(Absorb * Share / (1.0 - Share)); };
	SeaMaterial->SetVectorParameterValue(TEXT("Scattering"), FLinearColor(Scatter(Deep.X, Absorption.X), Scatter(Deep.Y, Absorption.Y), Scatter(Deep.Z, Absorption.Z)));
}

double UBcsLivingSea::GetSeaHeight(FVector Location) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	double Height = Living ? Living->GetSeaLevel() : 0.0;
	for (const FSeaWave& Wave : SeaWaves)
	{
		Height += Wave.Amplitude * FMath::Cos(std::remainder(Location.X * Wave.Vector.X + Location.Y * Wave.Vector.Y - Wave.Speed * SeaTime, BcsLiving::TwoPi));
	}
	return Height;
}

void UBcsLivingSea::LogSeaCheck() const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (!bSeaVisible)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check: the sea is off, the water of the level is drawn and carries the ships."));
		return;
	}
	if (!SeaWaveAsset || !Living)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check: the Water plugin does not use these waves."));
		return;
	}
	double Worst = 0.0;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FVector Place = Living->GetShipLocation() + FVector(FMath::Cos(Index * 0.785), FMath::Sin(Index * 0.785), 0.0) * 2500.0;
		FVector Normal = FVector::UpVector;
		const double Floating = SeaWaveAsset->GetWaveHeightAtPosition(Place, 100000.f, static_cast<float>(SeaTime), Normal);
		const double Drawn = GetSeaHeight(Place) - Living->GetSeaLevel();
		Worst = FMath::Max(Worst, FMath::Abs(Floating - Drawn));
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check %d: drawn %.0f cm, floating %.0f cm"), Index, Drawn, Floating);
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check: largest difference %.0f cm at waves of %.1f m."), Worst, WaveHeight);
}

double UBcsLivingSea::Mixed(double Own, bool FBcsSeaOverride::* bSet, double FBcsSeaOverride::* Value) const
{
	std::vector<BcsLiving::FWish> Wishes;
	for (const FNamedOverride& Override : Overrides)
	{
		if (Override.Values.*bSet)
		{
			Wishes.push_back({ Override.Values.*Value, Override.Values.Weight, Override.Values.Priority });
		}
	}
	return BcsLiving::MixWishes(Own, Wishes);
}

void UBcsLivingSea::FindWind(double& OutSpeed, double& OutDirection) const
{
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	const bool bWeather = bWindFromWeather && Living;
	OutSpeed = bWeather ? Living->GetWeather().Wind : OwnWindSpeed;
	OutDirection = bWeather ? Living->GetWeather().WindDirection : BcsLivingSea::ToDirection(OwnWindFrom);
	std::vector<BcsLiving::FWish> North;
	std::vector<BcsLiving::FWish> East;
	for (const FNamedOverride& Override : Overrides)
	{
		if (Override.Values.bSetWind)
		{
			const double Direction = BcsLivingSea::ToDirection(Override.Values.WindFrom);
			North.push_back({ FMath::Cos(Direction), Override.Values.Weight, Override.Values.Priority });
			East.push_back({ FMath::Sin(Direction), Override.Values.Weight, Override.Values.Priority });
		}
	}
	if (North.empty())
	{
		return;
	}
	OutSpeed = Mixed(OutSpeed, &FBcsSeaOverride::bSetWind, &FBcsSeaOverride::WindSpeed);
	const double X = BcsLiving::MixWishes(FMath::Cos(OutDirection), North);
	const double Y = BcsLiving::MixWishes(FMath::Sin(OutDirection), East);
	// Two winds against each other have no direction, then the one before stays
	if (X * X + Y * Y > 1e-4)
	{
		OutDirection = BcsLiving::Wrap(FMath::Atan2(Y, X), BcsLiving::TwoPi);
	}
}

void UBcsLivingSea::SetSeaOverride(FName Source, const FBcsSeaOverride& Override)
{
	for (FNamedOverride& Known : Overrides)
	{
		if (Known.Source == Source)
		{
			Known.Values = Override;
			return;
		}
	}
	FNamedOverride& Added = Overrides.AddDefaulted_GetRef();
	Added.Source = Source;
	Added.Values = Override;
}

void UBcsLivingSea::ClearSeaOverride(FName Source)
{
	Overrides.RemoveAll([Source](const FNamedOverride& Known) { return Known.Source == Source; });
}

FBcsSeaState UBcsLivingSea::GetSeaState() const
{
	FBcsSeaState State;
	State.WindSpeed = SeaWind;
	State.WindFrom = BcsLivingSea::ToFrom(SeaWindDirection);
	State.OpenWater = Fetch;
	return State;
}

void UBcsLivingSea::SetSeaState(const FBcsSeaState& State)
{
	SeaWind = FMath::Clamp(State.WindSpeed, 0.0, 45.0);
	SeaWindDirection = BcsLivingSea::ToDirection(State.WindFrom);
	Fetch = FMath::Clamp(State.OpenWater, 0.4, 400.0);
	if (GetLivingWorld())
	{
		UpdateWaves(true);
	}
}

TConstArrayView<FBcsLivingSetting> UBcsLivingSea::GetSettings() const
{
	return MakeArrayView(BcsLivingSettings::Sea);
}

FString UBcsLivingSea::GetSystemLabel() const
{
	return TEXT("Meer");
}

double UBcsLivingSea::GetNumber(const FString& Name) const
{
	if (Name == TEXT("Wind"))
	{
		return SeaWind;
	}
	if (Name == TEXT("Reached"))
	{
		// Share of the wanted height that the waves really have
		const double Scale = Mixed(WaveScale, &FBcsSeaOverride::bSetWaveScale, &FBcsSeaOverride::WaveScale);
		const double Wanted = GetLivingWorld() ? BcsLiving::HeightOf(MakeWaves(1.0)) * Scale : 0.0;
		return Wanted > 0.01 ? BcsLiving::HeightOf(MakeWaves(Scale)) / Wanted : 1.0;
	}
	return Super::GetNumber(Name);
}

TArray<FString> UBcsLivingSea::GetSystemLines() const
{
	TArray<FString> Lines;
	Lines.Add(FString::Printf(TEXT("Wellen %.1f m, Wind am Wasser %.0f m/s aus %.0f\u00B0"), WaveHeight, SeaWind, BcsLivingSea::ToFrom(SeaWindDirection)));
	Lines.Add(FString::Printf(TEXT("Freies Wasser im Wind %.0f km, Fl\u00E4che %s, Auftrieb %s"), Fetch, bSeaVisible ? TEXT("eigene") : TEXT("aus dem Level"), !bSeaVisible ? TEXT("wie im Level") : (WaterBody.IsValid() ? TEXT("auf denselben Wellen") : TEXT("ohne Ozean im Level"))));
	for (const FNamedOverride& Override : Overrides)
	{
		Lines.Add(FString::Printf(TEXT("Vorgabe %s: Gewicht %.2f, Rang %d"), *Override.Source.ToString(), Override.Values.Weight, Override.Values.Priority));
	}
	return Lines;
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarSeaDebug(
	TEXT("bcs.Sea.Debug"),
	0,
	TEXT("1 = show waves, wind and hints of the sea on the screen, points on the waves around the ship and an arrow with the wind."));

/** Runs an action on the sea of the living world whose name contains the last argument. */
static void ForSea(const TArray<FString>& Args, int32 FilterIndex, UWorld* World, TFunctionRef<void(UBcsLivingSea&)> Action)
{
	ABcsLivingWorldActor* Actor = ABcsLivingWorldActor::Find(World);
	if (!Actor || (Args.IsValidIndex(FilterIndex) && !Actor->GetName().Contains(Args[FilterIndex])))
	{
		UE_LOG(LogBcsLivingWorld, Warning, TEXT("No living world in this level."));
		return;
	}
	Action(*Actor->GetSea());
}

/** Sets values in the order of their names and writes the sea to the log. */
static void SetSeaValues(const TArray<FString>& Args, UWorld* World, std::initializer_list<const TCHAR*> Names)
{
	int32 Numbers = 0;
	while (Numbers < static_cast<int32>(Names.size()) && Args.IsValidIndex(Numbers) && Args[Numbers].IsNumeric())
	{
		++Numbers;
	}
	ForSea(Args, Numbers, World, [&Args, &Names, Numbers](UBcsLivingSea& Sea)
	{
		for (int32 Index = 0; Index < Numbers; ++Index)
		{
			Sea.SetNumber(Names.begin()[Index], FCString::Atod(*Args[Index]));
		}
		Sea.LogSystem();
	});
}

static FAutoConsoleCommandWithWorldAndArgs SeaEnableCommand(TEXT("bcs.Sea.Enable"), TEXT("Switches only the sea, off shows the water of the level: <0|1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSea(Args, 1, World, [&Args](UBcsLivingSea& Sea)
		{
			Sea.SetSystemOn(Args.Num() > 0 ? FCString::Atoi(*Args[0]) != 0 : !Sea.bSystemOn);
			Sea.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs SeaWaveScaleCommand(TEXT("bcs.Sea.WaveScale"), TEXT("All waves larger or smaller, 1 is real: <0-3> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		SetSeaValues(Args, World, { TEXT("WaveScale") });
	}));

static FAutoConsoleCommandWithWorldAndArgs SeaFoamCommand(TEXT("bcs.Sea.Foam"), TEXT("White caps and surf, 0 is off: <0-1> [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		SetSeaValues(Args, World, { TEXT("FoamAmount") });
	}));

static FAutoConsoleCommandWithWorldAndArgs SeaWindCommand(TEXT("bcs.Sea.Wind"), TEXT("Own wind for the sea in m/s, optional where it comes from in degrees. Without a number the weather makes the wind again: [0-30] [0-360] [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bOwn = Args.Num() > 0 && Args[0].IsNumeric();
		ForSea(Args, bOwn ? (Args.IsValidIndex(1) && Args[1].IsNumeric() ? 2 : 1) : 0, World, [bOwn](UBcsLivingSea& Sea) { Sea.bWindFromWeather = !bOwn; });
		SetSeaValues(Args, World, { TEXT("OwnWindSpeed"), TEXT("OwnWindFrom") });
	}));

static FAutoConsoleCommandWithWorldAndArgs SeaOverrideCommand(TEXT("bcs.Sea.Override"), TEXT("Tries what a zone would do to the sea: weight <0-1>, waves <0-3>, foam <0-1> and wind <0-30>. Without numbers it ends [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		int32 Numbers = 0;
		while (Numbers < 4 && Args.IsValidIndex(Numbers) && Args[Numbers].IsNumeric())
		{
			++Numbers;
		}
		ForSea(Args, Numbers, World, [&Args, Numbers](UBcsLivingSea& Sea)
		{
			const FName Source(TEXT("Console"));
			if (Numbers < 2)
			{
				Sea.ClearSeaOverride(Source);
			}
			else
			{
				FBcsSeaOverride Override;
				Override.Weight = FMath::Clamp(FCString::Atod(*Args[0]), 0.0, 1.0);
				Override.Priority = 1000;
				Override.bSetWaveScale = true;
				Override.WaveScale = FMath::Clamp(FCString::Atod(*Args[1]), 0.0, 3.0);
				Override.bSetFoamAmount = Numbers > 2;
				Override.FoamAmount = Numbers > 2 ? FMath::Clamp(FCString::Atod(*Args[2]), 0.0, 1.0) : 0.0;
				Override.bSetWind = Numbers > 3;
				Override.WindSpeed = Numbers > 3 ? FMath::Clamp(FCString::Atod(*Args[3]), 0.0, 30.0) : 0.0;
				Sea.SetSeaOverride(Source, Override);
			}
			Sea.LogSystem();
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs SeaCheckCommand(TEXT("bcs.Sea.Check"), TEXT("Compares the drawn waves with what ships float on. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSea(Args, 0, World, [](UBcsLivingSea& Sea) { Sea.LogSeaCheck(); });
	}));

static FAutoConsoleCommandWithWorldAndArgs SeaListCommand(TEXT("bcs.Sea.List"), TEXT("Writes the state of the sea, its values and why they may have no effect to the log. [ActorFilter]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ForSea(Args, 0, World, [](UBcsLivingSea& Sea) { Sea.LogSystem(); });
	}));
#endif

void UBcsLivingSea::DrawSeaDebug() const
{
#if !UE_BUILD_SHIPPING
	const ABcsLivingWorldActor* Living = GetLivingWorld();
	if (CVarSeaDebug.GetValueOnGameThread() == 0 || !GEngine || !Living)
	{
		return;
	}
	int32 Key = 7460;
	for (const FString& Line : GetSystemLines())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(120, 230, 220), Line);
	}
	for (const FString& Hint : GetHints())
	{
		GEngine->AddOnScreenDebugMessage(Key++, 0.f, FColor(255, 190, 90), Hint);
	}
	// Points on the numbers the ships float with. If they leave the drawn surface, something is wrong
	const FVector Middle = Living->GetShipLocation();
	for (int32 X = -5; X <= 5; ++X)
	{
		for (int32 Y = -5; Y <= 5; ++Y)
		{
			FVector Place(Middle.X + X * 1500.0, Middle.Y + Y * 1500.0, 0.0);
			Place.Z = GetSeaHeight(Place);
			DrawDebugPoint(GetWorld(), Place, 9.f, FColor(120, 230, 220), false, 0.f);
		}
	}
	const FVector Wind(FMath::Cos(SeaWindDirection), FMath::Sin(SeaWindDirection), 0.0);
	const FVector Start(Middle.X, Middle.Y, Living->GetSeaLevel() + 2500.0);
	DrawDebugDirectionalArrow(GetWorld(), Start, Start + Wind * (500.0 + SeaWind * 150.0), 400.f, FColor(255, 190, 90), false, 0.f, 0, 25.f);
#endif
}
