// The sea: waves by wind and open water, the drawn surface and the coupling to the Water plugin
#include "BcsLivingWorldActor.h"

#include "BcsLivingWorldLog.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Misc/LargeWorldRenderPosition.h"
#include "EngineUtils.h"
#include "GerstnerWaterWaves.h"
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

void ABcsLivingWorldActor::StartSea()
{
	UpdateFetch();
	UpdateWaves(true);
	SeaMaterial = MakeMaterial(TEXT("M_LW_Ocean"));
	if (SeaMaterial && LoadMesh(TEXT("SM_LW_Ocean")))
	{
		for (int32 Index = 0; Index < 8; ++Index)
		{
			if (UStaticMeshComponent* Part = AddMesh(TEXT("SM_LW_Ocean"), SeaMaterial))
			{
				Part->SetWorldRotation(FRotator(0.0, Index * 45.0, 0.0));
				// Room for the way the material moves it
				Part->SetBoundsScale(1.03f);
				Part->SetVisibility(false);
				SeaMeshes.Add(Part);
			}
		}
	}
	ShowSea(bReplaceOcean);
}

void ABcsLivingWorldActor::ShowSea(bool bShow)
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

void ABcsLivingWorldActor::TakeWater()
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
		if (!IsOcean(*It))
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

void ABcsLivingWorldActor::SetWavesOfWater(UWaterWavesBase* Waves)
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

void ABcsLivingWorldActor::UpdateFetch()
{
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
			if (IsLand(ShipLocation + Into * Kilometers * 100000.0))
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

	if (Ship.IsValid())
	{
		const FBox Bounds = Ship->CalculateComponentsBoundingBoxInLocalSpace(false);
		if (Bounds.IsValid)
		{
			ShipHalfLength = FMath::Clamp(Bounds.GetExtent().X, 150.0, 25000.0);
			ShipHalfWidth = FMath::Clamp(Bounds.GetExtent().Y, 60.0, 5000.0);
		}
	}
}

void ABcsLivingWorldActor::UpdateWaves(bool bNow)
{
	const double Open = BcsLiving::Smooth(15.0, 220.0, Fetch);
	const double Swell = Open * (Biome == BcsLiving::EBiome::Mediterranean || Biome == BcsLiving::EBiome::Temperate || Biome == BcsLiving::EBiome::Desert ? 0.35 : 1.1);
	// The swell comes from far away and hardly follows the wind here
	const double SwellDirection = BcsLiving::Wrap(1.2 + 2.0 * BcsLiving::Noise(ShipLatitude * 0.05, ShipLongitude * 0.05, UnixTime / 400000.0, 9), BcsLiving::TwoPi);
	WaveShapes = BcsLiving::ComputeWaves(SeaWind, SeaWindDirection, Fetch, Swell, SwellDirection, WaveScale);
	const TArray<FGerstnerWave>* Computed = nullptr;
	if (UGerstnerWaterWaves* Asset = Cast<UGerstnerWaterWaves>(SeaWaveAsset))
	{
		BcsLivingSea::Fill(*Asset, WaveShapes);
		Computed = &Asset->GetGerstnerWaves();
	}
	const TArray<FSeaWave> Before = MoveTemp(SeaWaves);
	SeaWaves.Reset();
	double Energy = 0.0;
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
		Energy += Shape.Amplitude * Shape.Amplitude * 0.5;
		SeaWaves.Add(Wave);
	}
	WaveHeight = 4.0 * FMath::Sqrt(Energy) / 100.0;
}

void ABcsLivingWorldActor::UpdateSea(float DeltaSeconds)
{
	const double Now = GetWorld()->GetTimeSeconds();
	// The sea needs a moment to rise and to calm down
	const double Lazy = 1.0 - FMath::Exp(-DeltaSeconds / (WeatherMode == EBcsLivingWeather::Auto ? 30.0 : 9.0));
	SeaWind = FMath::Lerp(SeaWind, Weather.Wind, Lazy);
	SeaWindDirection = BcsLiving::Wrap(SeaWindDirection + std::remainder(Weather.WindDirection - SeaWindDirection, BcsLiving::TwoPi) * Lazy, BcsLiving::TwoPi);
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

	const FVector Center(FMath::RoundToDouble(CameraLocation.X / BcsLivingSea::GridStep) * BcsLivingSea::GridStep, FMath::RoundToDouble(CameraLocation.Y / BcsLivingSea::GridStep) * BcsLivingSea::GridStep, SeaLevel);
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

	const FVector Origin = GetMaterialOrigin();
	SetMaterialOrigin(*SeaMaterial, Origin);
	SeaMaterial->SetVectorParameterValue(TEXT("GridShift"), FLinearColor(Center - GridCenter));
	// At night the moon shines into the water
	const bool bMoon = Moon && Moon->IsVisible() && Sky.SunHeight < -5.0;
	SeaMaterial->SetVectorParameterValue(TEXT("SunWay"), FLinearColor(bMoon ? -Moon->GetForwardVector() : FVector(Sky.Sun.X, Sky.Sun.Y, Sky.Sun.Z)));
	SeaMaterial->SetScalarParameterValue(TEXT("FoamAmount"), FoamAmount);
	SeaMaterial->SetVectorParameterValue(TEXT("HullSpan"), HullSpan());
	if (Ship.IsValid() && bHullReady)
	{
		const double Course = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw);
		SeaMaterial->SetVectorParameterValue(TEXT("Hull"), FLinearColor(static_cast<float>(ShipLocation.X - Origin.X), static_cast<float>(ShipLocation.Y - Origin.Y), static_cast<float>(FMath::Cos(Course)), static_cast<float>(FMath::Sin(Course))));
		double Ground = 0.0;
		double Shore = 0.0;
		const double Deep = ReadGround(ShipLocation, Ground, Shore) ? BcsLiving::Smooth(900.0, 2400.0, -Ground) : 1.0;
		// How the ship leans moves the line of the water along the hull
		const FVector Up = Ship->GetActorUpVector();
		SeaMaterial->SetVectorParameterValue(TEXT("HullLean"), FLinearColor(static_cast<float>(ShipLocation.Z - SeaLevel), static_cast<float>(-Up.X * FMath::Cos(Course) - Up.Y * FMath::Sin(Course)), static_cast<float>(Up.X * FMath::Sin(Course) - Up.Y * FMath::Cos(Course)), static_cast<float>(Deep)));
		SeaMaterial->SetTextureParameterValue(TEXT("HullShape"), HullTexture);
	}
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

	static BcsLivingSea::FWaterColor Color = BcsLivingSea::ColorOf(Biome);
	BcsLivingSea::FWaterColor Wanted = BcsLivingSea::ColorOf(Biome);
	// The regions have the color of their coasts. Far out nothing floats in the water any more, there it is deep blue
	const bool bWarm = Biome != BcsLiving::EBiome::Boreal && Biome != BcsLiving::EBiome::Polar && Biome != BcsLiving::EBiome::Tundra && Biome != BcsLiving::EBiome::Temperate;
	const double Offshore = 0.85 * BcsLiving::Smooth(25.0, 220.0, Fetch);
	Wanted.Deep = FMath::Lerp(Wanted.Deep, bWarm ? FVector(0.008, 0.042, 0.105) : FVector(0.009, 0.046, 0.076), Offshore);
	Wanted.Absorption = FMath::Lerp(Wanted.Absorption, FVector(0.36, 0.06, 0.03), Offshore);
	const double T = FMath::Min(1.0, DeltaSeconds * 0.3);
	Color.Absorption = FMath::Lerp(Color.Absorption, Wanted.Absorption, T);
	Color.Deep = FMath::Lerp(Color.Deep, Wanted.Deep, T);
	SeaMaterial->SetVectorParameterValue(TEXT("Absorption"), FLinearColor(Color.Absorption));
	// Under a closed cloud cover the sea turns grey, in a storm it is as dark as lead
	const double Dull = 0.75 * BcsLiving::Smooth(0.6, 0.95, Weather.Clouds);
	const FVector Grey = FVector(0.72, 1.06, 1.22) * ((Color.Deep.X + Color.Deep.Y + Color.Deep.Z) * 0.25);
	const FVector Deep = FMath::Lerp(Color.Deep, Grey, Dull) * BcsLiving::Mix(1.0, 0.7, BcsLiving::Smooth(0.5, 1.0, Weather.Rain));
	// Deep water shows scattering / (scattering + absorption), so this is the scattering that gives exactly this color
	const auto Scatter = [](double Share, double Absorb) { return static_cast<float>(Absorb * Share / (1.0 - Share)); };
	SeaMaterial->SetVectorParameterValue(TEXT("Scattering"), FLinearColor(Scatter(Deep.X, Color.Absorption.X), Scatter(Deep.Y, Color.Absorption.Y), Scatter(Deep.Z, Color.Absorption.Z)));
}

double ABcsLivingWorldActor::GetSeaHeight(FVector Location) const
{
	double Height = 0.0;
	for (const FSeaWave& Wave : SeaWaves)
	{
		Height += Wave.Amplitude * FMath::Cos(std::remainder(Location.X * Wave.Vector.X + Location.Y * Wave.Vector.Y - Wave.Speed * SeaTime, BcsLiving::TwoPi));
	}
	return SeaLevel + Height;
}

void ABcsLivingWorldActor::LogSeaCheck() const
{
	if (!SeaWaveAsset)
	{
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check: the Water plugin does not use these waves."));
		return;
	}
	double Worst = 0.0;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		const FVector Place = ShipLocation + FVector(FMath::Cos(Index * 0.785), FMath::Sin(Index * 0.785), 0.0) * 2500.0;
		FVector Normal = FVector::UpVector;
		const double Floating = SeaWaveAsset->GetWaveHeightAtPosition(Place, 100000.f, static_cast<float>(SeaTime), Normal);
		const double Drawn = GetSeaHeight(Place) - SeaLevel;
		Worst = FMath::Max(Worst, FMath::Abs(Floating - Drawn));
		UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check %d: drawn %.0f cm, floating %.0f cm"), Index, Drawn, Floating);
	}
	UE_LOG(LogBcsLivingWorld, Display, TEXT("Sea check: largest difference %.0f cm at waves of %.1f m."), Worst, WaveHeight);
}
