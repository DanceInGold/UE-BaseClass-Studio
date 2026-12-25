// The sea: waves by wind and open water, the drawn surface and the coupling to the Water plugin
#include "BcsLivingWorldActor.h"

#include "BcsLivingWorldLog.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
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
	constexpr int32 TrailPoints = 12;
	/** Seconds until the pattern of the small waves repeats, see WATER in scripts/living-world/textures.mjs. */
	constexpr double SmallWaveLoop = 8.0;

	/** Color of the water: how fast it swallows red, green and blue (1/m) and how much light it throws back. */
	struct FWaterColor
	{
		FVector Absorption;
		FVector Scattering;
	};
	FWaterColor ColorOf(BcsLiving::EBiome Biome)
	{
		switch (Biome)
		{
		case BcsLiving::EBiome::Atoll: return { FVector(0.34, 0.045, 0.018), FVector(0.004, 0.022, 0.030) };
		case BcsLiving::EBiome::Rainforest: return { FVector(0.36, 0.065, 0.045), FVector(0.006, 0.024, 0.024) };
		case BcsLiving::EBiome::Mediterranean: return { FVector(0.36, 0.055, 0.022), FVector(0.003, 0.014, 0.024) };
		case BcsLiving::EBiome::Desert: return { FVector(0.36, 0.055, 0.035), FVector(0.005, 0.021, 0.025) };
		case BcsLiving::EBiome::Temperate: return { FVector(0.42, 0.13, 0.17), FVector(0.012, 0.026, 0.020) };
		case BcsLiving::EBiome::Atlantic: return { FVector(0.40, 0.09, 0.085), FVector(0.006, 0.020, 0.022) };
		case BcsLiving::EBiome::EastAsia: return { FVector(0.39, 0.09, 0.08), FVector(0.007, 0.021, 0.022) };
		case BcsLiving::EBiome::Boreal: return { FVector(0.42, 0.12, 0.12), FVector(0.004, 0.013, 0.014) };
		case BcsLiving::EBiome::Polar: return { FVector(0.38, 0.07, 0.045), FVector(0.005, 0.018, 0.024) };
		case BcsLiving::EBiome::Tundra: return { FVector(0.40, 0.09, 0.08), FVector(0.005, 0.016, 0.019) };
		default: return { FVector(0.40, 0.09, 0.08), FVector(0.007, 0.021, 0.022) };
		}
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
			const double Number = BcsLiving::TwoPi / Shape.Length;
			Wave.Direction = FVector(Shape.DirectionX, Shape.DirectionY, 0.0);
			Wave.WaveLength = static_cast<float>(Shape.Length);
			Wave.Amplitude = static_cast<float>(FMath::Max(Shape.Amplitude, 0.01));
			Wave.Steepness = 0.f;
			Wave.WaveVector = FVector2D(Shape.DirectionX, Shape.DirectionY) * Number;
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
		const double Number = BcsLiving::TwoPi / Shape.Length;
		Wave.Vector = FVector2D(Shape.DirectionX, Shape.DirectionY) * Number;
		Wave.Speed = FMath::Sqrt(Number * -GetWorld()->GetGravityZ());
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
	UpdateTrail();
	if (!bSeaVisible || !SeaMaterial)
	{
		return;
	}

	const FVector Center(FMath::RoundToDouble(CameraLocation.X / BcsLivingSea::GridStep) * BcsLivingSea::GridStep, FMath::RoundToDouble(CameraLocation.Y / BcsLivingSea::GridStep) * BcsLivingSea::GridStep, SeaLevel);
	if (!Center.Equals(GridCenter, 1.0))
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
	SeaMaterial->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Origin));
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
	const BcsLivingSea::FWaterColor Wanted = BcsLivingSea::ColorOf(Biome);
	const double T = FMath::Min(1.0, DeltaSeconds * 0.3);
	Color.Absorption = FMath::Lerp(Color.Absorption, Wanted.Absorption, T);
	Color.Scattering = FMath::Lerp(Color.Scattering, Wanted.Scattering, T);
	// Churned up water is brighter and greener
	const double Churned = BcsLiving::Smooth(8.0, 24.0, SeaWind);
	SeaMaterial->SetVectorParameterValue(TEXT("Absorption"), FLinearColor(Color.Absorption));
	// Under a closed cloud cover the sea turns grey, the bright green needs the sun
	const double Dull = 0.65 * BcsLiving::Smooth(0.6, 1.0, Weather.Clouds);
	const FVector Grey = FVector(0.36, 0.5, 0.53) * ((Color.Scattering.X + Color.Scattering.Y + Color.Scattering.Z) / 3.0);
	SeaMaterial->SetVectorParameterValue(TEXT("Scattering"), FLinearColor(FMath::Lerp(Color.Scattering, Grey, Dull) * (0.75 + 0.4 * Churned)));

	const FVector Local = ShipLocation - Origin;
	const FRotator Facing = Ship.IsValid() ? Ship->GetActorRotation() : FRotator::ZeroRotator;
	const double Yaw = FMath::DegreesToRadians(Facing.Yaw);
	SeaMaterial->SetVectorParameterValue(TEXT("ShipPlace"), FLinearColor(static_cast<float>(Local.X), static_cast<float>(Local.Y), static_cast<float>(FMath::Cos(Yaw)), static_cast<float>(FMath::Sin(Yaw))));
	SeaMaterial->SetVectorParameterValue(TEXT("ShipSize"), FLinearColor(static_cast<float>(ShipHalfLength), static_cast<float>(ShipHalfWidth), static_cast<float>(ShipVelocity.Size2D()), 0.f));
	for (int32 Index = 0; Index < BcsLivingSea::TrailPoints; ++Index)
	{
		FLinearColor Value(0.f, 0.f, 1000.f, 0.f);
		if (Trail.IsValidIndex(Index))
		{
			const FVector4& Point = Trail[Trail.Num() - 1 - Index];
			Value = FLinearColor(static_cast<float>(Point.X - Origin.X), static_cast<float>(Point.Y - Origin.Y), static_cast<float>(Now - Point.Z), static_cast<float>(Point.W));
		}
		SeaMaterial->SetVectorParameterValue(FName(TEXT("Trail"), Index + 1), Value);
	}
}

void ABcsLivingWorldActor::UpdateTrail()
{
	const double Now = GetWorld()->GetTimeSeconds();
	const double Speed = ShipVelocity.Size2D();
	const FVector Behind = ShipLocation - (Ship.IsValid() ? Ship->GetActorForwardVector() : FVector::ForwardVector) * ShipHalfLength * 0.9;
	const double Spacing = FMath::Max(900.0, Speed * 3.5);
	const double Way = Trail.Num() > 0 ? FVector::Dist2D(Behind, FVector(Trail.Last().X, Trail.Last().Y, 0.0)) : 1e9;
	if (Way > 200000.0)
	{
		Trail.Reset();
	}
	if (Way > Spacing && Speed > 60.0)
	{
		Trail.Add(FVector4(Behind.X, Behind.Y, Now, FMath::Min(Speed / 900.0, 1.5)));
		if (Trail.Num() > BcsLivingSea::TrailPoints)
		{
			Trail.RemoveAt(0);
		}
	}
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
